// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/sys/statfs/statfs64.h"
#include "src/__support/File/large_file.h"
#include "src/__support/common.h"
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(void *) == 8,
              "compatibility wrappers require native LP64");
LLVM_LIBC_FUNCTION(int, statfs64, (const char *path, struct statfs64 *status)) {
  struct statfs native{};
  int result = LIBC_NAMESPACE::statfs(path, status ? &native : nullptr);
  if (result == 0 && status)
    internal::copy_statfs(*status, native);
  return result;
}
} // namespace LIBC_NAMESPACE_DECL
