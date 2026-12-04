//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_TCP_AO_DEL_H
#define LLVM_LIBC_TYPES_STRUCT_TCP_AO_DEL_H
#include "../llvm-libc-macros/stdint-macros.h"
#include "struct_sockaddr_storage.h"

struct tcp_ao_del {
  struct sockaddr_storage addr;
  int32_t ifindex;
  uint32_t set_current : 1;
  uint32_t set_rnext : 1;
  uint32_t del_async : 1;
  uint32_t reserved : 29;
  uint16_t reserved2;
  uint8_t prefix;
  uint8_t sndid;
  uint8_t rcvid;
  uint8_t current_key;
  uint8_t rnext;
  uint8_t keyflags;
} __attribute__((aligned(8)));

#endif // LLVM_LIBC_TYPES_STRUCT_TCP_AO_DEL_H
