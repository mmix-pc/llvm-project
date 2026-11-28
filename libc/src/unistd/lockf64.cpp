// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/unistd/lockf64.h"
#include "src/__support/common.h"
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(void *) == 8,
              "compatibility wrappers require native LP64");
static_assert(sizeof(off_t) == 8, "native offsets must be 64 bits");
LLVM_LIBC_FUNCTION(int, lockf64, (int fd, int command, off64_t length)) {
  return LIBC_NAMESPACE::lockf(fd, command, length);
}
} // namespace LIBC_NAMESPACE_DECL
