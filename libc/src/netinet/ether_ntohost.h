//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_SRC_NETINET_ETHER_NTOHOST_H
#define LLVM_LIBC_SRC_NETINET_ETHER_NTOHOST_H

#include "src/__support/macros/config.h"
#include <netinet/ether.h>

namespace LIBC_NAMESPACE_DECL {
int ether_ntohost(char *hostname, const struct ether_addr *addr);
} // namespace LIBC_NAMESPACE_DECL

#endif // LLVM_LIBC_SRC_NETINET_ETHER_NTOHOST_H
