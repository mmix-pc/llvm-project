// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/__support/macros/sanitizer.h"
#include "src/__support/threads/linux/mmix/cancellation_point.h"
#include "src/fcntl/fallocate.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(long) == 8 && sizeof(off_t) == 8,
              "requires native LP64 Linux syscall packing");
LLVM_LIBC_FUNCTION(int, fallocate,
                   (int fd, int mode, off_t offset, off_t length)) {
  long result =
      mmix::cancellation_syscall(SYS_fallocate, fd, mode, offset, length);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  return static_cast<int>(result);
}
} // namespace LIBC_NAMESPACE_DECL
