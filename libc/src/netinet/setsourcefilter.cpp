//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/setsourcefilter.h"
#include "src/__support/common.h"
#include "src/netinet/source_filter.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, setsourcefilter,
                   (int fd, uint32_t interface, const struct sockaddr *group,
                    socklen_t grouplen, uint32_t fmode, uint32_t numsrc,
                    const struct sockaddr_storage *slist)) {
  return netinet_internal::setsourcefilter(fd, interface, group, grouplen,
                                           fmode, numsrc, slist);
}
} // namespace LIBC_NAMESPACE_DECL
