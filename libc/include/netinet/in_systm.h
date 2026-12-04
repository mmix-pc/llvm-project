//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_NETINET_IN_SYSTM_H
#define LLVM_LIBC_NETINET_IN_SYSTM_H

#include <stdint.h>

// Network-order integer containers; n_time stores an Internet timestamp.
typedef uint16_t n_short;
typedef uint32_t n_long;
typedef uint32_t n_time;

#endif // LLVM_LIBC_NETINET_IN_SYSTM_H
