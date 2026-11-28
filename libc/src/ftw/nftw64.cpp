// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/ftw/nftw64.h"
#include "src/__support/common.h"
#include "src/ftw/walk.h"
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(void *) == 8,
              "compatibility wrappers require native LP64");
LLVM_LIBC_FUNCTION(int, nftw64,
                   (const char *path,
                    int (*callback)(const char *, const struct stat64 *, int,
                                    struct FTW *),
                    int fd_limit, int flags)) {
  return ftw_internal::walk(path, {nullptr, nullptr, callback, nullptr},
                            fd_limit, flags);
}
} // namespace LIBC_NAMESPACE_DECL
