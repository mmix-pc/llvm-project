// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_SYS_STATVFS_STATVFS64_H
#define LLVM_LIBC_SRC_SYS_STATVFS_STATVFS64_H
#include "hdr/types/struct_statvfs64.h"
#include "src/sys/statvfs/statvfs.h"
namespace LIBC_NAMESPACE_DECL {
int statvfs64(const char *__restrict path, struct statvfs64 *__restrict status);
}
#endif
