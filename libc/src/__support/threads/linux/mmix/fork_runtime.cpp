//===-- MMIX Linux fork runtime snapshot ----------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#include "fork_runtime.h"
#ifdef LIBC_MMIX_CANCELLATION_WINDOWS
#include "cancellation_point.h"
#endif
#include "credentials.h"
#include "fork_transport.h"
#include "hdr/errno_macros.h"
#include "hdr/signal_macros.h"
#include "main_thread.h"
#include "once.h"
#ifdef LIBC_MMIX_ROBUST_MUTEX
#include "robust_mutex.h"
#endif
#include "src/__support/CPP/new.h"
#include "src/__support/File/file.h"
#include "src/__support/OSUtil/exit.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/stdio/stderr.h"
#include "src/stdio/stdin.h"
#include "src/stdio/stdout.h"
#include "src/stdlib/environ_internal.h"
#include "src/stdlib/linux/mmix/allocator.h"
#include "thread_finish.h"
#include "thread_reaper.h"
#ifdef LIBC_MMIX_SHARED_STARTUP
#include "src/dlfcn/linux/mmix/loading.h"
#endif
#include <sys/syscall.h>
extern "C" bool __llvm_libc_mmix_atomic_try_prepare_fork()
    __attribute__((weak, visibility("hidden")));
extern "C" void __llvm_libc_mmix_atomic_finish_fork()
    __attribute__((weak, visibility("hidden")));
