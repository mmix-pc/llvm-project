//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_TCP_AO_ADD_H
#define LLVM_LIBC_TYPES_STRUCT_TCP_AO_ADD_H
#include "../llvm-libc-macros/stdint-macros.h"
#include "struct_sockaddr_storage.h"

struct tcp_ao_add {
  struct sockaddr_storage addr;
  int8_t alg_name[64];
  int32_t ifindex;
  uint32_t set_current : 1;
  uint32_t set_rnext : 1;
  uint32_t reserved : 30;
  uint16_t reserved2;
  uint8_t prefix;
  uint8_t sndid;
  uint8_t rcvid;
  uint8_t maclen;
  uint8_t keyflags;
  uint8_t keylen;
  uint8_t key[80];
} __attribute__((aligned(8)));

#endif // LLVM_LIBC_TYPES_STRUCT_TCP_AO_ADD_H
