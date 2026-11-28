//===-- MMIX Linux region allocator -----------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_SRC_STDLIB_LINUX_MMIX_ALLOCATOR_H
#define LLVM_LIBC_SRC_STDLIB_LINUX_MMIX_ALLOCATOR_H

#include "hdr/types/size_t.h"
#include "src/__support/macros/config.h"

namespace LIBC_NAMESPACE_DECL {
namespace mmix {

void *allocate(size_t size, size_t alignment = 1);
void *resize(void *ptr, size_t size);
void deallocate(void *ptr);
size_t usable_size(void *ptr);
void allocator_fork_prepare();
bool allocator_fork_try_prepare();
void allocator_fork_release();

} // namespace mmix
} // namespace LIBC_NAMESPACE_DECL

#endif // LLVM_LIBC_SRC_STDLIB_LINUX_MMIX_ALLOCATOR_H
