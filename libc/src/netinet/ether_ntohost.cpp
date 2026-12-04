//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/ether_ntohost.h"
#include "src/__support/common.h"
#include "src/netinet/ether_database.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, ether_ntohost,
                   (char *hostname, const struct ether_addr *addr)) {
  return netinet_internal::ether_ntohost(hostname, addr);
}
} // namespace LIBC_NAMESPACE_DECL
