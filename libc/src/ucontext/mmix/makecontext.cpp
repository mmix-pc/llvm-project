//===-- MMIX makecontext -------------------------------------------------===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "../makecontext.h"
#include "runtime.h"
#include "src/__support/common.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(void, makecontext,
                   (ucontext_t * u, void (*function)(), int count, ...)) {
  va_list ap;
  va_start(ap, count);
  mmix_context::prepare(u, function, count, ap);
  va_end(ap);
}
} // namespace LIBC_NAMESPACE_DECL
