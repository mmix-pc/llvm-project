//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_TCP_AO_INFO_OPT_H
#define LLVM_LIBC_TYPES_STRUCT_TCP_AO_INFO_OPT_H
#include "../llvm-libc-macros/stdint-macros.h"

struct tcp_ao_info_opt {
  uint32_t set_current : 1;
  uint32_t set_rnext : 1;
  uint32_t ao_required : 1;
  uint32_t set_counters : 1;
  uint32_t accept_icmps : 1;
  uint32_t reserved : 27;
  uint16_t reserved2;
  uint8_t current_key;
  uint8_t rnext;
  uint64_t pkt_good;
  uint64_t pkt_bad;
  uint64_t pkt_key_not_found;
  uint64_t pkt_ao_required;
  uint64_t pkt_dropped_icmp;
} __attribute__((aligned(8)));

#endif // LLVM_LIBC_TYPES_STRUCT_TCP_AO_INFO_OPT_H
