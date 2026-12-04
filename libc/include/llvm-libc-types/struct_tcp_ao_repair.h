//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_TCP_AO_REPAIR_H
#define LLVM_LIBC_TYPES_STRUCT_TCP_AO_REPAIR_H
#include "../llvm-libc-macros/stdint-macros.h"

struct tcp_ao_repair {
  uint32_t snt_isn;
  uint32_t rcv_isn;
  uint32_t snd_sne;
  uint32_t rcv_sne;
} __attribute__((aligned(8)));

#endif // LLVM_LIBC_TYPES_STRUCT_TCP_AO_REPAIR_H
