//===-- MMIX ordinary propagation ownership ----------------------*- C++
//-*-===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LIBUNWIND_MMIX_PROPAGATION_H
#define LIBUNWIND_MMIX_PROPAGATION_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void __libunwind_mmix_propagation_callback_begin(void);
void __libunwind_mmix_propagation_callback_end(void);
void __libunwind_mmix_propagation_enter(void *);
void __libunwind_mmix_propagation_landing(void *);
void __libunwind_mmix_propagation_resume(void *);
void __libunwind_mmix_propagation_catch(void *);
void __libunwind_mmix_propagation_abort(void *);
void __libunwind_mmix_propagation_takeover(void *);
intptr_t __libunwind_mmix_propagation_v1(unsigned, void *);
#ifdef __cplusplus
}
#endif
#endif
