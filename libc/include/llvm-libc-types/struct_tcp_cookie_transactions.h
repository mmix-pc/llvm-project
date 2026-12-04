//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_TCP_COOKIE_TRANSACTIONS_H
#define LLVM_LIBC_TYPES_STRUCT_TCP_COOKIE_TRANSACTIONS_H
#include "../llvm-libc-macros/stdint-macros.h"

struct tcp_cookie_transactions {
  uint16_t tcpct_flags;
  uint8_t __tcpct_pad1;
  uint8_t tcpct_cookie_desired;
  uint16_t tcpct_s_data_desired;
  uint16_t tcpct_used;
  uint8_t tcpct_value[536];
};

#endif // LLVM_LIBC_TYPES_STRUCT_TCP_COOKIE_TRANSACTIONS_H
