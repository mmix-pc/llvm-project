// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_UNISTD_TRUNCATE64_H
#define LLVM_LIBC_SRC_UNISTD_TRUNCATE64_H
#include "hdr/types/off64_t.h"
#include "src/unistd/truncate.h"
namespace LIBC_NAMESPACE_DECL {
int truncate64(const char *path, off64_t length);
}
#endif
