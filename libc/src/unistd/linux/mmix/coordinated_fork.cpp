//===-- MMIX Linux coordinated same-stack fork ----------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#include "src/__support/common.h"
#include "hdr/errno_macros.h"
#include "src/__support/libc_errno.h"
#include "src/__support/threads/linux/mmix/atfork_callbacks.h"
#include "src/__support/threads/linux/mmix/fork_runtime.h"
#include "src/unistd/fork.h"
#include "src/__support/OSUtil/syscall.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
extern "C" int __llvm_libc_mmix_context_fork_admit() __attribute__((weak));
LLVM_LIBC_FUNCTION(pid_t, fork, (void)) {
  if (__llvm_libc_mmix_context_fork_admit) {
    if (int error = __llvm_libc_mmix_context_fork_admit()) {
      libc_errno = error;
      return -1;
    }
  }
  int saved_errno = libc_errno;
  mmix::ForkOperation operation(/*minimal=*/false, /*allow_vfork=*/true);
  if (operation.error()) {
    libc_errno = operation.error();
    return -1;
  }
  // User callbacks may modify the suspended parent's shared runtime. The
  // borrowed path requires an empty callback registry throughout the snapshot.
  const bool borrowed = operation.borrowed_vfork_state();
  size_t count = borrowed ? 0 : mmix::prepare_fork_callbacks();
  // Only retry a busy registry before clone. Keep the original callback
  // prefix, signal mask and cancellation suppression across all attempts.
  constexpr unsigned max_retries = 3;
  int error;
  bool callbacks_locked = false;
  for (unsigned attempt = 0;; ++attempt) {
    error = operation.prepare_runtime();
    if (error)
      break;
    error = borrowed ? mmix::lock_empty_fork_callbacks()
                     : mmix::try_lock_fork_callbacks() ? 0 : EAGAIN;
    if (error)
      break;
    callbacks_locked = true;
    bool retry;
    error = operation.freeze_registry(&retry);
    if (!retry || attempt == max_retries)
      break;
    // An interrupted registry owner may need the credential gate. Drop
    // every snapshot lock before yielding, without running parent hooks.
    mmix::unlock_fork_callbacks();
    callbacks_locked = false;
    operation.restore_runtime(false);
    syscall_impl<long>(SYS_sched_yield);
  }
  if (!error && __llvm_libc_mmix_context_fork_admit)
    error = __llvm_libc_mmix_context_fork_admit();
  long result = error ? -error : operation.create_child();
  operation.restore_runtime(result == 0);
  mmix::finish_fork_callbacks(count, result == 0, callbacks_locked);
  if (result < 0) {
    libc_errno = int(-result);
    return -1;
  }
  libc_errno = saved_errno;
  return pid_t(result);
}
} // namespace LIBC_NAMESPACE_DECL
