//===-- MMIX user context entrypoint -------------------------------------===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_UCONTEXT_SWAPCONTEXT_H
#define LLVM_LIBC_SRC_UCONTEXT_SWAPCONTEXT_H
#include "include/llvm-libc-types/ucontext_t.h"
#include "src/__support/macros/config.h"
#if defined(__mmix__) && defined(__linux__)
#include "src/ucontext/mmix/entrypoints.h"
#else
namespace LIBC_NAMESPACE_DECL {
int swapcontext(ucontext_t *out, const ucontext_t *in);
} // namespace LIBC_NAMESPACE_DECL
#endif
#endif
