//===-- Native loader test syscalls ----------------------------------------===//
//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "loader/linux/syscall.h"
#include <errno.h>
#include <unistd.h>

namespace LIBC_NAMESPACE_DECL {
namespace loader {
// Tests with syscall injection supply their own strong definition.
__attribute__((weak)) long raw_syscall(long number, long a1, long a2, long a3,
                                       long a4, long a5, long a6) {
  long result = ::syscall(number, a1, a2, a3, a4, a5, a6);
  return result == -1 ? -errno : result;
}
} // namespace loader
} // namespace LIBC_NAMESPACE_DECL
