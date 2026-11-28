// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/sys/eventfd/eventfd_write.h"
#include "src/__support/common.h"
#include "src/unistd/write.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, eventfd_write, (int fd, eventfd_t value)) {
  return LIBC_NAMESPACE::write(fd, &value, sizeof(eventfd_t)) ==
                 static_cast<ssize_t>(sizeof(eventfd_t))
             ? 0
             : -1;
}
} // namespace LIBC_NAMESPACE_DECL
