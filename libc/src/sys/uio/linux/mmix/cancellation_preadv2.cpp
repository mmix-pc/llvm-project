// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/__support/macros/sanitizer.h"
#include "src/__support/threads/linux/mmix/cancellation_point.h"
#include "src/sys/uio/preadv2.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(long) == 8 && sizeof(off_t) == 8,
              "requires native LP64 Linux syscall packing");
LLVM_LIBC_FUNCTION(ssize_t, preadv2,
                   (int fd, const struct iovec *iov, int count, off_t offset,
                    int flags)) {
  long result = mmix::cancellation_syscall(
      SYS_preadv2, fd, reinterpret_cast<long>(iov), count, offset, 0, flags);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  size_t remaining = static_cast<size_t>(result);
  for (int i = 0; i < count && remaining; ++i) {
    size_t size = iov[i].iov_len < remaining ? iov[i].iov_len : remaining;
    LIBC_MSAN_UNPOISON(iov[i].iov_base, size);
    remaining -= size;
  }
  return static_cast<ssize_t>(result);
}
} // namespace LIBC_NAMESPACE_DECL
