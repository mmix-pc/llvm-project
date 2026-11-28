// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_SYS_STATFS_FSTATFS64_H
#define LLVM_LIBC_SRC_SYS_STATFS_FSTATFS64_H
#include "hdr/types/struct_statfs64.h"
#include "src/sys/statfs/fstatfs.h"
namespace LIBC_NAMESPACE_DECL {
int fstatfs64(int fd, struct statfs64 *status);
}
#endif
