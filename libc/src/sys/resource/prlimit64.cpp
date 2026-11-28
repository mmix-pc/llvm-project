// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/sys/resource/prlimit64.h"
#include "src/__support/File/large_file.h"
#include "src/__support/common.h"
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(void *) == 8,
              "compatibility wrappers require native LP64");
LLVM_LIBC_FUNCTION(int, prlimit64,
                   (pid_t pid, int resource, const struct rlimit64 *new_limit,
                    struct rlimit64 *old_limit)) {
  struct rlimit native2{};
  if (new_limit)
    internal::copy_rlimit(native2, *new_limit);
  struct rlimit native3{};
  int result =
      LIBC_NAMESPACE::prlimit(pid, resource, new_limit ? &native2 : nullptr,
                              old_limit ? &native3 : nullptr);
  if (result == 0 && old_limit)
    internal::copy_rlimit(*old_limit, native3);
  return result;
}
} // namespace LIBC_NAMESPACE_DECL
