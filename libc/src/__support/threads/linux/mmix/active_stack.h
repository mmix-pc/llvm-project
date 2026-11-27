//===-- MMIX current ordinary stack bounds -----------------------*- C++
//-*-===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC___SUPPORT_THREADS_LINUX_MMIX_ACTIVE_STACK_H
#define LLVM_LIBC_SRC___SUPPORT_THREADS_LINUX_MMIX_ACTIVE_STACK_H
#include "lifecycle.h"
namespace LIBC_NAMESPACE_DECL {
namespace mmix {
// A context provider supplies bounds only for the calling thread's active
// ordinary stack. Resource ownership remains with the original ThreadControl.
extern "C" bool __llvm_libc_mmix_context_bounds(uintptr_t *, uintptr_t *)
    __attribute__((weak));
inline bool active_stack_contains(const ThreadControl &control, uintptr_t sp,
                                  uintptr_t limit) {
  uintptr_t low = control.stack_bottom, high = control.stack_top;
  bool context = __llvm_libc_mmix_context_bounds &&
                 __llvm_libc_mmix_context_bounds(&low, &high);
  return (!context && control.retains_resources_until_process_exit()) ||
         (sp >= low && sp < high && limit >= sp && limit <= high);
}
} // namespace mmix
} // namespace LIBC_NAMESPACE_DECL
#endif
