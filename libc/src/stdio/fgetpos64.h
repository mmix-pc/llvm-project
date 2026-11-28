// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_STDIO_FGETPOS64_H
#define LLVM_LIBC_SRC_STDIO_FGETPOS64_H
#include "hdr/types/fpos64_t.h"
#include "src/stdio/fgetpos.h"
namespace LIBC_NAMESPACE_DECL {
int fgetpos64(::FILE *__restrict stream, fpos64_t *__restrict position);
}
#endif
