// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_FCNTL_OPEN64_H
#define LLVM_LIBC_SRC_FCNTL_OPEN64_H
#include "src/fcntl/open.h"
namespace LIBC_NAMESPACE_DECL {
int open64(const char *path, int flags, ...);
}
#endif
