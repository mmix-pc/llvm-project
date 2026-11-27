//===-- MMIX setcontext --------------------------------------------------===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "../setcontext.h"
#include "runtime.h"
#include "src/__support/common.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, setcontext, (const ucontext_t *u)) noexcept {
  return mmix_context::activate(u);
}
} // namespace LIBC_NAMESPACE_DECL
