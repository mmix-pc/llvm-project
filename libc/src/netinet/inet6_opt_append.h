//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_SRC_NETINET_INET6_OPT_APPEND_H
#define LLVM_LIBC_SRC_NETINET_INET6_OPT_APPEND_H

#include "src/__support/macros/config.h"
#include <netinet/in.h>

namespace LIBC_NAMESPACE_DECL {
int inet6_opt_append(void *extbuf, socklen_t extlen, int offset, uint8_t type,
                     socklen_t len, uint8_t align, void **databufp);
} // namespace LIBC_NAMESPACE_DECL

#endif // LLVM_LIBC_SRC_NETINET_INET6_OPT_APPEND_H
