//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/bindresvport6.h"
#include "src/__support/common.h"
#include "src/netinet/reserved_port.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, bindresvport6, (int fd, struct sockaddr_in6 *address)) {
  return netinet_internal::bindresvport6(fd, address);
}
} // namespace LIBC_NAMESPACE_DECL
