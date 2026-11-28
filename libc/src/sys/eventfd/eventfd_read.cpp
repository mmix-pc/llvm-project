// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/sys/eventfd/eventfd_read.h"
#include "src/__support/common.h"
#include "src/unistd/read.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, eventfd_read, (int fd, eventfd_t *value)) {
  return LIBC_NAMESPACE::read(fd, value, sizeof(eventfd_t)) ==
                 static_cast<ssize_t>(sizeof(eventfd_t))
             ? 0
             : -1;
}
} // namespace LIBC_NAMESPACE_DECL
