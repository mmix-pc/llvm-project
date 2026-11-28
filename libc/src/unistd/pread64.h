// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_UNISTD_PREAD64_H
#define LLVM_LIBC_SRC_UNISTD_PREAD64_H
#include "hdr/types/off64_t.h"
#include "src/unistd/pread.h"
namespace LIBC_NAMESPACE_DECL {
ssize_t pread64(int fd, void *buffer, size_t count, off64_t offset);
}
#endif
