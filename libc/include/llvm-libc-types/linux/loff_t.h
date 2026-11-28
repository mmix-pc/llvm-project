//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// Definition of loff_t type for Linux.
///
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_LINUX_LOFF_T_H
#define LLVM_LIBC_TYPES_LINUX_LOFF_T_H

// GNU userspace offsets share off64_t's type identity. The kernel typedef
// may use a different same-width integer type and is not the public alias.
typedef __INT64_TYPE__ loff_t;

#endif // LLVM_LIBC_TYPES_LINUX_LOFF_T_H
