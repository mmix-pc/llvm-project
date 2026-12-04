//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_TCP_DIAG_MD5SIG_H
#define LLVM_LIBC_TYPES_STRUCT_TCP_DIAG_MD5SIG_H
#include "../llvm-libc-macros/stdint-macros.h"

struct tcp_diag_md5sig {
  uint8_t tcpm_family;
  uint8_t tcpm_prefixlen;
  uint16_t tcpm_keylen;
  uint32_t tcpm_addr[4];
  uint8_t tcpm_key[80];
};

#endif // LLVM_LIBC_TYPES_STRUCT_TCP_DIAG_MD5SIG_H
