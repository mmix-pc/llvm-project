//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// Definition of macros from dirent.h.
///
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_MACROS_LINUX_DIRENT_MACROS_H
#define LLVM_LIBC_MACROS_LINUX_DIRENT_MACROS_H

#define DT_UNKNOWN 0
#define DT_FIFO 1
#define DT_CHR 2
#define DT_DIR 4
#define DT_BLK 6
#define DT_REG 8
#define DT_LNK 10
#define DT_SOCK 12

// Linux does not return distinct directory types for these objects.
#define DT_MQ 16
#define DT_SEM 17
#define DT_SHM 18

#if !defined(__LIBC_EXPLICIT_NAMESPACE) || defined(__LIBC_USE_DEFAULT)
#define IFTODT(mode) (((mode) & 0170000) >> 12)
#define DTTOIF(type) (((type) & 017) << 12)
#endif

#endif // LLVM_LIBC_MACROS_LINUX_DIRENT_MACROS_H
