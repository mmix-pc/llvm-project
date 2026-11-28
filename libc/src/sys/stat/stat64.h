// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_SYS_STAT_STAT64_H
#define LLVM_LIBC_SRC_SYS_STAT_STAT64_H
#include "hdr/types/struct_stat64.h"
#include "src/sys/stat/stat.h"
namespace LIBC_NAMESPACE_DECL {
int stat64(const char *__restrict path, struct stat64 *__restrict status);
}
#endif
