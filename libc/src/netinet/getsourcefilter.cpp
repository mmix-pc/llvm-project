//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/getsourcefilter.h"
#include "src/__support/common.h"
#include "src/netinet/source_filter.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, getsourcefilter,
                   (int fd, uint32_t interface, const struct sockaddr *group,
                    socklen_t grouplen, uint32_t *fmode, uint32_t *numsrc,
                    struct sockaddr_storage *slist)) {
  return netinet_internal::getsourcefilter(fd, interface, group, grouplen,
                                           fmode, numsrc, slist);
}
} // namespace LIBC_NAMESPACE_DECL
