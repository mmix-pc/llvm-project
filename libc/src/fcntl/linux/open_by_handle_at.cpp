// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/fcntl/open_by_handle_at.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include <sys/syscall.h>

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, open_by_handle_at,
                   (int mount_fd, struct file_handle *handle, int flags)) {
  int result = LIBC_NAMESPACE::syscall_impl<int>(SYS_open_by_handle_at,
                                                 mount_fd, handle, flags);
  if (result < 0) {
    libc_errno = -result;
    return -1;
  }
  return result;
}
} // namespace LIBC_NAMESPACE_DECL
