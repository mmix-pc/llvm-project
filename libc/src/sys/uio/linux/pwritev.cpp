// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/sys/uio/pwritev.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/__support/macros/sanitizer.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(long) == 8 && sizeof(off_t) == 8,
              "requires native LP64 Linux syscall packing");
LLVM_LIBC_FUNCTION(ssize_t, pwritev,
                   (int fd, const struct iovec *iov, int count, off_t offset)) {
  long result = syscall_impl<long>(SYS_pwritev, fd, iov, count, offset, 0);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  return static_cast<ssize_t>(result);
}
} // namespace LIBC_NAMESPACE_DECL
