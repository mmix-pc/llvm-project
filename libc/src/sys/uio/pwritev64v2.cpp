// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/sys/uio/pwritev64v2.h"
#include "src/__support/common.h"
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(void *) == 8,
              "compatibility wrappers require native LP64");
static_assert(sizeof(off_t) == 8, "native offsets must be 64 bits");
LLVM_LIBC_FUNCTION(ssize_t, pwritev64v2,
                   (int fd, const struct iovec *vectors, int count,
                    off64_t offset, int flags)) {
  return LIBC_NAMESPACE::pwritev2(fd, vectors, count, offset, flags);
}
} // namespace LIBC_NAMESPACE_DECL
