// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_FCNTL_POSIX_FADVISE64_H
#define LLVM_LIBC_SRC_FCNTL_POSIX_FADVISE64_H
#include "hdr/types/off64_t.h"
#include "src/fcntl/posix_fadvise.h"
namespace LIBC_NAMESPACE_DECL {
int posix_fadvise64(int fd, off64_t offset, off64_t length, int advice);
}
#endif
