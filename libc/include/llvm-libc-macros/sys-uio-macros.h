// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_MACROS_SYS_UIO_MACROS_H
#define LLVM_LIBC_MACROS_SYS_UIO_MACROS_H
#if !defined(__LIBC_EXPLICIT_NAMESPACE) || defined(__LIBC_USE_GNU)
#define RWF_HIPRI 0x00000001
#define RWF_DSYNC 0x00000002
#define RWF_SYNC 0x00000004
#define RWF_NOWAIT 0x00000008
#define RWF_APPEND 0x00000010
#define RWF_NOAPPEND 0x00000020
#define RWF_ATOMIC 0x00000040
#define RWF_DONTCACHE 0x00000080
#define RWF_NOSIGNAL 0x00000100
#endif
#endif
