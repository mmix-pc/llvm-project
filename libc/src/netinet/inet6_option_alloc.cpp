//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/inet6_option_alloc.h"
#include "src/__support/common.h"
#include "src/netinet/ipv6_options.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(uint8_t *, inet6_option_alloc,
                   (struct cmsghdr * cmsg, int datalen, int multx, int plusy)) {
  return netinet_internal::inet6_option_alloc(cmsg, datalen, multx, plusy);
}
} // namespace LIBC_NAMESPACE_DECL
