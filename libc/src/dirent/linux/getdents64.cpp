// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/dirent/getdents64.h"
#include "hdr/types/struct_dirent64.h"
#include "src/__support/CPP/limits.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include <stddef.h>
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
static_assert(offsetof(struct dirent64, d_reclen) == 16 &&
                  offsetof(struct dirent64, d_type) == 18 &&
                  offsetof(struct dirent64, d_name) == 19,
              "getdents64 requires the Linux wire layout");
LLVM_LIBC_FUNCTION(ssize_t, getdents64, (int fd, void *buffer, size_t size)) {
  if (size > size_t(cpp::numeric_limits<int>::max()))
    size = cpp::numeric_limits<int>::max();
  // This GNU transport is not the cancelable POSIX directory operation.
  long result = syscall_impl<long>(SYS_getdents64, fd, buffer, size);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  return result;
}
} // namespace LIBC_NAMESPACE_DECL
