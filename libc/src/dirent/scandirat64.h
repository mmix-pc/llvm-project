// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_DIRENT_SCANDIRAT64_H
#define LLVM_LIBC_SRC_DIRENT_SCANDIRAT64_H
#include "hdr/types/DIR.h"
#include "hdr/types/struct_dirent64.h"
#include "src/__support/macros/config.h"
namespace LIBC_NAMESPACE_DECL {
int scandirat64(int fd, const char *path, struct dirent64 ***list,
                int (*filter)(const struct dirent64 *),
                int (*compare)(const struct dirent64 **,
                               const struct dirent64 **));
}
#endif
