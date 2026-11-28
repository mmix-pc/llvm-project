// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_SYS_RESOURCE_SETRLIMIT64_H
#define LLVM_LIBC_SRC_SYS_RESOURCE_SETRLIMIT64_H
#include "hdr/types/struct_rlimit64.h"
#include "src/sys/resource/setrlimit.h"
namespace LIBC_NAMESPACE_DECL {
int setrlimit64(int resource, const struct rlimit64 *limit);
}
#endif
