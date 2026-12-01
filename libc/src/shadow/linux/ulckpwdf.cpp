// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/shadow/ulckpwdf.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/shadow/password_lock.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, ulckpwdf, ()) {
  int error = internal::unlock_password_file();
  if (error) {
    libc_errno = error;
    return -1;
  }
  return 0;
}
} // namespace LIBC_NAMESPACE_DECL
