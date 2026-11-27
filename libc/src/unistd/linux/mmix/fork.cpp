//===-- MMIX Linux same-stack fork ----------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/unistd/fork.h"
#include "hdr/errno_macros.h"
#include "hdr/signal_macros.h"
#include "src/__support/OSUtil/exit.h"
#include "src/__support/OSUtil/linux/syscall_wrappers/rt_sigprocmask.h"
#include "src/__support/libc_errno.h"
#include "src/__support/threads/fork_callbacks.h"
#include "src/__support/threads/identifier.h"
#include "src/__support/threads/linux/mmix/fork_transport.h"
#include "src/__support/threads/linux/mmix/process_operation.h"
#ifdef LIBC_MMIX_SHARED_STARTUP
#include "src/dlfcn/linux/mmix/loading.h"
#endif
#if LIBC_THREAD_MODE == LIBC_THREAD_MODE_PLATFORM
#include "src/__support/threads/linux/mmix/main_thread.h"
#endif

#if LIBC_THREAD_MODE != LIBC_THREAD_MODE_SINGLE &&                             \
    LIBC_THREAD_MODE != LIBC_THREAD_MODE_PLATFORM
#error "MMIX Linux fork requires single-thread or platform mode"
#endif

namespace LIBC_NAMESPACE_DECL {

// FIXME: Rejoin shared fork policy when pthread/TLS and coordinated
// sigaction/abort/fork/spawn synchronization are supported on MMIX Linux.
extern "C" int __llvm_libc_mmix_context_fork_admit() __attribute__((weak));
extern "C" int __llvm_libc_mmix_context_fork_prepare() __attribute__((weak));
extern "C" void __llvm_libc_mmix_context_fork_finish() __attribute__((weak));
LLVM_LIBC_FUNCTION(pid_t, fork, (void)) {
  if (__llvm_libc_mmix_context_fork_admit) {
    if (int error = __llvm_libc_mmix_context_fork_admit()) {
      libc_errno = error;
      return -1;
    }
  }
  mmix::ProcessOperation operation;
  if (operation.error()) {
    libc_errno = operation.error();
    return -1;
  }
  auto *attributes = current_thread().attrib;
  if (!attributes) {
    libc_errno = EINVAL;
    return -1;
  }

  size_t callback_count = invoke_prepare_callbacks();
  sigset_t full{{-1UL}}, saved{};
  auto blocked = linux_syscalls::rt_sigprocmask(SIG_BLOCK, &full, &saved);
  if (!blocked) {
    invoke_parent_callbacks(callback_count);
    libc_errno = blocked.error();
    return -1;
  }

#ifdef LIBC_MMIX_SHARED_STARTUP
  bool resume_loader = false;
  if (int error = mmix::prepare_loader_fork(&resume_loader)) {
    if (!linux_syscalls::rt_sigprocmask(SIG_SETMASK, &saved, nullptr))
      internal::exit(127);
    invoke_parent_callbacks(callback_count);
    libc_errno = error;
    return -1;
  }
#endif
  int admission = __llvm_libc_mmix_context_fork_admit
                      ? __llvm_libc_mmix_context_fork_admit() : 0;
  bool provider_locked = false;
  if (!admission && __llvm_libc_mmix_context_fork_prepare) {
    admission = __llvm_libc_mmix_context_fork_prepare();
    provider_locked = !admission;
  }
  long result = admission ? -admission : mmix::fork_process().value;
#if LIBC_THREAD_MODE == LIBC_THREAD_MODE_PLATFORM
  if (result == 0 && !internal::restore_main_thread_after_fork())
    internal::exit(127);
#endif

  // Publish valid identity before handlers or callbacks can observe the child.
#ifdef LIBC_MMIX_SHARED_STARTUP
  // ProcessOperation excludes peers and all previous thread creation.
  mmix::finish_loader_fork(result == 0, resume_loader);
#endif
  if (provider_locked) __llvm_libc_mmix_context_fork_finish();
  // A created child must never be disguised as a failed fork in the parent.
  if (!linux_syscalls::rt_sigprocmask(SIG_SETMASK, &saved, nullptr))
    internal::exit(127);
  if (result == 0) {
    invoke_child_callbacks(callback_count);
  } else {
    invoke_parent_callbacks(callback_count);
  }
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  return static_cast<pid_t>(result);
}

} // namespace LIBC_NAMESPACE_DECL
