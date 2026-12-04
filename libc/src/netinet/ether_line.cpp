//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/netinet/ether_line.h"
#include "src/__support/common.h"
#include "src/netinet/ether_database.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, ether_line,
                   (const char *line, struct ether_addr *addr,
                    char *hostname)) {
  return netinet_internal::ether_line(line, addr, hostname);
}
} // namespace LIBC_NAMESPACE_DECL
