//===-- MMIX Linux deferred syscall recovery ------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "cancellation_point.h"
#include "active_stack.h"
#include "credentials.h"
#include "cancellation.h"
#include "hdr/errno_macros.h"
#include "hdr/fcntl_macros.h"
#include "hdr/signal_macros.h"
#include "lifecycle.h"
#include "src/__support/OSUtil/linux/mmix/syscall.h"
#include "src/__support/libc_errno.h"
#include "src/__support/threads/thread.h"
#include "src/setjmp/setjmp_impl.h"
#include "src/signal/linux/mmix/kernel_sigaction.h"
#include "src/signal/linux/mmix/private_signals.h"
#include "src/signal/linux/mmix/signal_trampoline.h"
#include "thread_finish.h"
#include "thread_join.h"
#include <asm/rstack.h>
#ifdef MMIX_SYSCALL_GUARD
#include "src/__support/OSUtil/linux/auxv.h"
#endif
#include <asm/sigcontext.h>
#include <asm/ioctls.h>
#include <asm/unistd.h>
#include <linux/futex.h>
#include <sys/syscall.h>

extern "C" [[gnu::returns_twice]] int
__llvm_libc_mmix_save_cancel_context(jmp_buf, uint64_t chain);
#include <ucontext.h>

#include "notification_validation.h"
#if defined(LIBC_MMIX_SIGNAL_WAIT) && !defined(LIBC_MMIX_SIGNAL_UNWIND)
#error "Controlled signal waits require matched segmented unwind providers"
#endif
#ifdef LIBC_MMIX_JUMP_CLEANUP
#include "cancellation_registration.h"
#include "src/setjmp/mmix/linux/jump_cleanup.h"
#endif

extern "C" {
long __llvm_libc_mmix_cancel_leaf(unsigned long, long, long, long, long, long,
                                  long, void *);
long __llvm_libc_mmix_cancel_root_leaf(unsigned long, long, long, long, long,
                                     long, long, void *, unsigned long,
                                     unsigned long);
void __llvm_libc_mmix_cancel_root_entry();
void __llvm_libc_mmix_cancel_root_after();
void __llvm_libc_mmix_cancel_root_return();
void __llvm_libc_mmix_cancel_entry();
void __llvm_libc_mmix_cancel_after();
[[noreturn]] void __llvm_libc_mmix_jump_landing();
}

