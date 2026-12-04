//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_TCP_REPAIR_WINDOW_H
#define LLVM_LIBC_TYPES_STRUCT_TCP_REPAIR_WINDOW_H
#include "../llvm-libc-macros/stdint-macros.h"

struct tcp_repair_window {
  uint32_t snd_wl1;
  uint32_t snd_wnd;
  uint32_t max_window;
  uint32_t rcv_wnd;
  uint32_t rcv_wup;
};

#endif // LLVM_LIBC_TYPES_STRUCT_TCP_REPAIR_WINDOW_H
