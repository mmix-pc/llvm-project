// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/stdio/renameat2.h"
#include "hdr/errno_macros.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, renameat2,
                   (int oldfd, const char *oldpath, int newfd,
                    const char *newpath, unsigned flags)) {
#ifdef SYS_renameat2
  long result =
      syscall_impl<long>(SYS_renameat2, oldfd, oldpath, newfd, newpath, flags);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  return 0;
#else
  libc_errno = ENOSYS;
  return -1;
#endif
}
} // namespace LIBC_NAMESPACE_DECL
