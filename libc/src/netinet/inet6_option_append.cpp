//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/inet6_option_append.h"
#include "src/__support/common.h"
#include "src/netinet/ipv6_options.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, inet6_option_append,
                   (struct cmsghdr * cmsg, const uint8_t *typep, int multx,
                    int plusy)) {
  return netinet_internal::inet6_option_append(cmsg, typep, multx, plusy);
}
} // namespace LIBC_NAMESPACE_DECL
