// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/dirent/versionsort64.h"
#include "src/__support/common.h"
#include "src/dirent/versionsort.h"
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(ino_t) == 8 && sizeof(off_t) == 8,
              "native directory aliases require 64-bit fields");
LLVM_LIBC_FUNCTION(int, versionsort64,
                   (const struct dirent64 **left,
                    const struct dirent64 **right)) {
  return LIBC_NAMESPACE::versionsort(left, right);
}
} // namespace LIBC_NAMESPACE_DECL
