//===-- Definition of struct in_addr --------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_IN_ADDR_H
#define LLVM_LIBC_TYPES_STRUCT_IN_ADDR_H

#include "in_addr_t.h"

// Coordinate with Linux UAPI without claiming another libc identity.
#if (!defined(_UAPI_LINUX_IN_H) && !defined(_LINUX_IN_H)) || !__UAPI_DEF_IN_ADDR

struct in_addr {
  in_addr_t s_addr;
};

#ifdef __linux__
#undef __UAPI_DEF_IN_ADDR
#define __UAPI_DEF_IN_ADDR 0
#endif
#endif

#endif // LLVM_LIBC_TYPES_STRUCT_IN_ADDR_H
