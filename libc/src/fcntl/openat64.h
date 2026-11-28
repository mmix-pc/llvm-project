// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_FCNTL_OPENAT64_H
#define LLVM_LIBC_SRC_FCNTL_OPENAT64_H
#include "src/fcntl/openat.h"
namespace LIBC_NAMESPACE_DECL {
int openat64(int dirfd, const char *path, int flags, ...);
}
#endif
