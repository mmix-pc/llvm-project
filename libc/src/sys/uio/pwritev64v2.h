// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_SYS_UIO_PWRITEV64V2_H
#define LLVM_LIBC_SRC_SYS_UIO_PWRITEV64V2_H
#include "hdr/types/off64_t.h"
#include "src/sys/uio/pwritev2.h"
namespace LIBC_NAMESPACE_DECL {
ssize_t pwritev64v2(int fd, const struct iovec *vectors, int count,
                    off64_t offset, int flags);
}
#endif
