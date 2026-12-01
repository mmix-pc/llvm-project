// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/sys/uio/process_vm_writev.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/__support/macros/sanitizer.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(ssize_t, process_vm_writev,
                   (pid_t pid, const struct iovec *local,
                    unsigned long local_count, const struct iovec *remote,
                    unsigned long remote_count, unsigned long flags)) {
  long result = syscall_impl<long>(SYS_process_vm_writev, pid, local,
                                   local_count, remote, remote_count, flags);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  return static_cast<ssize_t>(result);
}
} // namespace LIBC_NAMESPACE_DECL
