// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/dirent/readdir64_r.h"
#include "src/__support/common.h"
#include "src/dirent/readdir_r.h"
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(ino_t) == 8 && sizeof(off_t) == 8,
              "native directory aliases require 64-bit fields");
LLVM_LIBC_FUNCTION(int, readdir64_r,
                   (DIR * directory, struct dirent64 *entry,
                    struct dirent64 **result)) {
  return LIBC_NAMESPACE::readdir_r(directory, entry, result);
}
} // namespace LIBC_NAMESPACE_DECL
