//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_SRC_NETINET_INET6_OPTION_ALLOC_H
#define LLVM_LIBC_SRC_NETINET_INET6_OPTION_ALLOC_H

#include "src/__support/macros/config.h"
#include <netinet/in.h>

namespace LIBC_NAMESPACE_DECL {
uint8_t *inet6_option_alloc(struct cmsghdr *cmsg, int datalen, int multx,
                            int plusy);
} // namespace LIBC_NAMESPACE_DECL

#endif // LLVM_LIBC_SRC_NETINET_INET6_OPTION_ALLOC_H
