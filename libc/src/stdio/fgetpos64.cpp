// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/stdio/fgetpos64.h"
#include "src/__support/common.h"
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(void *) == 8,
              "compatibility wrappers require native LP64");
LLVM_LIBC_FUNCTION(int, fgetpos64,
                   (::FILE *__restrict stream, fpos64_t *__restrict position)) {
  return LIBC_NAMESPACE::fgetpos(stream, position);
}
} // namespace LIBC_NAMESPACE_DECL
