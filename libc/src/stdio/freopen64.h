// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_STDIO_FREOPEN64_H
#define LLVM_LIBC_SRC_STDIO_FREOPEN64_H
#include "src/stdio/freopen.h"
namespace LIBC_NAMESPACE_DECL {
::FILE *freopen64(const char *__restrict path, const char *__restrict mode,
                  ::FILE *__restrict stream);
}
#endif
