// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/sys/resource/setrlimit64.h"
#include "src/__support/File/large_file.h"
#include "src/__support/common.h"
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(void *) == 8,
              "compatibility wrappers require native LP64");
LLVM_LIBC_FUNCTION(int, setrlimit64,
                   (int resource, const struct rlimit64 *limit)) {
  struct rlimit native1{};
  if (limit)
    internal::copy_rlimit(native1, *limit);
  int result = LIBC_NAMESPACE::setrlimit(resource, limit ? &native1 : nullptr);
  return result;
}
} // namespace LIBC_NAMESPACE_DECL
