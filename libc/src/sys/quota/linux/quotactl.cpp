// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/sys/quota/quotactl.h"
#include "src/__support/OSUtil/linux/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include <sys/syscall.h>

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, quotactl,
                   (int cmd, const char *special, int id, char *addr)) {
  int result =
      LIBC_NAMESPACE::syscall_impl<int>(SYS_quotactl, cmd, special, id, addr);
  if (result < 0) {
    libc_errno = -result;
    return -1;
  }
  return result;
}
} // namespace LIBC_NAMESPACE_DECL
