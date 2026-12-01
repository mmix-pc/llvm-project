// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/sys/fanotify/fanotify_mark.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(long) == 8, "requires native LP64 syscall packing");
LLVM_LIBC_FUNCTION(int, fanotify_mark,
                   (int fd, unsigned int flags, uint64_t mask, int dirfd,
                    const char *path)) {
  long result =
      syscall_impl<long>(SYS_fanotify_mark, fd, flags, mask, dirfd, path);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  return static_cast<int>(result);
}
} // namespace LIBC_NAMESPACE_DECL
