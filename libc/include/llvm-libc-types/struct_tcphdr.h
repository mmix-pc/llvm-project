//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_TCPHDR_H
#define LLVM_LIBC_TYPES_STRUCT_TCPHDR_H
#include "../llvm-libc-macros/stdint-macros.h"

struct tcphdr {
  __extension__ union {
    struct {
      uint16_t th_sport, th_dport;
      uint32_t th_seq, th_ack;
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
      uint8_t th_x2 : 4, th_off : 4;
#else
      uint8_t th_off : 4, th_x2 : 4;
#endif
      uint8_t th_flags;
      uint16_t th_win, th_sum, th_urp;
    };
    struct {
      uint16_t source, dest;
      uint32_t seq, ack_seq;
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
      uint16_t res1 : 4, doff : 4, fin : 1, syn : 1, rst : 1, psh : 1, ack : 1,
          urg : 1, res2 : 2;
#else
      uint16_t doff : 4, res1 : 4, res2 : 2, urg : 1, ack : 1, psh : 1, rst : 1,
          syn : 1, fin : 1;
#endif
      uint16_t window, check, urg_ptr;
    };
  };
};

#endif // LLVM_LIBC_TYPES_STRUCT_TCPHDR_H
