//===-- MMIX Linux malloc_usable_size -------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/stdlib/malloc_usable_size.h"
#include "allocator.h"
#include "src/__support/common.h"

namespace LIBC_NAMESPACE_DECL {

LLVM_LIBC_FUNCTION(size_t, malloc_usable_size, (void *ptr)) {
  return mmix::usable_size(ptr);
}

} // namespace LIBC_NAMESPACE_DECL
