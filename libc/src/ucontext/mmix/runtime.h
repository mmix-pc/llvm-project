//===-- MMIX Linux user contexts -----------------------------------------===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_UCONTEXT_MMIX_RUNTIME_H
#define LLVM_LIBC_SRC_UCONTEXT_MMIX_RUNTIME_H
#include "include/llvm-libc-types/ucontext_t.h"
#include "src/__support/macros/config.h"
#include <stdarg.h>
namespace LIBC_NAMESPACE_DECL {
namespace mmix_context {
int activate(const ucontext_t *);
void prepare(ucontext_t *, void (*)(), int, va_list);
} // namespace mmix_context
} // namespace LIBC_NAMESPACE_DECL
#endif
