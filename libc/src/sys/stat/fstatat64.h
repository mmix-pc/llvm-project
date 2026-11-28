// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_SYS_STAT_FSTATAT64_H
#define LLVM_LIBC_SRC_SYS_STAT_FSTATAT64_H
#include "hdr/types/struct_stat64.h"
#include "src/sys/stat/fstatat.h"
namespace LIBC_NAMESPACE_DECL {
int fstatat64(int dirfd, const char *__restrict path,
              struct stat64 *__restrict status, int flags);
}
#endif
