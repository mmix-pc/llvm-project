// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_TYPES_STRUCT_RLIMIT64_H
#define LLVM_LIBC_TYPES_STRUCT_RLIMIT64_H
#include "struct_rlimit.h"
#include "rlim64_t.h"
struct rlimit64 {
  rlim64_t rlim_cur;
  rlim64_t rlim_max;
};
#endif
