// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef LLVM_LIBC_THREAD_SYNC_H
#define LLVM_LIBC_THREAD_SYNC_H
#include <stddef.h>
#include <stdint.h>

#define LLVM_LIBC_THREAD_SYNC_VERSION 1
#define LLVM_LIBC_THREAD_SYNC_CLOSED_RUNTIME 1
#define LLVM_LIBC_THREAD_SYNC_FATAL_127 1
#define LLVM_LIBC_THREAD_SYNC_CAPSET 1
#define LLVM_LIBC_THREAD_SYNC_KEEPCAPS 2
#define LLVM_LIBC_THREAD_SYNC_SECUREBITS 4
#define LLVM_LIBC_THREAD_SYNC_BOUNDING 8
#define LLVM_LIBC_THREAD_SYNC_AMBIENT 16
#define LLVM_LIBC_THREAD_SYNC_GETPID 32

struct __llvm_libc_thread_sync_info_v1 {
  uint32_t version, size, scope, failure_policy;
  uint64_t operations;
};
#ifdef __cplusplus
extern "C" {
#endif
// Only tasks created through the LLVM libc lifecycle participate. Applications
// using unmanaged clone/Go tasks cannot use this interface. Requires procfs and
// process_vm_readv for capset input staging. Not async-signal-safe or
// reentrant. No deferred cancellation point. Unsupported requests fail with
// ENOTSUP before mutation; inconsistent partially applied requests terminate
// with status 127.
int __llvm_libc_thread_sync_query_v1(struct __llvm_libc_thread_sync_info_v1 *,
                                     size_t);
long __llvm_libc_thread_sync_syscall6_v1(long, long, long, long, long, long,
                                         long);
#ifdef __cplusplus
}
#endif
#endif
