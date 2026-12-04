//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/setipv4sourcefilter.h"
#include "src/__support/common.h"
#include "src/netinet/source_filter.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, setipv4sourcefilter,
                   (int fd, struct in_addr interface, struct in_addr group,
                    uint32_t fmode, uint32_t numsrc,
                    const struct in_addr *slist)) {
  return netinet_internal::setipv4sourcefilter(fd, interface, group, fmode,
                                               numsrc, slist);
}
} // namespace LIBC_NAMESPACE_DECL
