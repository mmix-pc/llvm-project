// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_TYPES_STRUCT_GROUP_FILTER_H
#define LLVM_LIBC_TYPES_STRUCT_GROUP_FILTER_H
#include "../llvm-libc-macros/stdint-macros.h"
#include "struct_sockaddr_storage.h"
#if (!defined(_UAPI_LINUX_IN_H) && !defined(_LINUX_IN_H)) || !__UAPI_DEF_IP_MREQ
struct group_filter {
  uint32_t gf_interface;
  struct sockaddr_storage gf_group;
  uint32_t gf_fmode, gf_numsrc;
  struct sockaddr_storage gf_slist[1];
};
#ifdef __linux__
#undef __UAPI_DEF_IP_MREQ
#define __UAPI_DEF_IP_MREQ 0
#endif
#endif
#endif
