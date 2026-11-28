// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/unistd/closefrom.h"
#include "src/__support/common.h"
#include "hdr/func/abort.h"
#include "src/unistd/close_range.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(void, closefrom, (int lowfd)) {
  // No error result exists. Never return while descriptors may remain open.
  // A scalar close loop cannot preserve the kernel's shared-table semantics.
  if (LIBC_NAMESPACE::close_range(lowfd < 0 ? 0U : static_cast<unsigned>(lowfd),
                                  ~0U, 0))
    LIBC_NAMESPACE::abort();
}
} // namespace LIBC_NAMESPACE_DECL
