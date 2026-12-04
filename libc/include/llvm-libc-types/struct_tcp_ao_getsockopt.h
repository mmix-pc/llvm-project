//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_TCP_AO_GETSOCKOPT_H
#define LLVM_LIBC_TYPES_STRUCT_TCP_AO_GETSOCKOPT_H
#include "../llvm-libc-macros/stdint-macros.h"
#include "struct_sockaddr_storage.h"

struct tcp_ao_getsockopt {
  struct sockaddr_storage addr;
  uint8_t alg_name[64];
  uint8_t key[80];
  uint32_t nkeys;
  uint16_t is_current : 1;
  uint16_t is_rnext : 1;
  uint16_t get_all : 1;
  uint16_t reserved : 13;
  uint8_t sndid;
  uint8_t rcvid;
  uint8_t prefix;
  uint8_t maclen;
  uint8_t keyflags;
  uint8_t keylen;
  int32_t ifindex;
  uint64_t pkt_good;
  uint64_t pkt_bad;
} __attribute__((aligned(8)));

#endif // LLVM_LIBC_TYPES_STRUCT_TCP_AO_GETSOCKOPT_H
