//===-- MMIX Linux user-context runtime ----------------------------------===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "runtime.h"
#include "hdr/errno_macros.h"
#include "hdr/signal_macros.h"
#include "hdr/sys_mman_macros.h"
#include "hdr/types/jmp_buf.h"
#include "src/__support/CPP/new.h"
#include "src/__support/FPUtil/FEnvImpl.h"
#include "src/__support/OSUtil/linux/syscall.h"
#include "src/__support/libc_errno.h"
#include "src/__support/macros/attributes.h"
#include "src/__support/threads/linux/mmix/cancellation_point.h"
#include "src/__support/threads/linux/mmix/cleanup_context.h"
#include "src/__support/threads/linux/mmix/lifecycle.h"
#include "src/__support/threads/linux/mmix/unwind_root.h"
#include "src/pthread/pthread_exit.h"
#include "src/setjmp/mmix/linux/jump_cleanup.h"
#include "src/signal/linux/mmix/private_signals.h"
#include "src/stdlib/abort.h"
#include <asm/rstack.h>
#include <asm/rstack_context.h>
#include <asm/unistd.h>
#include <stdint.h>

namespace LIBC_NAMESPACE_DECL {
namespace mmix_context {
using mmix::UnwindRoot;
constexpr unsigned long MAGIC = 0x4d4d495843545801UL;
constexpr size_t AREA = 65536;
constexpr size_t MIN_ORDINARY = 32768;
enum Kind : unsigned long { Invalid, Captured, Prepared, Jump, Terminal };
// The application stack also owns its saved register prefix. No heap object
// is retained for an application context after its ordinary stack is abandoned.
struct Stack {
  UnwindRoot root{};
  uintptr_t low = 0, high = 0;
  void *image = nullptr;
  size_t capacity = 0;
  mmix::CleanupContext *cleanup = nullptr;
  alignas(8) unsigned char exception_storage[64]{};
  void *exception_state = nullptr;
  alignas(8) unsigned char propagation_storage[64]{};
  void *propagation_state = nullptr;
  alignas(8) unsigned char return_site[MMIX_CONTEXT_CAPTURE_SPACE]{};
  bool returning_suspension = false;
  Stack *previous_owner = nullptr, *next_owner = nullptr;
  bool owned = false;
};
struct Record {
  alignas(8) unsigned char opaque[MMIX_CONTEXT_CAPTURE_SPACE];
  Kind kind;
  int error;
  long pid;
  mmix::ThreadControl *owner;
  Stack *stack;
  UnwindRoot root;
  unsigned long arithmetic;
  MmixCleanupLink cleanup_checkpoint{};
};
struct Startup {
  Stack stack;
  mmix::CleanupContext cleanup;
  void (*function)();
  ucontext_t *link;
  unsigned long argc, mask, arithmetic;
  // The assembly marshaller reads a pointer rather than a fixed struct offset.
  unsigned long *arguments;
};
struct Target {
  Record record{};
  const ucontext_t *object = nullptr;
  uint64_t mask = 0;
};
struct Gate {
  UnwindRoot *destination;
  const UnwindRoot *source;
  Stack **active_address;
  Stack *active;
  const ucontext_t **capture_address;
  const ucontext_t *capture;
  unsigned long *initial_address;
  unsigned long initial;
  uint64_t *loader_chain_address;
  uint64_t loader_chain;
  void **jump_context_address;
  mmix::CleanupContext **cleanup_address;
  mmix::CleanupContext *cleanup;
  void **exception_slot;
  void *exception_state;
  void **propagation_slot;
  void *propagation_state;
};
// One guarded peer domain is reused for all disconnected application stacks.
// Its coordinator has independent storage: it never resumes an abandoned
// application frame merely to reach a new context.
struct Runtime {
  long pid = 0;
  Stack home{}, coordinator{};
  Stack *active = nullptr, *origin = nullptr;
  uint64_t home_handle = 0, peer_handle = 0, generation = 0;
  void *mapping = nullptr;
  Target target{};
  Stack *owners = nullptr;
  struct OwnershipUndo {
    Stack *destination = nullptr, *previous = nullptr, *next = nullptr;
    bool removed = false, inserted = false;
  } ownership_undo{};
  void *exit_result = nullptr;
  mmix::ThreadResultKind exit_kind = mmix::ThreadResultKind::Unpublished;
  int exit_integer = 0;
  uint64_t exit_mask = 0;
  int error = 0;
  mmix_rstack_jump jump{};
  unsigned long jump_arithmetic = 0;
  Gate gate{};
  UnwindRoot gate_root{};
  const ucontext_t *capture = nullptr, *capture_target = nullptr;
  unsigned long initial_capture = 0;
  uint64_t capture_mask = 0;
  // Kernel capture requires one VMA. Page-contained TLS staging admits a
  // public ucontext whose storage straddles an ELF data/BSS VMA boundary.
  alignas(512) unsigned char capture_buffer[MMIX_CONTEXT_CAPTURE_SPACE]{};
};
static LIBC_CONSTINIT LIBC_THREAD_LOCAL Runtime runtime;
static LIBC_CONSTINIT LIBC_THREAD_LOCAL
    mmix::CleanupContext coordinator_cleanup;
extern "C" {
void __llvm_libc_mmix_context_gateway();
[[noreturn]] void __llvm_libc_mmix_jump_landing();
[[noreturn]] void __llvm_libc_mmix_jump_fail();
void __llvm_libc_mmix_context_invoke(void (*)(), const unsigned long *, size_t);
}
static_assert(sizeof(Record) <= sizeof(mcontext_t));
static_assert(offsetof(ucontext_t, uc_mcontext) == 168);
static_assert(sizeof(UnwindRoot) == 56 && sizeof(Gate) == 136);
static_assert(MMIX_RSTACK_CONTEXT_VERSION == 1);
static Record &record(ucontext_t *u) {
  return *reinterpret_cast<Record *>(&u->uc_mcontext);
}
static const Record &record(const ucontext_t *u) {
  return *reinterpret_cast<const Record *>(&u->uc_mcontext);
}
static long call(unsigned long op, unsigned long a = 0, unsigned long b = 0,
                 unsigned long c = 0) {
  return syscall_impl(__NR_mmix_rstack_context, op, a, b, c, 0, 0);
}
static int failure(int error) {
  libc_errno = error;
  return -1;
}
static uint64_t block() {
  uint64_t all = ~uint64_t(0), old = 0;
  if (syscall_impl(__NR_rt_sigprocmask, SIG_SETMASK,
                   reinterpret_cast<long>(&all), reinterpret_cast<long>(&old),
                   8))
    __builtin_trap();
  return old;
}
static void mask(uint64_t value) {
  if (syscall_impl(__NR_rt_sigprocmask, SIG_SETMASK,
                   reinterpret_cast<long>(&value), 0, 8))
    __builtin_trap();
}
extern "C" void *__cxa_get_globals_fast()
    __attribute__((weak, visibility("default")));
extern "C" intptr_t __cxa_mmix_context_v1(unsigned, void *)
    __attribute__((weak, visibility("default")));
extern "C" intptr_t __libunwind_mmix_propagation_v1(unsigned, void *)
    __attribute__((weak, visibility("default")));
static void **propagation_slot() {
  return __libunwind_mmix_propagation_v1
             ? reinterpret_cast<void **>(
                   __libunwind_mmix_propagation_v1(3, nullptr))
             : nullptr;
}
static bool propagating(Stack *s) {
  return s && s->propagation_state && __libunwind_mmix_propagation_v1 &&
         (__libunwind_mmix_propagation_v1(4, s->propagation_state) & 1);
}
static bool propagation_idle() {
  return !__libunwind_mmix_propagation_v1 ||
         (__libunwind_mmix_propagation_v1(0, nullptr) > 0 &&
          __libunwind_mmix_propagation_v1(0, nullptr) <= 64 &&
          __libunwind_mmix_propagation_v1(1, nullptr) == 8 &&
          !(__libunwind_mmix_propagation_v1(4, nullptr) & 6));
}
static int admission_error() {
  return __libunwind_mmix_propagation_v1 &&
                 (__libunwind_mmix_propagation_v1(4, nullptr) & 4)
             ? ENOMEM
             : EBUSY;
}
using ExceptionProvider = intptr_t (*)(unsigned, void *);
static LIBC_CONSTINIT LIBC_THREAD_LOCAL ExceptionProvider registered_provider;
static LIBC_CONSTINIT LIBC_THREAD_LOCAL ExceptionProvider fork_provider;
static ExceptionProvider exception_provider() {
  return registered_provider ? registered_provider : __cxa_mmix_context_v1;
}
extern "C" __attribute__((visibility("default"))) int
__llvm_libc_mmix_context_register(ExceptionProvider provider) {
  if (!provider || (registered_provider && registered_provider != provider) ||
      (__cxa_mmix_context_v1 && __cxa_mmix_context_v1 != provider))
    return ENOTSUP;
  registered_provider = provider;
  return 0;
}
static void **exception_slot() {
  return exception_provider()
             ? reinterpret_cast<void **>(exception_provider()(3, nullptr))
             : nullptr;
}
static bool caught(Stack *s) {
  return s->exception_state && exception_provider() &&
         (exception_provider()(4, s->exception_state) & 1);
}
static bool retained_frames(Stack *s) {
  return s->exception_state && exception_provider() &&
         (exception_provider()(4, s->exception_state) & 4);
}
static bool exception_idle() {
  if (!exception_provider())
    return !__cxa_get_globals_fast;
  return exception_provider()(0, nullptr) > 0 &&
         exception_provider()(0, nullptr) <= 64 &&
         exception_provider()(1, nullptr) == 8 &&
         !(exception_provider()(4, nullptr) & 2);
}
static bool idle() {
  auto *c = mmix::current_control;
  if (!c || c->vfork_state || !c->unwind_root.active ||
      c->unwind_root.kind != mmix::UnwindRootKind::Thread ||
      !mmix::context_unwind_idle(true) ||
      !mmix::cleanup_context_dispatch_idle() || mmix::jump_cleanup_head ||
      c->cancellation_point.load() || c->cancellation_transfer.load() ||
      c->cancellation_suppression.load() || c->cancellation.terminal())
    return false;
#ifdef LIBC_MMIX_SHARED_STARTUP
  if (c->loader_scopes.load() || c->loader_callbacks.load())
    return false;
#endif
  if (!exception_idle() || !propagation_idle())
    return false;
  mmix_rstack_query q{};
  return !syscall_impl(__NR_mmix_rstack_query, reinterpret_cast<long>(&q)) &&
         q.chain_id == c->unwind_root.chain;
}
static int initialize() {
  long version = call(MMIX_RSTACK_CTX_QUERY);
  if (version < 0)
    return static_cast<int>(-version);
  if (version != MMIX_RSTACK_CONTEXT_VERSION)
    return ENOTSUP;
  long pid = syscall_impl(__NR_getpid);
  if (runtime.pid != pid) {
    // A child inherits its running stack, but not the parent's context handles.
    uintptr_t low = runtime.active ? runtime.active->low : 0;
    uintptr_t high = runtime.active ? runtime.active->high : 0;
    void *old_mapping = runtime.mapping;
    runtime = Runtime{};
    runtime.pid = pid;
    runtime.home.low = low;
    runtime.home.high = high;
    runtime.active = &runtime.home;
    if (old_mapping)
      syscall_impl(__NR_munmap, reinterpret_cast<long>(old_mapping), 2 * AREA);
  }
  if (!runtime.active->cleanup)
    runtime.active->cleanup = &mmix::current_cleanup_context();
  if (auto **slot = exception_slot())
    runtime.active->exception_state = *slot;
  if (auto **slot = propagation_slot())
    runtime.active->propagation_state = *slot;
  mmix::jump_context = runtime.active;
  runtime.active->root = mmix::current_control->unwind_root;
  if (runtime.generation < runtime.active->root.generation)
    runtime.generation = runtime.active->root.generation;
  return 0;
}
static uint64_t requested(uint64_t value, uint64_t previous) {
  uint64_t result = mmix::public_replacement_mask(value, previous);
  return mmix::cancellation_private_block() ? result | mmix::CANCEL_MASK
                                            : result & ~mmix::CANCEL_MASK;
}
static int target(const ucontext_t *u, uint64_t previous, Target &out) {
  if (!u || u->uc_flags != MAGIC)
    return EINVAL;
  const auto &r = record(u);
  if (r.kind == Invalid)
    return r.error ? r.error : EINVAL;
  if (r.pid != runtime.pid || r.owner != mmix::current_control || !r.stack ||
      (r.kind != Captured && r.kind != Prepared))
    return EINVAL;
  if (r.kind == Captured && (!r.root.active || r.root.owner != r.owner))
    return EINVAL;
  if (r.kind == Captured &&
      (!r.stack->cleanup || !mmix::cleanup_context_at_checkpoint(
                                *r.stack->cleanup, r.cleanup_checkpoint)))
    return EBUSY;
  out.record = r;
  out.object = u;
  out.mask = requested(u->uc_sigmask.__signals[0], previous);
  reinterpret_cast<mmix_context_image_header *>(out.record.opaque)->mask =
      out.mask;
  return 0;
}
static mmix_context_gate gateway(Stack *s, const UnwindRoot &root,
                                 const ucontext_t *u = nullptr) {
  void **slot = exception_slot();
  if (slot && !s->exception_state) {
    exception_provider()(2, s->exception_storage);
    s->exception_state = s->exception_storage;
  }
  void **propagation = propagation_slot();
  if (propagation && !s->propagation_state) {
    __libunwind_mmix_propagation_v1(2, s->propagation_storage);
    s->propagation_state = s->propagation_storage;
  }
  runtime.gate_root = root;
  runtime.gate = {&mmix::current_control->unwind_root,
                  &runtime.gate_root,
                  &runtime.active,
                  s,
                  &runtime.capture,
                  u,
                  &runtime.initial_capture,
                  0,
#ifdef LIBC_MMIX_SHARED_STARTUP
                  &mmix::current_control->loader_chain,
#else
                  nullptr,
#endif
                  root.chain,
                  &mmix::jump_context,
                  mmix::cleanup_context_slot(),
                  s == &runtime.coordinator ? &coordinator_cleanup : s->cleanup,
                  slot,
                  s->exception_state,
                  propagation,
                  s->propagation_state};
  return {reinterpret_cast<uintptr_t>(__llvm_libc_mmix_context_gateway),
          reinterpret_cast<uintptr_t>(&runtime.gate)};
}
extern "C" bool __llvm_libc_mmix_context_bounds(uintptr_t *low,
                                                uintptr_t *high) {
  if (!runtime.active || runtime.active == &runtime.coordinator ||
      !runtime.active->low || !runtime.active->high)
    return false;
  *low = runtime.active->low;
  *high = runtime.active->high;
  return true;
}
extern "C" void __llvm_libc_mmix_context_cleanup() {
  if (runtime.mapping) {
    void *p = runtime.mapping;
    runtime.mapping = nullptr;
    syscall_impl(__NR_munmap, reinterpret_cast<long>(p), 2 * AREA);
  }
}
static void unlink_owner(Stack *s) {
  if (!s->owned)
    return;
  if (s->previous_owner)
    s->previous_owner->next_owner = s->next_owner;
  else
    runtime.owners = s->next_owner;
  if (s->next_owner)
    s->next_owner->previous_owner = s->previous_owner;
  s->previous_owner = s->next_owner = nullptr;
  s->owned = false;
}
static void prepare_ownership(Stack *source, Stack *destination) {
  auto &u = runtime.ownership_undo;
  u = {destination, destination->previous_owner, destination->next_owner,
       destination->owned, false};
  unlink_owner(destination);
  if ((source->cleanup && source->cleanup->head.__record) || caught(source) ||
      propagating(source) || retained_frames(source)) {
    if (source->owned)
      __builtin_trap();
    source->next_owner = runtime.owners;
    if (runtime.owners)
      runtime.owners->previous_owner = source;
    runtime.owners = source;
    source->owned = u.inserted = true;
  }
}
static void rollback_ownership() {
  auto &u = runtime.ownership_undo;
  if (u.inserted)
    unlink_owner(runtime.origin);
  if (u.removed) {
    auto *s = u.destination;
    s->previous_owner = u.previous;
    s->next_owner = u.next;
    if (u.previous)
      u.previous->next_owner = s;
    else
      runtime.owners = s;
    if (u.next)
      u.next->previous_owner = s;
    s->owned = true;
  }
  u = {};
}

static int resume(Target &t) {
  auto gate = gateway(t.record.stack, t.record.root, t.object);
  long result = call(MMIX_RSTACK_CTX_RESUME_LIVE,
                     reinterpret_cast<uintptr_t>(t.record.opaque),
                     reinterpret_cast<uintptr_t>(&gate));
  return static_cast<int>(-result);
}
static void invoke(void *argument);
[[noreturn]] static void start(void *argument) {
  auto *s = static_cast<Startup *>(argument);
  auto &root = mmix::current_control->unwind_root;
  if (runtime.generation == UINT64_MAX)
    __builtin_trap();
  root.active = false;
  root.generation = runtime.generation;
  mmix::run_with_context_root(*mmix::current_control, invoke, s);
  LIBC_NAMESPACE::abort();
}
static mmix_context_create fresh(Stack *stack, uint64_t desired) {
  auto *s = reinterpret_cast<Startup *>(stack);
  s->mask = desired;
  return {MMIX_RSTACK_CONTEXT_VERSION,
          sizeof(mmix_context_create),
          stack->low,
          stack->high - stack->low,
          stack->high,
          reinterpret_cast<uintptr_t>(start),
          reinterpret_cast<uintptr_t>(s),
          ~uint64_t(0)};
}
// All coordinator execution keeps signals blocked. The gate installs the
// destination root and TLS identity before the kernel restores its user mask.
[[noreturn]] static void coordinate(void *) {
  for (;;) {
    Stack *destination =
        runtime.error ? runtime.origin : runtime.target.record.stack;
    if (destination == &runtime.home) {
      auto gate = gateway(&runtime.home, runtime.home.root);
      long result = call(MMIX_RSTACK_CTX_SWAP_GATED, runtime.home_handle,
                         reinterpret_cast<uintptr_t>(&runtime.peer_handle),
                         reinterpret_cast<uintptr_t>(&gate));
      if (result < 0)
        __builtin_trap();
      continue;
    }
    mmix_context_transfer transfer{};
    transfer.output = reinterpret_cast<uintptr_t>(runtime.coordinator.image);
    transfer.capacity = runtime.coordinator.capacity;
    mmix_context_gate gate;
    if (!runtime.error && runtime.target.record.kind == Prepared) {
      transfer.fresh = fresh(destination, runtime.target.mask);
      gate = gateway(destination, UnwindRoot{});
    } else {
      auto *image =
          static_cast<mmix_context_image_header *>(destination->image);
      transfer.input = reinterpret_cast<uintptr_t>(image);
      transfer.length = image->bytes;
      if (!runtime.error && runtime.target.record.kind != Jump &&
          runtime.target.record.kind != Terminal)
        transfer.capture =
            reinterpret_cast<uintptr_t>(runtime.target.record.opaque);
      gate = gateway(destination,
                     runtime.error ? destination->root
                                   : runtime.target.record.root,
                     runtime.error ? nullptr : runtime.target.object);
    }
    transfer.gateway = gate.pc;
    transfer.argument = gate.argument;
    long result =
        call(MMIX_RSTACK_CTX_TRANSFER, reinterpret_cast<uintptr_t>(&transfer));
    if (result < 0) {
      if (runtime.error)
        __builtin_trap();
      runtime.error = static_cast<int>(-result);
    }
  }
}
static int coordinator() {
  if (runtime.peer_handle)
    return 0;
  if (!runtime.mapping) {
    long p = syscall_impl(__NR_mmap, 0, 2 * AREA, PROT_READ | PROT_WRITE,
                          MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p < 0 && p >= -4095)
      return static_cast<int>(-p);
    runtime.mapping = reinterpret_cast<void *>(p);
    runtime.coordinator.image = runtime.mapping;
    runtime.coordinator.capacity = AREA;
    runtime.coordinator.low = static_cast<uintptr_t>(p) + AREA;
    runtime.coordinator.high = static_cast<uintptr_t>(p) + 2 * AREA;
  }
  mmix_context_create req{MMIX_RSTACK_CONTEXT_VERSION,
                          sizeof(req),
                          runtime.coordinator.low,
                          AREA,
                          runtime.coordinator.high,
                          reinterpret_cast<uintptr_t>(coordinate),
                          0,
                          ~uint64_t(0)};
  long result = call(MMIX_RSTACK_CTX_CREATE, reinterpret_cast<uintptr_t>(&req),
                     reinterpret_cast<uintptr_t>(&runtime.peer_handle));
  return static_cast<int>(-result);
}
[[noreturn]] static void propagation_takeover(void *exception) {
  if (!runtime.active || !propagating(runtime.active) ||
      !exception_provider() || !mmix::current_control->cancellation.terminal())
    __llvm_libc_mmix_jump_fail();
  // Takeover ends this propagation before deletion callbacks can recycle its
  // storage and start a different exception at the same address.
  __libunwind_mmix_propagation_v1(7, exception);
  exception_provider()(9, exception);
  runtime.active->returning_suspension = false;
  mmix::unwind_context_after_claim(runtime.exit_result, runtime.exit_kind,
                                   runtime.exit_integer, runtime.exit_mask);
}
static int transfer(Target &to, uint64_t previous) {
  if (to.record.kind == Captured && to.record.stack == runtime.active) {
    int error = resume(to);
    mask(previous);
    return failure(error);
  }
  int error = coordinator();
  if (error) {
    mask(previous);
    return failure(error);
  }
  runtime.origin = runtime.active;
  runtime.origin->root = mmix::current_control->unwind_root;
  runtime.target = to;
  runtime.error = 0;
  bool new_foreign = false;
  if (runtime.origin->exception_state) {
    intptr_t retained =
        exception_provider()(5, runtime.origin->exception_state);
    if (retained < 0) {
      mask(previous);
      return failure(static_cast<int>(-retained));
    }
    new_foreign = retained != 0;
  }
  prepare_ownership(runtime.origin, to.record.stack);
  for (;;) {
    auto gate = gateway(&runtime.coordinator, UnwindRoot{});
    long result;
    if (runtime.active == &runtime.home) {
      result = call(MMIX_RSTACK_CTX_SWAP_GATED, runtime.peer_handle,
                    reinterpret_cast<uintptr_t>(&runtime.home_handle),
                    reinterpret_cast<uintptr_t>(&gate));
    } else {
      auto *image =
          static_cast<mmix_context_image_header *>(runtime.coordinator.image);
      mmix_context_transfer q{};
      q.output = reinterpret_cast<uintptr_t>(runtime.active->image);
      q.capacity = runtime.active->capacity;
      q.input = reinterpret_cast<uintptr_t>(image);
      q.length = image->bytes;
      q.gateway = gate.pc;
      q.argument = gate.argument;
      result = call(MMIX_RSTACK_CTX_TRANSFER, reinterpret_cast<uintptr_t>(&q));
    }
    if (result < 0) {
      if (new_foreign)
        exception_provider()(6, runtime.origin->exception_state);
      rollback_ownership();
      mask(previous);
      return failure(static_cast<int>(-result));
    }
    if (runtime.error) {
      if (new_foreign)
        exception_provider()(6, runtime.origin->exception_state);
      rollback_ownership();
      error = runtime.error;
      runtime.error = 0;
      mask(previous);
      return failure(error);
    }
    if (runtime.target.record.kind == Terminal) {
      if (propagating(runtime.active)) {
        exception_provider()(11, nullptr);
        if (!runtime.active->returning_suspension ||
            __libunwind_mmix_propagation_v1(
                6, reinterpret_cast<void *>(propagation_takeover)))
          __llvm_libc_mmix_jump_fail();
        Target continuation = runtime.target;
        continuation.record.kind = Captured;
        __builtin_memcpy(continuation.record.opaque,
                         runtime.active->return_site,
                         MMIX_CONTEXT_CAPTURE_SPACE);
        reinterpret_cast<mmix_context_image_header *>(
            continuation.record.opaque)
            ->mask = runtime.exit_mask;
        resume(continuation);
        __llvm_libc_mmix_jump_fail();
      }
      mmix::unwind_context_after_claim(runtime.exit_result, runtime.exit_kind,
                                       runtime.exit_integer, runtime.exit_mask);
    }
    if (runtime.target.record.kind == Jump) {
      // Unlike setcontext, longjmp retains the invocation floating environment.
      fputil::FEnv::write(runtime.jump_arithmetic);
      syscall_impl(__NR_mmix_rstack_jump,
                   reinterpret_cast<long>(&runtime.jump));
      __llvm_libc_mmix_jump_fail();
    }
    // Only the original domain returns here on a successful routed restore.
    // Peer windows are entered through their captured caller continuation.
    if (runtime.active != &runtime.home)
      __builtin_trap();
    runtime.error = resume(runtime.target);
    // A rejected home capture must report back to the still-live origin.
  }
}
// Called only after a root and its managed cursor have been consumed. A
// successful route never returns and never resumes the application's saved PC.
extern "C" bool __llvm_libc_mmix_context_drain(void *result,
                                               mmix::ThreadResultKind kind,
                                               int integer_result) {
  if (exception_provider())
    exception_provider()(12, nullptr);
  if (!runtime.owners)
    return false;
  runtime.exit_mask = block();
  if (runtime.pid != syscall_impl(__NR_getpid) ||
      !mmix::current_control->cancellation.terminal() ||
      mmix::current_control->unwind_root.active ||
      !mmix::context_unwind_idle() || !mmix::cleanup_context_dispatch_idle())
    __builtin_trap();
  runtime.exit_result = result;
  runtime.exit_kind = kind;
  runtime.exit_integer = integer_result;
  Target to;
  to.record.kind = Terminal;
  to.record.stack = runtime.owners;
  to.record.root = runtime.owners->root;
  transfer(to, ~uint64_t(0));
  __builtin_trap();
}
extern "C" int __llvm_libc_mmix_context_fork_prepare() {
  if (fork_provider)
    return EAGAIN;
  auto provider = exception_provider();
  if (!provider)
    return 0;
  int error = static_cast<int>(provider(7, nullptr));
  if (!error)
    fork_provider = provider;
  return error;
}
extern "C" void __llvm_libc_mmix_context_fork_finish() {
  auto provider = fork_provider;
  fork_provider = nullptr;
  if (provider)
    provider(8, nullptr);
}

extern "C" int __llvm_libc_mmix_context_fork_admit() {
  if (runtime.pid != syscall_impl(__NR_getpid))
    return 0;
  for (auto *s = runtime.owners; s; s = s->next_owner)
    if (caught(s) || propagating(s))
      return ENOTSUP;
  return 0;
}

// Fork copies pending callbacks but does not preserve inactive context handles.
// Drop their copied leases after the child loader is ready, without callbacks.
extern "C" void __llvm_libc_mmix_context_fork_child() {
  while (runtime.owners) {
    auto *s = runtime.owners;
    unlink_owner(s);
    mmix::discard_fork_cleanup_context(*s->cleanup);
    if (s->exception_state && exception_provider())
      exception_provider()(16, s->exception_state);
    s->root.active = false;
  }
}

// The save bridge records a descriptor only when its cleanup checkpoint is
// empty. No registry retains abandoned application stacks or jump buffers.
extern "C" void __llvm_libc_mmix_context_jump(const __jmp_buf *env, int value,
                                              unsigned long desired) {
  Stack *destination = nullptr;
  if (env->save_mask & 2) {
    destination = reinterpret_cast<Stack *>(env->save_mask & ~7UL);
    if (!destination || destination->root.owner != mmix::current_control)
      __llvm_libc_mmix_jump_fail();
  }
  if (!runtime.active || !runtime.mapping ||
      runtime.pid != syscall_impl(__NR_getpid))
    return;
  mmix_rstack_query current{};
  if (syscall_impl(__NR_mmix_rstack_query, reinterpret_cast<long>(&current)) ||
      current.chain_id == env->chain_id)
    return;
  // A signal handler must retain the ordinary ancestor-jump path.
  if (current.chain_id != mmix::current_control->unwind_root.chain)
    return;
  if (!destination && !(env->save_mask & ~1UL) &&
      env->chain_id == runtime.home.root.chain)
    destination = &runtime.home;
  if (!destination)
    return;
  if ((env->save_mask & 4) || !idle() || propagating(runtime.active) ||
      destination == runtime.active || !destination->root.active ||
      destination->root.owner != mmix::current_control ||
      destination->root.chain != env->chain_id ||
      (destination != &runtime.home &&
       (env->stack_pointer < destination->low ||
        env->stack_pointer > destination->high)))
    __llvm_libc_mmix_jump_fail();
  Target to;
  to.record.kind = Jump;
  to.record.stack = destination;
  to.record.root = destination->root;
  runtime.jump_arithmetic = fputil::FEnv::read();
  runtime.jump = {
      env->chain_id,
      reinterpret_cast<uintptr_t>(__llvm_libc_mmix_jump_landing),
      reinterpret_cast<uintptr_t>(env),
      static_cast<unsigned long>(static_cast<long>(value ? value : 1)),
      MMIX_RSTACK_JUMP_SETMASK,
      desired};
  transfer(to, ~uint64_t(0));
  __llvm_libc_mmix_jump_fail();
}
int activate(const ucontext_t *u) {
  uint64_t previous = block();
  if (!idle()) {
    mask(previous);
    return failure(admission_error());
  }
  int error = initialize();
  Target to;
  if (!error)
    error = target(u, previous, to);
  if (error) {
    mask(previous);
    return failure(error);
  }
  if (to.record.stack != runtime.active && propagating(runtime.active)) {
    mask(previous);
    return failure(EBUSY);
  }
  return transfer(to, previous);
}
static intptr_t capture(ucontext_t *u, const ucontext_t *to) {
  if (!u || u == to)
    return failure(EINVAL);
  uint64_t previous = block();
  if (!idle()) {
    mask(previous);
    return failure(admission_error());
  }
  int error = initialize();
  Target checked;
  if (!error && to)
    error = target(to, previous, checked);
  if (error) {
    mask(previous);
    return failure(error);
  }
  Record r{};
  r.kind = Captured;
  r.pid = runtime.pid;
  r.owner = mmix::current_control;
  r.stack = runtime.active;
  r.root = r.owner->unwind_root;
  r.arithmetic = fputil::FEnv::read();
  r.cleanup_checkpoint = mmix::current_cleanup_context().head;
  record(u) = r;
  u->uc_flags = MAGIC;
  u->uc_sigmask = {};
  u->uc_sigmask.__signals[0] = previous & ~mmix::private_signal_mask;
  runtime.capture = u;
  runtime.capture_target = to;
  runtime.initial_capture = 1;
  runtime.capture_mask = previous;
  return reinterpret_cast<intptr_t>(runtime.capture_buffer);
}
extern "C" intptr_t __llvm_libc_mmix_context_prepare_get(ucontext_t *u) {
  return capture(u, nullptr);
}
extern "C" intptr_t __llvm_libc_mmix_context_prepare_swap(ucontext_t *u,
                                                          const ucontext_t *v) {
  return capture(u, v);
}
extern "C" int __llvm_libc_mmix_context_finish(long status) {
  if (status < 0) {
    const_cast<ucontext_t *>(runtime.capture)->uc_flags = 0;
    mask(runtime.capture_mask);
    return failure(static_cast<int>(-status));
  }
  if (!runtime.initial_capture)
    return 0;
  runtime.initial_capture = 0;
  __builtin_memcpy(record(const_cast<ucontext_t *>(runtime.capture)).opaque,
                   runtime.capture_buffer, MMIX_CONTEXT_CAPTURE_SPACE);
  uint64_t previous = runtime.capture_mask;
  if (runtime.capture_target) {
    Target to;
    int error = target(runtime.capture_target, previous, to);
    if (error) {
      mask(previous);
      return failure(error);
    }
    __builtin_memcpy(runtime.active->return_site,
                     record(const_cast<ucontext_t *>(runtime.capture)).opaque,
                     MMIX_CONTEXT_CAPTURE_SPACE);
    runtime.active->returning_suspension = true;
    return transfer(to, previous);
  }
  mask(previous);
  return 0;
}
void prepare(ucontext_t *u, void (*function)(), int argc, va_list ap) {
  if (!u)
    return;
  Record old{};
  bool initialized = u->uc_flags == MAGIC && record(u).kind == Captured;
  if (initialized)
    old = record(u);
  auto reject = [&](int e) {
    record(u) = {};
    record(u).error = e;
    u->uc_flags = MAGIC;
  };
  if (!initialized || !function || argc < 0 || u->uc_stack.ss_flags ||
      (reinterpret_cast<uintptr_t>(function) & 3)) {
    reject(EINVAL);
    return;
  }
  uintptr_t begin = reinterpret_cast<uintptr_t>(u->uc_stack.ss_sp);
  size_t length = u->uc_stack.ss_size;
  if (begin > UINTPTR_MAX - length || begin > UINTPTR_MAX - 7) {
    reject(EINVAL);
    return;
  }
  uintptr_t low = (begin + 7) & ~uintptr_t(7),
            high = (begin + length) & ~uintptr_t(7);
  size_t count =
      static_cast<size_t>(argc) < 16 ? 16 : static_cast<size_t>(argc);
  if (count > (SIZE_MAX - sizeof(Startup)) / 8 || high <= low) {
    reject(ENOMEM);
    return;
  }
  size_t bytes = sizeof(Startup) + count * 8;
  size_t image = ((high - low) / 2) & ~size_t(7);
  if (image < 8192 || bytes > high - low - image ||
      high - low - image - bytes < MIN_ORDINARY) {
    reject(ENOMEM);
    return;
  }
  auto *s = reinterpret_cast<Startup *>(high - bytes);
  new (s) Startup{};
  s->stack.cleanup = &s->cleanup;
  s->stack.low = low + image;
  s->stack.high = reinterpret_cast<uintptr_t>(s);
  s->stack.image = reinterpret_cast<void *>(low);
  s->stack.capacity = image;
  s->function = function;
  s->link = u->uc_link;
  s->argc = static_cast<unsigned long>(argc);
  s->arithmetic = old.arithmetic;
  s->arguments = reinterpret_cast<unsigned long *>(s + 1);
  for (size_t i = 0; i < count; ++i)
    s->arguments[i] =
        i < static_cast<size_t>(argc)
            ? static_cast<unsigned long>(static_cast<long>(va_arg(ap, int)))
            : 0;
  record(u) = old;
  record(u).kind = Prepared;
  record(u).stack = &s->stack;
}
static void invoke(void *argument) {
  auto *s = static_cast<Startup *>(argument);
  mmix::jump_context = &s->stack;
  s->stack.root = mmix::current_control->unwind_root;
  runtime.generation = s->stack.root.generation;
#ifdef LIBC_MMIX_SHARED_STARTUP
  mmix::current_control->loader_chain = s->stack.root.chain;
#endif
  fputil::FEnv::write(s->arithmetic);
  mask(s->mask);
  __llvm_libc_mmix_context_invoke(s->function, s->arguments, s->argc);
  if (exception_provider())
    exception_provider()(12, nullptr);
  if (s->link) {
    activate(s->link);
    LIBC_NAMESPACE::abort();
  }
  LIBC_NAMESPACE::pthread_exit(nullptr);
}
} // namespace mmix_context
} // namespace LIBC_NAMESPACE_DECL
