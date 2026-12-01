// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/sys/uio/process_vm_readv.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/__support/macros/sanitizer.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(ssize_t, process_vm_readv,
                   (pid_t pid, const struct iovec *local,
                    unsigned long local_count, const struct iovec *remote,
                    unsigned long remote_count, unsigned long flags)) {
  long result = syscall_impl<long>(SYS_process_vm_readv, pid, local,
                                   local_count, remote, remote_count, flags);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  size_t remaining = static_cast<size_t>(result);
  for (unsigned long i = 0; i < local_count && remaining; ++i) {
    size_t size = local[i].iov_len < remaining ? local[i].iov_len : remaining;
    LIBC_MSAN_UNPOISON(local[i].iov_base, size);
    remaining -= size;
  }

  return static_cast<ssize_t>(result);
}
} // namespace LIBC_NAMESPACE_DECL
