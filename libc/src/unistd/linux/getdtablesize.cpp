// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/unistd/getdtablesize.h"
#include "hdr/errno_macros.h"
#include "hdr/sys_resource_macros.h"
#include "hdr/types/struct_rlimit.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/sys/resource/getrlimit.h"
#include <limits.h>
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, getdtablesize, ()) {
  struct rlimit limit;
  if (LIBC_NAMESPACE::getrlimit(RLIMIT_NOFILE, &limit))
    return -1;
  if (limit.rlim_cur > INT_MAX) {
    libc_errno = EOVERFLOW;
    return -1;
  }
  return static_cast<int>(limit.rlim_cur);
}
} // namespace LIBC_NAMESPACE_DECL
