// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_FTW_NFTW64_H
#define LLVM_LIBC_SRC_FTW_NFTW64_H
#include "hdr/types/struct_stat64.h"
#include "src/ftw/nftw.h"
namespace LIBC_NAMESPACE_DECL {
int nftw64(const char *path,
           int (*callback)(const char *, const struct stat64 *, int,
                           struct FTW *),
           int fd_limit, int flags);
}
#endif
