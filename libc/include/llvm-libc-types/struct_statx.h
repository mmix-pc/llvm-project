// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef LLVM_LIBC_TYPES_STRUCT_STATX_H
#define LLVM_LIBC_TYPES_STRUCT_STATX_H

// Use the extensible kernel ABI directly, including its timestamp and mask
// definitions. The UAPI include guard also permits either public include order.
#ifdef __linux__
#include <linux/stat.h>
#endif

#endif
