//===-- MMIX context entrypoints -----------------------------------------===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_UCONTEXT_MMIX_ENTRYPOINTS_H
#define LLVM_LIBC_SRC_UCONTEXT_MMIX_ENTRYPOINTS_H
#include "include/llvm-libc-types/ucontext_t.h"
#include "src/__support/macros/config.h"
namespace LIBC_NAMESPACE_DECL {
// Terminal cleanup can unwind through a suspended context call. The save
// entries bypass public wrappers to capture the application's register window.
int getcontext(ucontext_t *) __asm__("__llvm_libc_mmix_getcontext");
int swapcontext(ucontext_t *, const ucontext_t *)
    __asm__("__llvm_libc_mmix_swapcontext");
int setcontext(const ucontext_t *);
} // namespace LIBC_NAMESPACE_DECL
#endif
