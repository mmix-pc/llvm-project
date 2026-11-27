//===-- MMIX user context entrypoint -------------------------------------===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_UCONTEXT_MAKECONTEXT_H
#define LLVM_LIBC_SRC_UCONTEXT_MAKECONTEXT_H
#include "include/llvm-libc-types/ucontext_t.h"
#include "src/__support/macros/config.h"
namespace LIBC_NAMESPACE_DECL {
void makecontext(ucontext_t *ucp, void (*func)(), int argc, ...);
}
#endif
