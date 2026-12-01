// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/utime/utime.h"

#include "hdr/fcntl_macros.h"
#include "hdr/types/struct_timespec.h"
#include "src/__support/OSUtil/linux/syscall_wrappers/utimensat.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"

namespace LIBC_NAMESPACE_DECL {

LLVM_LIBC_FUNCTION(int, utime, (const char *path, const struct utimbuf *times)) {
  timespec timestamps[2];
  if (times) {
    timestamps[0] = {times->actime, 0};
    timestamps[1] = {times->modtime, 0};
  }
  auto result = linux_syscalls::utimensat(AT_FDCWD, path,
                                        times ? timestamps : nullptr, 0);
  if (!result.has_value()) {
    libc_errno = result.error();
    return -1;
  }
  return result.value();
}

} // namespace LIBC_NAMESPACE_DECL
