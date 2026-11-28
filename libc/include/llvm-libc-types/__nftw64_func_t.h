// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_TYPES___NFTW64_FUNC_T_H
#define LLVM_LIBC_TYPES___NFTW64_FUNC_T_H
#include "struct_stat64.h"
#include "struct_FTW.h"
typedef int (*__nftw64_func_t)(const char *, const struct stat64 *, int, struct FTW *);
#endif
