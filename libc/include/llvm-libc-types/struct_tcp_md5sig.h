//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_TCP_MD5SIG_H
#define LLVM_LIBC_TYPES_STRUCT_TCP_MD5SIG_H
#include "../llvm-libc-macros/stdint-macros.h"
#include "struct_sockaddr_storage.h"

struct tcp_md5sig {
  struct sockaddr_storage tcpm_addr;
  uint8_t tcpm_flags;
  uint8_t tcpm_prefixlen;
  uint16_t tcpm_keylen;
  int tcpm_ifindex;
  uint8_t tcpm_key[80];
};

#endif // LLVM_LIBC_TYPES_STRUCT_TCP_MD5SIG_H
