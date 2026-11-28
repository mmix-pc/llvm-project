// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/dirent/scandirat64.h"
#include "src/__support/common.h"
#include "src/dirent/scandirat.h"
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(ino_t) == 8 && sizeof(off_t) == 8,
              "native directory aliases require 64-bit fields");
LLVM_LIBC_FUNCTION(int, scandirat64,
                   (int fd, const char *path, struct dirent64 ***list,
                    int (*filter)(const struct dirent64 *),
                    int (*compare)(const struct dirent64 **,
                                   const struct dirent64 **))) {
  return LIBC_NAMESPACE::scandirat(fd, path, list, filter, compare);
}
} // namespace LIBC_NAMESPACE_DECL
