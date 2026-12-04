//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_STRUCT_OSOCKADDR_H
#define LLVM_LIBC_TYPES_STRUCT_OSOCKADDR_H

// The fixed 4.3 BSD address record used on the talk protocol wire.
// This is distinct from the platform's struct sockaddr.
struct osockaddr {
  unsigned short sa_family;
  unsigned char sa_data[14];
};

#endif // LLVM_LIBC_TYPES_STRUCT_OSOCKADDR_H
