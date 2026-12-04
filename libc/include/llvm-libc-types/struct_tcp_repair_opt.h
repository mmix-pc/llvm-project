//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_TCP_REPAIR_OPT_H
#define LLVM_LIBC_TYPES_STRUCT_TCP_REPAIR_OPT_H
#include "../llvm-libc-macros/stdint-macros.h"

struct tcp_repair_opt {
  uint32_t opt_code;
  uint32_t opt_val;
};

#endif // LLVM_LIBC_TYPES_STRUCT_TCP_REPAIR_OPT_H
