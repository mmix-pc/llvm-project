// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef LLVM_LIBC_SRC_LLVM_LIBC_THREAD_SYNC_H
#define LLVM_LIBC_SRC_LLVM_LIBC_THREAD_SYNC_H
#include "src/__support/macros/config.h"
#include <llvm-libc/thread_sync.h>
namespace LIBC_NAMESPACE_DECL {
int __llvm_libc_thread_sync_query_v1(struct __llvm_libc_thread_sync_info_v1 *,
                                     size_t);
long __llvm_libc_thread_sync_syscall6_v1(long, long, long, long, long, long,
                                         long);
} // namespace LIBC_NAMESPACE_DECL
#endif
