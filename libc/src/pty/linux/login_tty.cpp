// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/pty/login_tty.h"
#include "hdr/errno_macros.h"
#include "hdr/fcntl_macros.h"
#include "owned_fd.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include <asm/ioctls.h>
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, login_tty, (int fd)) {
  long result = syscall_impl<long>(SYS_setsid);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  result = syscall_impl<long>(SYS_ioctl, fd, TIOCSCTTY, 0);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  for (int target = 0; target < 3; ++target) {
    if (fd == target)
      continue;
    do {
      result = syscall_impl<long>(SYS_dup3, fd, target, 0);
    } while (result == -EBUSY);
    if (result < 0) {
      libc_errno = static_cast<int>(-result);
      return -1;
    }
  }
  if (fd > 2)
    syscall_impl<long>(SYS_close, fd);
  return 0;
}
} // namespace LIBC_NAMESPACE_DECL
