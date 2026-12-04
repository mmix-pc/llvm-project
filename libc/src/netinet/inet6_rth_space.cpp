//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/inet6_rth_space.h"
#include "src/__support/common.h"
#include "src/netinet/ipv6_routing.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(socklen_t, inet6_rth_space, (int type, int segments)) {
  return netinet_internal::inet6_rth_space(type, segments);
}
} // namespace LIBC_NAMESPACE_DECL
