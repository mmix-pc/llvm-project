// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/fcntl/name_to_handle_at.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include <sys/syscall.h>

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, name_to_handle_at,
                   (int dirfd, const char *path, struct file_handle *handle,
                    int *mount_id, int flags)) {
  int result = LIBC_NAMESPACE::syscall_impl<int>(SYS_name_to_handle_at, dirfd,
                                                 path, handle, mount_id, flags);
  if (result < 0) {
    libc_errno = -result;
    return -1;
  }
  return result;
}
} // namespace LIBC_NAMESPACE_DECL
