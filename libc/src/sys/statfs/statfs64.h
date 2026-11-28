// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_SYS_STATFS_STATFS64_H
#define LLVM_LIBC_SRC_SYS_STATFS_STATFS64_H
#include "hdr/types/struct_statfs64.h"
#include "src/sys/statfs/statfs.h"
namespace LIBC_NAMESPACE_DECL {
int statfs64(const char *path, struct statfs64 *status);
}
#endif
