//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_SRC_NETINET_SETSOURCEFILTER_H
#define LLVM_LIBC_SRC_NETINET_SETSOURCEFILTER_H

#include "src/__support/macros/config.h"
#include <netinet/in.h>

namespace LIBC_NAMESPACE_DECL {
int setsourcefilter(int fd, uint32_t interface, const struct sockaddr *group,
                    socklen_t grouplen, uint32_t fmode, uint32_t numsrc,
                    const struct sockaddr_storage *slist);
} // namespace LIBC_NAMESPACE_DECL

#endif // LLVM_LIBC_SRC_NETINET_SETSOURCEFILTER_H
