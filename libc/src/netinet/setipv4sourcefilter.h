//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_SRC_NETINET_SETIPV4SOURCEFILTER_H
#define LLVM_LIBC_SRC_NETINET_SETIPV4SOURCEFILTER_H

#include "src/__support/macros/config.h"
#include <netinet/in.h>

namespace LIBC_NAMESPACE_DECL {
int setipv4sourcefilter(int fd, struct in_addr interface, struct in_addr group,
                        uint32_t fmode, uint32_t numsrc,
                        const struct in_addr *slist);
} // namespace LIBC_NAMESPACE_DECL

#endif // LLVM_LIBC_SRC_NETINET_SETIPV4SOURCEFILTER_H