namespace LIBC_NAMESPACE_DECL {
// Optional providers must not be pulled into a static link merely by fork.
extern Mutex handler_list_mtx __attribute__((weak));
namespace internal {
bool try_lock_domain_bindings_for_fork() __attribute__((weak));
void unlock_domain_bindings_after_fork() __attribute__((weak));
bool try_lock_message_results_for_fork() __attribute__((weak));
void unlock_message_results_after_fork() __attribute__((weak));
bool try_lock_random48_for_fork() __attribute__((weak));
void unlock_random48_after_fork() __attribute__((weak));
bool try_lock_random_for_fork() __attribute__((weak));
void unlock_random_after_fork() __attribute__((weak));
bool try_lock_log_for_fork() __attribute__((weak));
void finish_log_fork(bool) __attribute__((weak));
pid_t normal_exit_fork_owner(bool *) __attribute__((weak));
bool rebind_normal_exit_fork_owner(pid_t) __attribute__((weak));
pid_t quick_exit_fork_owner() __attribute__((weak));
bool rebind_quick_exit_fork_owner(pid_t) __attribute__((weak));
pid_t last_thread_exit_fork_owner() __attribute__((weak));
bool rebind_last_thread_exit_fork_owner(pid_t) __attribute__((weak));
} // namespace internal
namespace mmix {
extern "C" void __llvm_libc_mmix_context_fork_child()
    __attribute__((weak, visibility("hidden")));
int prepare_notification_fork(bool, bool *, bool) __attribute__((weak));
void finish_notification_fork(bool) __attribute__((weak));
void close_notification_admission() __attribute__((weak));
int prepare_aio_fork(bool, bool *, bool) __attribute__((weak));
int freeze_aio_fork() __attribute__((weak));
void thaw_aio_fork(bool) __attribute__((weak));
void finish_aio_fork(bool) __attribute__((weak));
void close_aio_admission() __attribute__((weak));
namespace {
struct alignas(8) Serializer {
  RawMutex mutex;
};
LIBC_CONSTINIT Serializer serializer;
LIBC_CONSTINIT LIBC_THREAD_LOCAL bool active_fork = false;
} // namespace

bool ForkOperation::active_on_this_thread() { return active_fork; }

ForkOperation::ForkOperation(bool minimal, bool allow_vfork) : minimal(minimal) {
  if (active_fork) {
    error_code = EDEADLK;
    return;
  }
  caller = current_control;
  if (!caller || !caller->fork_recovery.allows_fork()) {
    error_code = ENOTSUP;
    return;
  }
  if (caller->vfork_state) {
    long tid = syscall_impl<long>(SYS_gettid);
    if (!allow_vfork || tid <= 0 || tid == caller->attributes.tid) {
      error_code = EAGAIN;
      return;
    }
    from_vfork = true;
  }
  // Mask before the minimal census too: its try_lock can succeed, and a
  // handler must not reenter the registry while this thread owns that lock.
  uint64_t full =
      minimal || from_vfork ? UINT64_MAX : UINT64_MAX & ~CREDENTIAL_MASK;
  long result = syscall_impl<long>(SYS_rt_sigprocmask, SIG_SETMASK, &full,
                                   &saved_mask, sizeof(saved_mask));
  if (result < 0) {
    error_code = int(-result);
    return;
  }
  if (result)
    __builtin_trap();
  masked = true;
#ifdef LIBC_MMIX_UNWIND_ROOTS
  if (from_vfork && !ordinary_fork_context(*caller)) {
    error_code = EAGAIN;
    return;
  }
#endif
  if (minimal) {
#ifdef LIBC_MMIX_UNWIND_ROOTS
    // Reject interrupted execution before acquiring runtime locks. The census
    // includes unreaped helpers, not merely the caller's creation history.
    if (!ordinary_fork_context(*caller) &&
        !active_cleanup_spawn_context(*caller)) {
      error_code = EAGAIN;
      return;
    }
    // Active stack cleanup has a separate census after signals are masked and
    // operation suppression is installed. It must not use the Running census.
    if (ordinary_fork_context(*caller))
      select_continuation();
    if (ordinary_fork_context(*caller) &&
        !thread_registry.quiescent_fork_caller(*caller, continuation)) {
      error_code = EAGAIN;
      return;
    }
#else
    error_code = ENOTSUP;
    return;
#endif
#ifdef LIBC_MMIX_SHARED_STARTUP
    // Shared TSS drains and __cxa_finalize retain a cancellation scope across
    // user code, outside loader transactions. A certified ordinary exit
    // callback may preserve that single scope; prepare_runtime must still
    // prove the loader is quiescent. Never admit a loader callback itself.
    const auto scopes = caller->loader_scopes.load();
    if ((scopes && !active_cleanup_spawn_context(*caller) &&
         !(scopes == 1 && continuation != ForkContinuation::Ordinary)) ||
        caller->loader_callbacks.load()) {
      error_code = EAGAIN;
      return;
    }
#endif
  }
  if (!serializer.mutex.try_lock()) {
    error_code = EAGAIN;
    return;
  }
  serial = active_fork = true;
  select_continuation();
  suppression_baseline =
      from_vfork || continuation == ForkContinuation::QuickCallback ? 1 : 0;
  if (caller->cancellation_transfer.load() ||
      caller->cancellation_point.load() ||
      caller->cancellation_suppression.load() != suppression_baseline) {
    error_code = EAGAIN;
    return;
  }
  caller->cancellation_suppression.fetch_add(1);
  suppressed = true;
  if (minimal && continuation == ForkContinuation::ActiveStackCleanup) {
    if (!thread_registry.freeze_active_cleanup_for_fork(*caller)) {
      if (!thread_registry.freeze_active_cleanup_for_fork(
              *caller, ForkSnapshot::TerminalExecOnly)) {
        error_code = EAGAIN;
        return;
      }
      snapshot = ForkSnapshot::TerminalExecOnly;
    }
    thread_registry.release_after_fork();
  }
  // Finish shared environment bootstrap before copying its initializing state.
  // Environment mutation still requires application synchronization.
  (void)internal::EnvironmentManager::get_instance();
}

void ForkOperation::select_continuation() {
#ifdef LIBC_MMIX_UNWIND_ROOTS
  if (from_vfork)
    return;
  bool during = false;
  if (serial && capture_active_fork_cleanup(*caller, this)) {
    continuation = ForkContinuation::ActiveStackCleanup;
    continuation_root = caller->unwind_root;
  } else if (internal::quick_exit_fork_owner &&
      internal::rebind_quick_exit_fork_owner &&
      internal::quick_exit_fork_owner() == caller->attributes.tid &&
      ordinary_fork_context(*caller)) {
    continuation = ForkContinuation::QuickCallback;
    continuation_root = caller->unwind_root;
  } else if (internal::last_thread_exit_fork_owner &&
      internal::rebind_last_thread_exit_fork_owner &&
      internal::last_thread_exit_fork_owner() == caller->attributes.tid &&
      (last_thread_fork_context(*caller) ||
       last_worker_fork_context(*caller))) {
    continuation = caller->last_worker_cleanup_finished()
                       ? ForkContinuation::LastWorkerAfter
                       : ForkContinuation::LastThreadAfter;
    continuation_root = caller->unwind_root;
  } else if (initial_thread_during_fork_owner() == caller->attributes.tid &&
             terminal_thread_fork_context(*caller)) {
    continuation = ForkContinuation::InitialThreadDuring;
    continuation_root = caller->unwind_root;
  } else if (worker_thread_during_fork_owner() == caller->attributes.tid &&
             terminal_worker_fork_context(*caller)) {
    continuation = ForkContinuation::WorkerThreadDuring;
    continuation_root = caller->unwind_root;
  } else if (internal::normal_exit_fork_owner &&
             internal::rebind_normal_exit_fork_owner &&
             internal::normal_exit_fork_owner(&during) ==
                 caller->attributes.tid &&
             ordinary_fork_context(*caller)) {
    continuation = during ? ForkContinuation::NormalDuring
                          : ForkContinuation::NormalAfter;
    continuation_root = caller->unwind_root;
  }
#endif
}

extern "C" int __llvm_libc_mmix_context_fork_admit() __attribute__((weak));
extern "C" int __llvm_libc_mmix_context_fork_prepare() __attribute__((weak));
extern "C" void __llvm_libc_mmix_context_fork_finish() __attribute__((weak));
int ForkOperation::prepare_runtime() {
  // _Fork keeps its exec/_exit fallback when inactive catch owners prevent a
  // recoverable snapshot. Exec-only spawn/system paths do not resume fibers.
  if (minimal && __llvm_libc_mmix_context_fork_admit &&
      __llvm_libc_mmix_context_fork_admit())
    return EAGAIN;
  if (__llvm_libc_mmix_context_fork_prepare) {
    if (int error = __llvm_libc_mmix_context_fork_prepare()) return error;
    context_provider_locked = true;
  }
  select_continuation();
  const bool active = continuation == ForkContinuation::ActiveStackCleanup;
#ifdef LIBC_MMIX_UNWIND_ROOTS
  if (active && !validate_active_fork_cleanup(*caller, this))
    return EAGAIN;
#endif
  const bool cleanup_continuation = continuation != ForkContinuation::Ordinary;
  const bool terminal = active || continuation == ForkContinuation::LastThreadAfter ||
                        continuation == ForkContinuation::LastWorkerAfter ||
                        continuation == ForkContinuation::InitialThreadDuring ||
                        continuation == ForkContinuation::WorkerThreadDuring;
  // Unsupported terminal/DURING/forced contexts must not attempt helper
  // retirement or enter ordinary child restoration as a fallback.
  if (caller->cancellation.terminal() && !terminal)
    return EAGAIN;
  if (cleanup_continuation && !reaper_absent_for_exit_fork(*caller, continuation)) {
    // A cleanup owner may retain peers/helpers only with a restricted child.
    // This independently checks the whole certificate, not just helper count.
    if (active ? !thread_registry.freeze_active_cleanup_for_fork(
                     *caller, ForkSnapshot::TerminalExecOnly)
               : !thread_registry.freeze_for_fork(
            *caller, suppression_baseline + 1, nullptr, false, continuation,
            ForkSnapshot::TerminalExecOnly))
      return EAGAIN;
    thread_registry.release_after_fork();
    snapshot = ForkSnapshot::TerminalExecOnly;
  }
  const bool retire_helpers = snapshot != ForkSnapshot::TerminalExecOnly;
  // Helper TLS retirement can enter the loader and allocator. Complete it
  // before either subsystem is locked for the clone snapshot.
  bool notification_drained = true;
  // vfork already owns a drained notification checkpoint in the shared VM.
  if (!from_vfork && prepare_notification_fork) {
    if (int error = prepare_notification_fork(minimal, &notification_drained,
                                             retire_helpers))
      return error;
    notifications = true;
  }
  bool aio_drained = true;
  if (prepare_aio_fork) {
    if (int error =
            prepare_aio_fork(minimal || from_vfork, &aio_drained, retire_helpers))
      return error;
    aio = true;
  }
  if (!retire_helpers)
    helper_drained = false;
  else if (!minimal && !from_vfork)
    // A terminal continuation may witness absence, never retire a live helper.
    helper_drained = (cleanup_continuation
                          ? reaper_absent_for_exit_fork(*caller, continuation)
                          : retire_reaper_for_fork(*caller)) &&
                     notification_drained && aio_drained;
  else
    // Minimal fork and vfork admission already excluded live helpers.
    // Repeat the census at freeze; old creation history is not a live owner.
    helper_drained = notification_drained && aio_drained;
  if (from_vfork && !helper_drained)
    return EAGAIN;
  if (!prepare_credentials_fork())
    return EAGAIN;
  credentials = true;
#ifdef LIBC_MMIX_SHARED_STARTUP
  if (int error = prepare_loader_fork(&resume_loader))
    return error;
  loader_locked = true;
  if (minimal && !resume_loader)
    return EAGAIN;
#endif
  // A handler interrupting any private lock owner may be waiting for our
  // credential gate. Never wait for that owner while retaining the gate.
  auto &guard = caller->priority_protection.guard;
  if (from_vfork) {
    // The borrowed control belongs to the suspended parent. Its PI guard
    // cannot be acquired as that owner by the vfork child. Sole-thread
    // admission and the blocked signals keep an idle guard quiescent.
    if (guard.get_raw_futex().load() != 0)
      return EAGAIN;
  } else {
    if (guard.try_lock() != MutexError::NONE)
      return EAGAIN;
    priority = true;
  }
  // Generic static atexit can allocate while holding its list lock. Acquire
  // callback locks before the allocator; callback invocation holds neither.
  if (&handler_list_mtx) {
    if (handler_list_mtx.try_lock() != MutexError::NONE)
      return EAGAIN;
    exit_callbacks = true;
  }
  // Quick callbacks are immutable once atomically published and their nodes
  // and image pins survive until process exit; they need no snapshot lock.
  // A caller may already own a stream while another thread holds the list
  // lock waiting for that stream. Never wait in this inverse ownership order.
  if (File::list_lock.try_lock() != MutexError::NONE)
    return EAGAIN;
  streams = true;
  stream_stop = File::get_first_file();
  standard[0] = reinterpret_cast<File *>(LIBC_NAMESPACE::stdin);
  standard[1] = reinterpret_cast<File *>(LIBC_NAMESPACE::stdout);
  standard[2] = reinterpret_cast<File *>(LIBC_NAMESPACE::stderr);
  for (unsigned i = 0; i < 3; ++i) {
    bool duplicate = false;
    for (unsigned j = 0; j < i; ++j)
      duplicate |= standard[j] == standard[i];
    if (standard[i] && !duplicate) {
      if (!standard[i]->try_lock())
        return EAGAIN;
      standard_locked[i] = true;
    }
  }
  for (auto *file = File::get_first_file(); file; file = file->get_next()) {
    stream_stop = file;
    if (file != standard[0] && file != standard[1] && file != standard[2] &&
        !file->try_lock())
      return EAGAIN;
  }
  stream_stop = nullptr;
  // Translation storage can allocate while locked. Freeze it before the
  // allocator, without waiting for a peer or discarding retained strings.
  if (internal::try_lock_domain_bindings_for_fork) {
    if (!internal::try_lock_domain_bindings_for_fork())
      return EAGAIN;
    message_bindings = true;
  }
  if (internal::try_lock_message_results_for_fork) {
    if (!internal::try_lock_message_results_for_fork())
      return EAGAIN;
    message_results = true;
  }
  if (internal::try_lock_random48_for_fork) {
    if (!internal::try_lock_random48_for_fork())
      return EAGAIN;
    random48_locked = true;
  }
  if (internal::try_lock_random_for_fork) {
    if (!internal::try_lock_random_for_fork())
      return EAGAIN;
    random_locked = true;
  }
  if (internal::try_lock_log_for_fork) {
    if (!internal::try_lock_log_for_fork())
      return EAGAIN;
    log_locked = true;
  }
  if (__llvm_libc_mmix_atomic_try_prepare_fork) {
    if (!__llvm_libc_mmix_atomic_try_prepare_fork())
      return EAGAIN;
    atomic_locked = true;
  }
  if (!allocator_fork_try_prepare())
    return EAGAIN;
  allocator = true;
  return 0;
}

int ForkOperation::freeze_registry(bool *retry) {
  if (retry)
    *retry = false;
  bool single_thread = false;
  const bool active = continuation == ForkContinuation::ActiveStackCleanup;
  if (active) {
    registry = thread_registry.freeze_active_cleanup_for_fork(*caller, snapshot);
    single_thread = registry && snapshot == ForkSnapshot::Recoverable;
  } else
    registry = thread_registry.freeze_for_fork(
        *caller, suppression_baseline + 1, &single_thread, helper_drained,
        continuation, snapshot, from_vfork,
        !minimal && !from_vfork && continuation == ForkContinuation::Ordinary
            ? retry
            : nullptr);
  // Recheck the exact owner/root selected before locks. These hooks inspect
  // only owner-local identity and phase, never query locked loader metadata.
#ifdef LIBC_MMIX_UNWIND_ROOTS
  if (registry && active &&
      (!continuation_root.matches(caller->unwind_root) ||
       !validate_active_fork_cleanup(*caller, this))) {
    thread_registry.release_after_fork();
    registry = false;
    return EAGAIN;
  }
  if (registry && continuation == ForkContinuation::QuickCallback &&
      (!internal::quick_exit_fork_owner ||
       internal::quick_exit_fork_owner() != caller->attributes.tid ||
       !continuation_root.matches(caller->unwind_root) ||
       !ordinary_fork_context(*caller))) {
    thread_registry.release_after_fork();
    registry = false;
    return EAGAIN;
  }
  if (registry &&
      (continuation == ForkContinuation::NormalAfter ||
       continuation == ForkContinuation::NormalDuring)) {
    bool during = false;
    if (!internal::normal_exit_fork_owner ||
        internal::normal_exit_fork_owner(&during) != caller->attributes.tid ||
        during != (continuation == ForkContinuation::NormalDuring) ||
        !continuation_root.matches(caller->unwind_root) ||
        !ordinary_fork_context(*caller)) {
      thread_registry.release_after_fork();
      registry = false;
      return EAGAIN;
    }
  }
  if (registry && continuation == ForkContinuation::WorkerThreadDuring &&
      (worker_thread_during_fork_owner() != caller->attributes.tid ||
       !continuation_root.matches(caller->unwind_root))) {
    thread_registry.release_after_fork();
    registry = false;
    return EAGAIN;
  }
  if (registry && continuation == ForkContinuation::InitialThreadDuring &&
      (initial_thread_during_fork_owner() != caller->attributes.tid ||
       !continuation_root.matches(caller->unwind_root))) {
    thread_registry.release_after_fork();
    registry = false;
    return EAGAIN;
  }
#endif
  if (registry &&
      (continuation == ForkContinuation::LastThreadAfter ||
       continuation == ForkContinuation::LastWorkerAfter) &&
      (internal::last_thread_exit_fork_owner() != caller->attributes.tid ||
       !continuation_root.matches(caller->unwind_root))) {
    thread_registry.release_after_fork();
    registry = false;
    return EAGAIN;
  }
#ifdef LIBC_MMIX_SHARED_STARTUP
  resume_loader &= single_thread;
  child_recovery = internal::ForkRecovery::child(single_thread, resume_loader);
#else
  child_recovery = internal::ForkRecovery::child(single_thread, true);
#endif
  const bool require_recoverable =
      (minimal && !active) || from_vfork ||
      (continuation != ForkContinuation::Ordinary &&
       snapshot != ForkSnapshot::TerminalExecOnly);
  if (!registry || (require_recoverable && !child_recovery.allows_fork()))
    return EAGAIN;
  return aio ? freeze_aio_fork() : 0;
}

long ForkOperation::create_child(bool wait_for_exec) {
  if (!registry)
    __builtin_trap();
  ForkResult result = fork_process(wait_for_exec);
  previous_tid = result.previous_tid;
  return result.value;
}

void ForkOperation::restore_runtime(bool child) {
#ifdef LIBC_MMIX_ROBUST_MUTEX
  // Fork does not transfer ownership of application robust mutexes. Reset
  // once before child restoration; later adoption only re-registers this head
  // and must preserve any new child-owned entries and their capacity count.
  if (child && reset_robust_list_after_fork())
    internal::exit(127);
#endif
  const bool active = continuation == ForkContinuation::ActiveStackCleanup;
  const bool exec_only = snapshot == ForkSnapshot::TerminalExecOnly;
  // Release completion/query exclusion before ordinary restoration; admission
  // stays closed until its late finish hook. The child first unpublishes state.
  if (aio)
    thaw_aio_fork(child);
  const bool initial_during =
      continuation == ForkContinuation::InitialThreadDuring;
  const bool worker_during =
      continuation == ForkContinuation::WorkerThreadDuring;
  const bool terminal_during = initial_during || worker_during;
  const bool process_cleanup =
      continuation != ForkContinuation::Ordinary && !terminal_during && !active;
  const bool terminal = active || continuation == ForkContinuation::LastThreadAfter ||
                        continuation == ForkContinuation::LastWorkerAfter ||
                        terminal_during;
  // Capture provenance before child registry restoration promotes the worker.
  const bool worker_cleanup =
      process_cleanup && !caller->retains_resources_until_process_exit();
  if (registry) {
    if (child) {
      if (active)
        thread_registry.restore_active_cleanup_fork_child(*caller, child_recovery,
                                                          snapshot);
      else
        thread_registry.restore_fork_child(*caller, child_recovery,
                                         continuation, snapshot);
    } else
      thread_registry.release_after_fork();
    registry = false;
  }
  if (allocator) {
    allocator_fork_release();
    allocator = false;
  }
  if (atomic_locked) {
    __llvm_libc_mmix_atomic_finish_fork();
    atomic_locked = false;
  }
  if (log_locked) {
    internal::finish_log_fork(child);
    log_locked = false;
  }
  if (random_locked) {
    internal::unlock_random_after_fork();
    random_locked = false;
  }
  if (random48_locked) {
    internal::unlock_random48_after_fork();
    random48_locked = false;
  }
  if (message_results) {
    internal::unlock_message_results_after_fork();
    message_results = false;
  }
  if (message_bindings) {
    internal::unlock_domain_bindings_after_fork();
    message_bindings = false;
  }
  if (child) {
    pid_t tid = caller->attributes.tid;
    for (unsigned i = 0; i < 3; ++i)
      if (standard_locked[i] &&
          !standard[i]->rebind_owner_after_fork(previous_tid, tid))
        internal::exit(127);
    for (auto *file = File::get_first_file(); file; file = file->get_next())
      if (file != standard[0] && file != standard[1] && file != standard[2] &&
          !file->rebind_owner_after_fork(previous_tid, tid))
        internal::exit(127);
    restore_credentials_after_fork(*caller);
  }
  if (streams) {
    // Drop only our snapshot acquisition, retaining application recursion.
    for (auto *file = File::get_first_file(); file && file != stream_stop;
         file = file->get_next())
      if (file != standard[0] && file != standard[1] && file != standard[2])
        file->unlock();
    for (unsigned i = 3; i; --i)
      if (standard_locked[i - 1]) {
        standard[i - 1]->unlock();
        standard_locked[i - 1] = false;
      }
    File::unlock_list();
    streams = false;
  }
  if (exit_callbacks) {
    handler_list_mtx.unlock();
    exit_callbacks = false;
  }
  if (child && (priority || from_vfork)) {
    // Application mutex ownership is not transferred. Preserve the kernel's
    // inherited policy/priority, but discard the copied lock ledger and debt.
    new (&caller->priority_protection) PriorityProtectionState{};
  } else if (priority &&
             caller->priority_protection.guard.unlock() != MutexError::NONE) {
    __builtin_trap();
  }
  priority = false;
  if (child) {
    if (!active && !child_recovery.allows_loader())
      caller->unwind_root.active = false;
    if (!terminal) {
      caller->cancellation.restore_after_fork();
      caller->cancellation_identity = caller->cancellation_generation = 0;
      caller->cancellation_point.store(nullptr);
      caller->cancellation_transfer.store(0);
    }
    restore_reaper_after_fork();
    if (!exec_only)
      once_after_fork(child_recovery.allows_fork());
    // Worker adopters establish phase, so select from the pre-clone certificate
    // rather than trying AFTER first and falling back to DURING.
    bool adopted = false;
    if (exec_only)
      adopted = active ? internal::adopt_active_cleanup_exec_only_survivor()
                       : internal::adopt_terminal_exec_only_survivor();
    else switch (continuation) {
    case ForkContinuation::ActiveStackCleanup:
      adopted = internal::adopt_active_cleanup_fork_survivor();
      break;
    case ForkContinuation::Ordinary:
      adopted = internal::adopt_fork_survivor();
      break;
    case ForkContinuation::QuickCallback:
      adopted = internal::adopt_quick_exit_fork_survivor() &&
                internal::rebind_quick_exit_fork_owner(previous_tid);
      break;
    case ForkContinuation::NormalDuring:
      adopted = internal::adopt_fork_survivor_during_cleanup(worker_cleanup);
      break;
    case ForkContinuation::NormalAfter:
      adopted = internal::adopt_fork_survivor_after_cleanup(worker_cleanup);
      break;
    case ForkContinuation::LastThreadAfter:
      adopted = internal::adopt_fork_survivor_after_thread_exit();
      break;
    case ForkContinuation::LastWorkerAfter:
      adopted = internal::adopt_fork_survivor_after_worker_exit();
      break;
    case ForkContinuation::InitialThreadDuring:
#ifdef LIBC_MMIX_UNWIND_ROOTS
      adopted = internal::adopt_fork_survivor_during_thread_exit() &&
                rebind_initial_thread_during_fork_owner(previous_tid);
#endif
      break;
    case ForkContinuation::WorkerThreadDuring:
#ifdef LIBC_MMIX_UNWIND_ROOTS
      adopted = internal::adopt_fork_survivor_during_worker_exit() &&
                rebind_worker_thread_during_fork_owner(previous_tid);
#endif
      break;
    }
    if (!adopted ||
        (!exec_only && (continuation == ForkContinuation::LastThreadAfter ||
          continuation == ForkContinuation::LastWorkerAfter) &&
         (!internal::rebind_last_thread_exit_fork_owner ||
          !internal::rebind_last_thread_exit_fork_owner(previous_tid))) ||
        (!exec_only && process_cleanup && !terminal &&
         continuation != ForkContinuation::QuickCallback &&
         (!internal::rebind_normal_exit_fork_owner ||
          !internal::rebind_normal_exit_fork_owner(previous_tid))))
      internal::exit(127);
  }
#ifdef LIBC_MMIX_SHARED_STARTUP
  if (loader_locked) {
    finish_loader_fork(child, child_recovery.allows_loader());
    loader_locked = false;
  }
#endif
  if (child && child_recovery.allows_loader() &&
      __llvm_libc_mmix_context_fork_child)
    __llvm_libc_mmix_context_fork_child();
#ifdef LIBC_MMIX_UNWIND_ROOTS
  if (child && active && exec_only &&
      !quarantine_active_fork_cleanup(*caller, this))
    internal::exit(127);
  // Metadata queries are safe only after the quiescent loader has resumed.
  bool terminal_context = true;
  if (child && terminal && !active && child_recovery.allows_loader()) {
    if (initial_during)
      terminal_context =
          initial_thread_during_fork_owner() == caller->attributes.tid &&
          terminal_thread_fork_context(*caller);
    else if (worker_during)
      terminal_context =
          worker_thread_during_fork_owner() == caller->attributes.tid &&
          terminal_worker_fork_context(*caller);
    else if (continuation == ForkContinuation::LastWorkerAfter)
      terminal_context = last_worker_fork_context(*caller);
    else
      terminal_context = last_thread_fork_context(*caller);
  }
  if (child && child_recovery.allows_loader() &&
      (active ? !validate_active_fork_cleanup(*caller, this) :
      (!restore_fork_unwind(*caller) ||
       (terminal && (!continuation_root.matches(caller->unwind_root) ||
                     !terminal_context)))))
    internal::exit(127);
#endif
#ifdef LIBC_MMIX_CANCELLATION_WINDOWS
  if (child && !terminal && child_recovery.allows_loader() &&
      !restore_fork_cancellation(*caller, suppression_baseline + 1))
    internal::exit(127);
#endif
  if (child && from_vfork) {
    const VforkState &borrowed = *caller->vfork_state;
    saved_mask = (saved_mask & ~borrowed.private_mask) |
                 (borrowed.parent_mask & borrowed.private_mask);
    notifications = borrowed.notification_prepared;
    caller->vfork_state = nullptr;
    // Drop the copied vfork level. The fork level remains until destruction.
    if (caller->cancellation_suppression.fetch_sub(1) != 2)
      __builtin_trap();
    suppression_baseline = 0;
  }
  if (credentials) {
    finish_credentials_fork();
    credentials = false;
  }
  if (aio) {
    finish_aio_fork(child);
    if (child && process_cleanup && close_aio_admission)
      close_aio_admission();
    aio = false;
  }
  if (notifications) {
    finish_notification_fork(child);
    if (child && process_cleanup && close_notification_admission)
      close_notification_admission();
    notifications = false;
  }
  if (context_provider_locked) {
    __llvm_libc_mmix_context_fork_finish();
    context_provider_locked = false;
  }
}

ForkOperation::~ForkOperation() {
  restore_runtime(false);
#ifdef LIBC_MMIX_UNWIND_ROOTS
  if (serial)
    end_active_fork_cleanup(this);
#endif
  if (suppressed && caller->cancellation_suppression.fetch_sub(1) !=
                        suppression_baseline + 1)
    __builtin_trap();
  if (serial) {
    active_fork = false;
    serializer.mutex.unlock();
  }
  if (masked && syscall_impl<long>(SYS_rt_sigprocmask, SIG_SETMASK, &saved_mask,
                                   0, sizeof(saved_mask)))
    __builtin_trap();
}
} // namespace mmix
} // namespace LIBC_NAMESPACE_DECL
