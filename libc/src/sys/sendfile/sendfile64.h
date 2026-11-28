// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_SYS_SENDFILE_SENDFILE64_H
#define LLVM_LIBC_SRC_SYS_SENDFILE_SENDFILE64_H
#include "hdr/types/off64_t.h"
#include "src/sys/sendfile/sendfile.h"
namespace LIBC_NAMESPACE_DECL {
ssize_t sendfile64(int out_fd, int in_fd, off64_t *offset, size_t count);
}
#endif
