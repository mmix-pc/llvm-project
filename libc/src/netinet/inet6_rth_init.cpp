//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/inet6_rth_init.h"
#include "src/__support/common.h"
#include "src/netinet/ipv6_routing.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(void *, inet6_rth_init,
                   (void *bp, socklen_t bp_len, int type, int segments)) {
  return netinet_internal::inet6_rth_init(bp, bp_len, type, segments);
}
} // namespace LIBC_NAMESPACE_DECL