namespace LIBC_NAMESPACE_DECL {
namespace mmix {
namespace {
cpp::Atomic<uint64_t> identities{1};
long process_id = 0;
bool initialized = false;
#ifdef MMIX_SYSCALL_GUARD
bool guarded_io = false;
#endif
enum class StartupIO : uint64_t { Uninitialized, Allowed, Revoked };
cpp::Atomic<StartupIO> startup_io{StartupIO::Uninitialized};

// Only a delivered notification needs recovery storage. The root leaf owns no
// resources or published stack descriptor; the kernel retains its caller
// window until the ancestor transfer completes.
struct RootCancellationReturn {
  uintptr_t return_address;
  uint64_t mask;
  int saved_errno;
};
static_assert(__builtin_offsetof(RootCancellationReturn, return_address) == 0);
LIBC_CONSTINIT LIBC_THREAD_LOCAL RootCancellationReturn root_return{};

void assign_cancellation_identity(ThreadControl &control) {
  control.cancellation_identity =
      identities.fetch_add(1, cpp::MemoryOrder::ACQ_REL);
  if (!control.cancellation_identity ||
      control.cancellation_identity == UINT64_MAX)
    __builtin_trap();
}
#ifdef LIBC_MMIX_ASYNC_CANCELLATION
struct AsyncExit {
  __jmp_buf environment{};
  uint64_t identity = 0, generation = 0, mask = 0;
  uintptr_t ro = 0, sp = 0;
  int saved_errno = 0;
};
static_assert(__builtin_offsetof(ucontext_t, uc_mcontext) == 168);
LIBC_CONSTINIT LIBC_THREAD_LOCAL AsyncExit async_exit{};

extern "C" [[noreturn, gnu::noinline, clang::disable_tail_calls]] void
__llvm_libc_mmix_async_landing() {
  auto *control = current_control;
  mmix_rstack_query query{};
  if (!control || !control->cancellation.asynchronous() ||
      !control->unwind_root.active ||
      async_exit.identity != control->cancellation_identity ||
      async_exit.generation != control->unwind_root.generation ||
      syscall_impl(__NR_mmix_rstack_query, reinterpret_cast<long>(&query)) ||
      query.chain_id != control->unwind_root.chain ||
      control->cancellation_transfer.exchange(0, cpp::MemoryOrder::ACQ_REL) !=
          1 ||
      control->cancellation_suppression.fetch_sub(
          1, cpp::MemoryOrder::ACQ_REL) != 1)
    __builtin_trap();
  {
    ThreadRegistryLock lock(thread_registry);
    if (!lock.begin_cleanup(*control, true))
      __builtin_trap();
  }
  libc_errno = async_exit.saved_errno;
  uint64_t mask = async_exit.mask | CANCEL_MASK;
  if (syscall_impl(SYS_rt_sigprocmask, SIG_SETMASK,
                   reinterpret_cast<long>(&mask), 0, 8))
    __builtin_trap();
  dispatch_async_cleanup(async_exit.ro, async_exit.sp);
  complete_thread_cleanup(*control,
                          ThreadReturnValue(reinterpret_cast<void *>(-1L)));
}

[[noreturn]] void transfer_async(ThreadControl &control,
                                 const ucontext_t &context, int saved_errno) {
  const auto &saved =
      *reinterpret_cast<const sigcontext *>(&context.uc_mcontext);
  const auto &regs = saved.sc_regs;
  uint64_t expected = 0;
  if (!control.cancellation_transfer.compare_exchange_strong(
          expected, 1, cpp::MemoryOrder::ACQ_REL))
    __builtin_trap();
  control.cancellation_suppression.fetch_add(1, cpp::MemoryOrder::ACQ_REL);
  async_exit.identity = control.cancellation_identity;
  async_exit.generation = control.unwind_root.generation;
  async_exit.mask = *reinterpret_cast<const uint64_t *>(&context.uc_sigmask);
  async_exit.ro = regs.r_o;
  async_exit.sp = regs.regs[254];
  async_exit.saved_errno = saved_errno;
  auto &env = async_exit.environment;
  env.frame_pointer = regs.regs[253];
  env.return_address =
      reinterpret_cast<uintptr_t>(&__llvm_libc_mmix_async_landing);
  env.stack_pointer = regs.regs[254];
  env.register_stack_offset = regs.r_o;
  for (unsigned i = 0; i < 31; ++i)
    env.locals[i] = regs.regs[i];
  env.chain_id = saved.sc_chain_id;
  env.signal_mask = UINT64_MAX;
  env.save_mask = 1;
  mmix_rstack_jump request{
      saved.sc_chain_id,
      reinterpret_cast<uintptr_t>(&__llvm_libc_mmix_jump_landing),
      reinterpret_cast<uintptr_t>(&env),
      1,
      MMIX_RSTACK_JUMP_SETMASK,
      UINT64_MAX};
  syscall_impl(__NR_mmix_rstack_jump, reinterpret_cast<long>(&request));
  __builtin_trap();
}
#endif

uint64_t mask_all() {
  uint64_t full = UINT64_MAX, old;
  if (syscall_impl(SYS_rt_sigprocmask, SIG_SETMASK,
                   reinterpret_cast<long>(&full), reinterpret_cast<long>(&old),
                   8))
    __builtin_trap();
  return old;
}
void restore_mask(uint64_t mask) {
  if (syscall_impl(SYS_rt_sigprocmask, SIG_SETMASK,
                   reinterpret_cast<long>(&mask), 0, 8))
    __builtin_trap();
}
#ifdef LIBC_MMIX_SIGNAL_WAIT
// Separate from controlled waits: these operations can transfer bytes or
// descriptor ownership. Only an uncompleted leaf may enter cancellation.
bool signal_io_operation(unsigned long number, long a2, long a3) {
  switch (number) {
  case SYS_read:
  case SYS_write:
  case SYS_readv:
  case SYS_writev:
  case SYS_pread64:
  case SYS_pwritev2:
  case SYS_openat:
  case SYS_close:
  case SYS_fsync:
  case SYS_fdatasync:
  case SYS_accept4:
  case SYS_connect:
  case SYS_recvfrom:
  case SYS_sendto:
  case SYS_recvmsg:
  case SYS_sendmsg:
  case SYS_ppoll:
  case SYS_pselect6:
  case SYS_nanosleep:
  case SYS_clock_nanosleep:
    return true;
  case SYS_fcntl:
    return a2 == F_SETLKW || a2 == F_OFD_SETLKW;
  case SYS_ioctl:
    return a2 == TCSBRK && a3 == 1;
  default:
    return false;
  }
}

// Caller masks signals; the boundary and its generation cannot retire between
// selection and publication. This is not terminal/metadata admission.
bool signal_wait_context(ThreadControl *control, uint64_t &chain,
                         uint64_t &generation) {
  auto *entry = current_signal_entry();
  mmix_rstack_query query{};
  if (!control || !control->unwind_root.active ||
      control->cancellation.terminal() || control->cancellation.asynchronous() ||
      !control->cancellation.enabled() ||
      control->cancellation_suppression.load(cpp::MemoryOrder::ACQUIRE) ||
      control->cancellation_transfer.load(cpp::MemoryOrder::ACQUIRE) ||
      !entry || entry->owner->thread != control ||
      entry->owner->handoff_generation ||
      entry->owner->live_generation != entry->point.generation ||
      syscall_impl(__NR_mmix_rstack_query, reinterpret_cast<long>(&query)) ||
      query.chain_id != entry->point.child_chain ||
      query.chain_id == control->unwind_root.chain)
    return false;
  chain = query.chain_id;
  generation = entry->point.generation;
  return true;
}
#endif
#ifdef LIBC_MMIX_JUMP_CLEANUP
void finish_cancellation_registration(CancellationRegistration *registration) {
  // Normal completion has already retired the registration under the mask.
  if (!registration->is_active())
    return;
  const uint64_t mask = mask_all();
  if (!registration->finish())
    __builtin_trap();
  restore_mask(mask);
}
#endif
void notification(int signal, siginfo_t *info, void *context) {
  int saved_errno = libc_errno;
  auto *control = current_control;
  if (!notification_origin_matches(signal, info, context, process_id) ||
      !control ||
      control->loader_cancellation_blocked() ||
      !control->cancellation.ready() ||
      control->cancellation_suppression.load(cpp::MemoryOrder::ACQUIRE) ||
      control->cancellation_transfer.load(cpp::MemoryOrder::ACQUIRE))
    return;
  auto *point = control->cancellation_point.load(cpp::MemoryOrder::ACQUIRE);
  // ucontext puts the machine context after a 168-byte fixed prefix.
  const auto &saved = *reinterpret_cast<const sigcontext *>(
      static_cast<const unsigned char *>(context) + 168);
#ifdef LIBC_MMIX_ASYNC_CANCELLATION
  if (control->cancellation.asynchronous()) {
    uintptr_t current_tp;
    asm volatile("OR %0, r230, 0" : "=r"(current_tp));
    if (!control->unwind_root.active ||
        saved.sc_chain_id != control->unwind_root.chain)
      return;
    if (control->unwind_root.owner != control || saved.sc_regs.regs[230] != current_tp ||
        saved.sc_regs.r_o < control->unwind_root.ro ||
        (saved.sc_regs.r_o & 7) || (saved.sc_regs.regs[254] & 7) ||
        !saved.sc_regs.regs[254] ||
        !active_stack_contains(*control, saved.sc_regs.regs[254],
                               saved.sc_regs.regs[254]))
      __builtin_trap();
    transfer_async(*control, *static_cast<const ucontext_t *>(context),
                   saved_errno);
  }
#endif
  uintptr_t pc = saved.sc_regs.pc;
  if (pc >= reinterpret_cast<uintptr_t>(&__llvm_libc_mmix_cancel_root_entry) &&
      pc < reinterpret_cast<uintptr_t>(&__llvm_libc_mmix_cancel_root_after)) {
#ifdef MMIX_SYSCALL_GUARD
    // A notification can precede the trap's chain check. On a signal
    // chain leave the request pending for the descriptor path.
    if ((saved.sc_regs.regs[237] & MMIX_SYSCALL_GUARD) &&
        saved.sc_chain_id != control->unwind_root.chain)
      return;
#endif
    uintptr_t tp;
    asm volatile("OR %0, r230, 0" : "=r"(tp));
    if (!control->unwind_root.active ||
        saved.sc_chain_id != control->unwind_root.chain ||
        saved.sc_regs.regs[230] != tp ||
        saved.sc_regs.regs[250] !=
            reinterpret_cast<uintptr_t>(&control->cancellation) ||
        saved.sc_regs.r_o < control->unwind_root.ro ||
        (saved.sc_regs.r_o & 7) || !saved.sc_regs.regs[254] ||
        (saved.sc_regs.regs[254] & 7) ||
        !active_stack_contains(*control, saved.sc_regs.regs[254],
                               saved.sc_regs.regs[254]))
      __builtin_trap();
    uint64_t expected = 0;
    if (!control->cancellation_transfer.compare_exchange_strong(
            expected, 1, cpp::MemoryOrder::ACQ_REL))
      return;
    control->cancellation_suppression.fetch_add(1, cpp::MemoryOrder::ACQ_REL);
    root_return.return_address = saved.sc_regs.r_j;
    root_return.mask = *reinterpret_cast<const uint64_t *>(
        &static_cast<ucontext_t *>(context)->uc_sigmask);
    root_return.saved_errno = saved_errno;
    mmix_rstack_jump request{
        saved.sc_chain_id,
        reinterpret_cast<uintptr_t>(&__llvm_libc_mmix_cancel_root_return),
        reinterpret_cast<uintptr_t>(&root_return), 1,
        MMIX_RSTACK_JUMP_SETMASK, UINT64_MAX};
    syscall_impl(__NR_mmix_rstack_jump, reinterpret_cast<long>(&request));
    __builtin_trap();
  }
  if (!deferred_notification_context_matches(
          point, control, saved, pc,
          reinterpret_cast<uintptr_t>(&__llvm_libc_mmix_cancel_entry),
          reinterpret_cast<uintptr_t>(&__llvm_libc_mmix_cancel_after)))
    return;
  uint64_t expected = 0;
  if (!control->cancellation_transfer.compare_exchange_strong(
          expected, 1, cpp::MemoryOrder::ACQ_REL))
    return;
  if (control->cancellation_point.load(cpp::MemoryOrder::ACQUIRE) != point ||
      point->identity != control->cancellation_identity)
    __builtin_trap();
  control->cancellation_suppression.fetch_add(1, cpp::MemoryOrder::ACQ_REL);
  point->saved_errno = saved_errno;
  mmix_rstack_jump request{
      point->chain,
      reinterpret_cast<unsigned long>(&__llvm_libc_mmix_jump_landing),
      reinterpret_cast<unsigned long>(&point->environment[0]),
      1,
      MMIX_RSTACK_JUMP_SETMASK,
      UINT64_MAX};
  syscall_impl(__NR_mmix_rstack_jump, reinterpret_cast<long>(&request));
  // Any returned ancestor-transfer result is fatal, never a resumable error.
  __builtin_trap();
}

void normalize_caught_actions() {
  for (int signal = 1; signal < NSIG; ++signal) {
    if (signal == SIGKILL || signal == SIGSTOP || private_signal(signal))
      continue;
    KernelSigaction action{};
    if (syscall_impl(SYS_rt_sigaction, signal, 0,
                     reinterpret_cast<long>(&action), 8))
      __builtin_trap();
    uintptr_t handler = (action.sa_flags & SA_SIGINFO)
                            ? reinterpret_cast<uintptr_t>(action.sa_sigaction)
                            : reinterpret_cast<uintptr_t>(action.sa_handler);
    if (handler > 1) {
      revoke_startup_io_fast_path();
      action.sa_mask |= CANCEL_MASK;
      if (syscall_impl(SYS_rt_sigaction, signal,
                       reinterpret_cast<long>(&action), 0, 8))
        __builtin_trap();
    }
  }
}
} // namespace

void initialize_cancellation_process(StartupSignalActions actions) {
  uint64_t old = mask_all();
  if (initialized || !current_control ||
      !current_control->retains_resources_until_process_exit())
    __builtin_trap();
#ifdef MMIX_SYSCALL_GUARD
  // Both startup paths have installed the exec vector before this point.
  auto capabilities = auxv::get(AT_HWCAP2);
  guarded_io = capabilities && (*capabilities & MMIX_HWCAP2_GUARDED_SYSCALL);
#endif
  process_id = syscall_impl(SYS_getpid);
  if (process_id <= 0)
    __builtin_trap();
  if (actions == StartupSignalActions::NormalizeCaught)
    normalize_caught_actions();
  KernelSigaction action{};
  action.sa_sigaction = notification;
  action.sa_flags = SA_SIGINFO | SA_RESTART | SA_RESTORER;
  action.sa_restorer = __llvm_libc_mmix_signal_trampoline;
  action.sa_mask = UINT64_MAX;
  if (syscall_impl(SYS_rt_sigaction, CANCEL_SIGNAL,
                   reinterpret_cast<long>(&action), 0, 8))
    __builtin_trap();
  initialized = true;
  auto expected = StartupIO::Uninitialized;
  startup_io.compare_exchange_strong(expected, StartupIO::Allowed,
                                     cpp::MemoryOrder::RELEASE);
  restore_mask(old);
}

void revoke_startup_io_fast_path() {
  startup_io.store(StartupIO::Revoked, cpp::MemoryOrder::RELEASE);
}

void initialize_cancellation_windows(ThreadControl &control) {
  uint64_t old = mask_all();
  if (control.retains_resources_until_process_exit() && !initialized)
    initialize_cancellation_process(StartupSignalActions::NormalizeCaught);
  if (!initialized || (control.retains_resources_until_process_exit() &&
                       control.cancellation_identity))
    __builtin_trap();
  assign_cancellation_identity(control);
  restore_mask(control.cancellation.enabled() ? old & ~CANCEL_MASK : old);
}

bool restore_fork_cancellation(ThreadControl &control,
                               uint64_t expected_suppression) {
  if (!initialized || current_control != &control ||
      !control.fork_recovery.allows_loader() || !control.unwind_root.active ||
      control.cancellation_identity || control.cancellation_point.load() ||
      control.cancellation_transfer.load() ||
      control.cancellation_suppression.load() != expected_suppression)
    return false;
  long child_pid = syscall_impl(SYS_getpid);
  if (child_pid <= 0)
    return false;
  // The action is inherited, but SI_TKILL now carries the child's process ID.
  // Do not rerun startup or unmask notifications before fork recovery finishes.
  process_id = child_pid;
  assign_cancellation_identity(control);
  return true;
}

bool cancellation_private_block() {
  auto *control = current_control;
  if (!control || !control->unwind_root.active ||
      control->cancellation.terminal() ||
      control->loader_cancellation_blocked() ||
      control->cancellation_suppression.load(cpp::MemoryOrder::ACQUIRE))
    return true;
  mmix_rstack_query query{};
  if (syscall_impl(__NR_mmix_rstack_query, reinterpret_cast<long>(&query)))
    __builtin_trap();
  return query.chain_id != control->unwind_root.chain;
}

int cancellation_public_mask(int how, const uint64_t *set, uint64_t *old) {
  if (set && how != SIG_BLOCK && how != SIG_UNBLOCK && how != SIG_SETMASK)
    return EINVAL;
  uint64_t previous = mask_all(), next = previous;
  if (set) {
    uint64_t requested = *set & ~private_signal_mask;
    if (how == SIG_BLOCK)
      next |= requested;
    else if (how == SIG_UNBLOCK)
      next &= ~requested;
    else
      next = public_replacement_mask(requested, previous);
    next =
        cancellation_private_block() ? next | CANCEL_MASK : next & ~CANCEL_MASK;
  }
  if (old)
    *old = previous & ~private_signal_mask;
  // A query must not undo a private critical section's notification mask.
  restore_mask(set ? next & ~CREDENTIAL_MASK : previous);
  return 0;
}

[[gnu::noinline, clang::disable_tail_calls]] static long
cancellation_syscall_impl(bool signal_wait, unsigned long number,
                          long a1, long a2, long a3,
                          long a4, long a5, long a6,
                          bool *cancellation_rejected = nullptr) {
  if (cancellation_rejected)
    *cancellation_rejected = false;
  auto *control = current_control;
  if (!control || !control->cancellation.enabled() ||
      control->loader_cancellation_blocked())
    return __llvm_libc_mmix_syscall(number, a1, a2, a3, a4, a5, a6);
  const uint64_t mask = mask_all();
  bool signal_io = false;
  if (!signal_wait && cancellation_private_block()) {
#ifdef LIBC_MMIX_SIGNAL_WAIT
    signal_io = signal_io_operation(number, a2, a3);
#endif
    if (!signal_io) {
      restore_mask(mask);
      return __llvm_libc_mmix_syscall(number, a1, a2, a3, a4, a5, a6);
    }
  }
  uint64_t chain = control->unwind_root.chain, signal_generation = 0;
#ifdef LIBC_MMIX_SIGNAL_WAIT
  if (signal_wait || signal_io) {
    if (!signal_wait_context(control, chain, signal_generation)) {
      restore_mask(mask);
      if (signal_io)
        return __llvm_libc_mmix_syscall(number, a1, a2, a3, a4, a5, a6);
      return -ENOTSUP;
    }
  }
#endif
  if (control->cancellation_generation == UINT64_MAX)
    __builtin_trap();
  // The private save fills the complete environment before signals can
  // observe it. Only initialize the rest of the descriptor here.
  CancellationPoint point;
  point.state = &control->cancellation;
  point.owner = control;
  point.previous =
      control->cancellation_point.load(cpp::MemoryOrder::ACQUIRE);
  point.identity = control->cancellation_identity;
  point.generation = ++control->cancellation_generation;
  point.chain = chain;
  point.mask = mask;
  point.saved_errno = libc_errno;
  point.signal_generation = signal_generation;
#ifdef LIBC_MMIX_JUMP_CLEANUP
  CancellationRegistration registration
      __attribute__((cleanup(finish_cancellation_registration)))(
          control->cancellation_point, jump_cleanup_head, &point, point.previous);
  if (!registration.begin())
    __builtin_trap();
#endif
  // The saved continuation is in this wrapper, not inside the raw leaf. Fields
  // changed by the leaf/handler are volatile across the returns-twice boundary.
  const int recovered =
      __llvm_libc_mmix_save_cancel_context(point.environment, chain);
  long result = -4096;
  if (!recovered) {
#ifndef LIBC_MMIX_JUMP_CLEANUP
    control->cancellation_point.store(&point, cpp::MemoryOrder::RELEASE);
#endif
    restore_mask(mask & ~CANCEL_MASK);
    result =
        __llvm_libc_mmix_cancel_leaf(number, a1, a2, a3, a4, a5, a6, &point);
    mask_all();
  }
  if (control->cancellation_point.load(cpp::MemoryOrder::ACQUIRE) != &point)
    __builtin_trap();
#ifdef LIBC_MMIX_JUMP_CLEANUP
  if (!registration.finish())
    __builtin_trap();
#else
  control->cancellation_point.store(point.previous, cpp::MemoryOrder::RELEASE);
#endif
  // A handler may _Fork while this safe syscall is suspended. Its minimal
  // child retires the copied stack registration, but must not acquire an
  // inherited registry lock even when the interrupted operation returns EINTR.
  if (control->fork_recovery.is_child() &&
      !control->fork_recovery.allows_fork() && !control->unwind_root.active) {
    if (recovered || result == -4096 || control->cancellation_identity)
      __builtin_trap();
    restore_mask(mask);
    return result;
  }
  if (recovered) {
    if (control->cancellation_transfer.exchange(0, cpp::MemoryOrder::ACQ_REL) !=
            1 ||
        control->cancellation_suppression.fetch_sub(
            1, cpp::MemoryOrder::ACQ_REL) != 1)
      __builtin_trap();
    libc_errno = point.saved_errno;
  }
  // Close errors may already consume the descriptor. Never retry or turn them
  // into cancellation; public errno translation happens after this decision.
  if (recovered || result == -4096 ||
      (result == -EINTR && number != SYS_close)) {
#ifdef LIBC_MMIX_SIGNAL_WAIT
    if (signal_wait || signal_io) {
      // A rejected preflight/claim must never restart an abandoned TRAP. The
      // trusted wrapper rearms pending cancellation on normal signal return.
      const bool pending = control->cancellation.ready();
      try_signal_cancellation(mask | CANCEL_MASK);
      if (cancellation_rejected)
        *cancellation_rejected = pending;
      // An uncompleted close must still consume its descriptor after rejected
      // cancellation. Completed close errors never reach this branch; retrying
      // those could close a reused descriptor. All other abandoned operations
      // report EINTR without replaying their side effects.
      result = signal_io && number == SYS_close
                   ? __llvm_libc_mmix_syscall(number, a1, a2, a3, a4, a5, a6)
                   : -EINTR;
    } else
#endif
    {
      bool claimed;
      {
        ThreadRegistryLock lock(thread_registry);
        claimed = lock.begin_cleanup(*control, true);
      }
      if (claimed)
        unwind_after_cleanup_claim(reinterpret_cast<void *>(-1L),
                                   mask | CANCEL_MASK);
      if (recovered || result == -4096)
        __builtin_trap();
    }
  }
  restore_mask(mask);
  return result;
}

long cancellation_syscall(unsigned long number, long a1, long a2, long a3,
                          long a4, long a5, long a6) {
  // Before a peer or caught action can run, only this thread can request its
  // own cancellation. A pending enabled request still uses the marked leaf.
  const bool simple_io = number == SYS_read || number == SYS_write ||
                         number == SYS_openat || number == SYS_close;
  if (simple_io &&
      startup_io.load(cpp::MemoryOrder::ACQUIRE) == StartupIO::Allowed) {
    auto *control = current_control;
    if (control && !control->fork_recovery.is_child() &&
        !control->cancellation.ready())
      return __llvm_libc_mmix_syscall(number, a1, a2, a3, a4, a5, a6);
  }
  auto *control = current_control;
  if (control && control->unwind_root.active &&
      control->cancellation.enabled() &&
      !control->cancellation.asynchronous() &&
      !control->cancellation.terminal() &&
      control->fork_recovery.allows_root_cancellation(
          control->cancellation_identity != 0) &&
      !control->loader_cancellation_blocked() &&
      !control->cancellation_suppression.load(cpp::MemoryOrder::ACQUIRE) &&
      !control->cancellation_transfer.load(cpp::MemoryOrder::ACQUIRE)) {
    long result;
#ifdef MMIX_SYSCALL_GUARD
    // These calls retain the marked cancellation window even during startup.
    const bool socket_io = number == SYS_connect || number == SYS_sendto ||
                           number == SYS_sendmsg || number == SYS_recvfrom ||
                           number == SYS_recvmsg;
    const bool epoll = number == SYS_epoll_pwait || number == SYS_epoll_pwait2;
    if (guarded_io && (simple_io || socket_io || epoll)) {
      // The kernel checks r239 and r240 before dispatch. A miss
      // guarantees no I/O. Never retry a dispatched operation, even close.
      result = __llvm_libc_mmix_cancel_root_leaf(
          number | MMIX_SYSCALL_GUARD, a1, a2, a3, a4, a5, a6,
          &control->cancellation, control->unwind_root.chain, CANCEL_MASK);
      if (result == -MMIX_SYSCALL_GUARD_MISS)
        return cancellation_syscall_impl(false, number, a1, a2, a3, a4, a5, a6);
    } else
#endif
    {
      mmix_rstack_query query{};
      if (syscall_impl(__NR_mmix_rstack_query, reinterpret_cast<long>(&query)))
        __builtin_trap();
      // Keep signal handlers and privately blocked notifications on the
      // descriptor path, including when the kernel lacks guarded I/O.
      if (query.chain_id != control->unwind_root.chain ||
          (query.sigmask & CANCEL_MASK))
        return cancellation_syscall_impl(false, number, a1, a2, a3, a4, a5, a6);
      result = __llvm_libc_mmix_cancel_root_leaf(
          number, a1, a2, a3, a4, a5, a6, &control->cancellation, 0, 0);
    }
    if (result != -4096 && (result != -EINTR || number == SYS_close))
      return result;
    uint64_t mask = mask_all();
    uint64_t transferred =
        control->cancellation_transfer.exchange(0, cpp::MemoryOrder::ACQ_REL);
    if (transferred) {
      if (transferred != 1 ||
          control->cancellation_suppression.fetch_sub(
              1, cpp::MemoryOrder::ACQ_REL) != 1)
        __builtin_trap();
      mask = root_return.mask;
      libc_errno = root_return.saved_errno;
    }
    if (control->fork_recovery.is_child() &&
        !control->fork_recovery.allows_fork() && !control->unwind_root.active) {
      if (result == -4096 || control->cancellation_identity)
        __builtin_trap();
      restore_mask(mask);
      return result;
    }
    bool claimed;
    {
      ThreadRegistryLock lock(thread_registry);
      claimed = lock.begin_cleanup(*control, true);
    }
    if (claimed)
      unwind_after_cleanup_claim(reinterpret_cast<void *>(-1L),
                                 mask | CANCEL_MASK);
    if (result == -4096)
      __builtin_trap();
    restore_mask(mask);
    return result;
  }
  return cancellation_syscall_impl(false, number, a1, a2, a3, a4, a5, a6);
}

#ifdef LIBC_MMIX_SIGNAL_WAIT
bool signal_cancellation_wait_available() {
  const uint64_t mask = mask_all();
  uint64_t chain, generation;
  const bool available = signal_wait_context(current_control, chain, generation);
  restore_mask(mask);
  return available;
}

long signal_cancellation_wait(unsigned long number, long a1, long a2, long a3,
                              long a4, long a5, long a6) {
  // As for futex waits, the leaf's recoverable interval excludes completed
  // syscall returns. Process-wait copy-out failures also retain their result,
  // since an EFAULT can follow child-state consumption.
  // Do not accept reads, close, or commands with other partial effects.
  const bool bitset = a2 == FUTEX_WAIT_BITSET_PRIVATE &&
                      a6 == FUTEX_BITSET_MATCH_ANY;
  const bool futex = number == SYS_futex && !a5 &&
                     (a2 == FUTEX_WAIT || a2 == FUTEX_WAIT_PRIVATE || bitset);
  const bool process = (number == SYS_wait4 || number == SYS_waitid) &&
                       !a5 && !a6;
  if (!futex && !process)
    return -ENOTSUP;
  return cancellation_syscall_impl(true, number, a1, a2, a3, a4, a5, a6);
}

SignalWaitResult signal_cancellation_wait_result(unsigned long number, long a1,
                                                long a2, long a3, long a4) {
  const bool suspend = number == SYS_rt_sigsuspend && a2 == 8 && !a3 && !a4;
  const bool timed = number == SYS_rt_sigtimedwait && a4 == 8;
  if (!suspend && !timed)
    return {-ENOTSUP, false};
  // Successful acceptance and EFAULT may consume a queued signal. As for
  // process waits, the leaf excludes the completed syscall's return PC.
  SignalWaitResult result{};
  result.value = cancellation_syscall_impl(true, number, a1, a2, a3, a4, 0, 0,
                                          &result.cancellation_rejected);
  return result;
}

void rearm_signal_cancellation() {
  auto *control = current_control;
  if (!control || !control->cancellation.ready() ||
      control->loader_cancellation_blocked() ||
      control->cancellation.asynchronous() ||
      control->cancellation_suppression.load(cpp::MemoryOrder::ACQUIRE) ||
      control->cancellation_transfer.load(cpp::MemoryOrder::ACQUIRE))
    return;
  // All signals are still masked until rt_sigreturn. Requeue only at a
  // retiring application boundary, never from the notification handler itself.
  if (syscall_impl(SYS_tgkill, process_id, syscall_impl(SYS_gettid),
                   CANCEL_SIGNAL))
    __builtin_trap();
}
#endif

void await_cancellable_join(ThreadJoinClaim &claim) {
  if (!claim.control || claim.caller != internal::self.attrib)
    __builtin_trap();
  for (;;) {
    test_cancel();
    uint32_t value =
        claim.control->clear_tid.value.load(cpp::MemoryOrder::ACQUIRE);
    if (!value)
      return;
    // clear_child_tid wakeups use the shared futex key. Only this wait is
    // cancelable; claim release and successful reclamation remain raw paths.
    long ret = cancellation_syscall(
        SYS_futex, reinterpret_cast<long>(&claim.control->clear_tid.value.val),
        FUTEX_WAIT, value);
    if (ret != 0 && ret != -EINTR && ret != -EAGAIN)
      __builtin_trap();
  }
}
} // namespace mmix
} // namespace LIBC_NAMESPACE_DECL
