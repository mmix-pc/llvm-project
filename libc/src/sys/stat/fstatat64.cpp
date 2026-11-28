// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/sys/stat/fstatat64.h"
#include "src/__support/File/large_file.h"
#include "src/__support/common.h"
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(void *) == 8,
              "compatibility wrappers require native LP64");
LLVM_LIBC_FUNCTION(int, fstatat64,
                   (int dirfd, const char *__restrict path,
                    struct stat64 *__restrict status, int flags)) {
  struct stat native{};
  int result =
      LIBC_NAMESPACE::fstatat(dirfd, path, status ? &native : nullptr, flags);
  if (result == 0 && status)
    internal::copy_stat(*status, native);
  return result;
}
} // namespace LIBC_NAMESPACE_DECL
