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
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(pid_t, fork, (void)) {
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
  int error = operation.prepare_runtime();
  bool callbacks_locked = false;
  if (!error) {
    error = borrowed ? mmix::lock_empty_fork_callbacks()
                     : mmix::try_lock_fork_callbacks() ? 0 : EAGAIN;
    callbacks_locked = !error;
  }
  if (!error)
    error = operation.freeze_registry();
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
