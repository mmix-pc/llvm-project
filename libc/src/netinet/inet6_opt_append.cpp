//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/inet6_opt_append.h"
#include "src/__support/common.h"
#include "src/netinet/ipv6_options.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, inet6_opt_append,
                   (void *extbuf, socklen_t extlen, int offset, uint8_t type,
                    socklen_t len, uint8_t align, void **databufp)) {
  return netinet_internal::inet6_opt_append(extbuf, extlen, offset, type, len,
                                            align, databufp);
}
} // namespace LIBC_NAMESPACE_DECL
