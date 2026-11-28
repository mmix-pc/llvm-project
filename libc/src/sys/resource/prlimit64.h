// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_SYS_RESOURCE_PRLIMIT64_H
#define LLVM_LIBC_SRC_SYS_RESOURCE_PRLIMIT64_H
#include "hdr/types/struct_rlimit64.h"
#include "src/sys/resource/prlimit.h"
namespace LIBC_NAMESPACE_DECL {
int prlimit64(pid_t pid, int resource, const struct rlimit64 *new_limit,
              struct rlimit64 *old_limit);
}
#endif
