// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_TYPES_STRUCT_LASTLOG_H
#define LLVM_LIBC_TYPES_STRUCT_LASTLOG_H
#include "time_t.h"

// Native time and byte order, without the x86 compat32 accounting-file ABI.
struct lastlog {
  time_t ll_time;
  char ll_line[32];
  char ll_host[256];
};
#endif
