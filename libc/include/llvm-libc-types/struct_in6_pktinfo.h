//===-- Definition of struct in6_pktinfo
//--------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_IN6_PKTINFO_H
#define LLVM_LIBC_TYPES_STRUCT_IN6_PKTINFO_H

#include "struct_in6_addr.h"

// Coordinate with Linux UAPI without claiming another libc identity.
#if (!defined(_UAPI_IPV6_H) && !defined(_IPV6_H)) || !__UAPI_DEF_IN6_PKTINFO

struct in6_pktinfo {
  struct in6_addr ipi6_addr;
  unsigned int ipi6_ifindex;
};

#ifdef __linux__
#undef __UAPI_DEF_IN6_PKTINFO
#define __UAPI_DEF_IN6_PKTINFO 0
#endif
#endif

#endif // LLVM_LIBC_TYPES_STRUCT_IN6_PKTINFO_H
