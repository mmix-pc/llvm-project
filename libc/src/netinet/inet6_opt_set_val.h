//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_SRC_NETINET_INET6_OPT_SET_VAL_H
#define LLVM_LIBC_SRC_NETINET_INET6_OPT_SET_VAL_H

#include "src/__support/macros/config.h"
#include <netinet/in.h>

namespace LIBC_NAMESPACE_DECL {
int inet6_opt_set_val(void *databuf, int offset, void *val, socklen_t vallen);
} // namespace LIBC_NAMESPACE_DECL

#endif // LLVM_LIBC_SRC_NETINET_INET6_OPT_SET_VAL_H
