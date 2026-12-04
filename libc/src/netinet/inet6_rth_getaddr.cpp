//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/inet6_rth_getaddr.h"
#include "src/__support/common.h"
#include "src/netinet/ipv6_routing.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(struct in6_addr *, inet6_rth_getaddr,
                   (const void *bp, int index)) {
  return netinet_internal::inet6_rth_getaddr(bp, index);
}
} // namespace LIBC_NAMESPACE_DECL
