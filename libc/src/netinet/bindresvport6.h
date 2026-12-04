//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_SRC_NETINET_BINDRESVPORT6_H
#define LLVM_LIBC_SRC_NETINET_BINDRESVPORT6_H

#include "src/__support/macros/config.h"
#include <netinet/in.h>

namespace LIBC_NAMESPACE_DECL {
int bindresvport6(int fd, struct sockaddr_in6 *address);
} // namespace LIBC_NAMESPACE_DECL

#endif // LLVM_LIBC_SRC_NETINET_BINDRESVPORT6_H
