// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_TYPES_STRUCT_DIRENT64_H
#define LLVM_LIBC_TYPES_STRUCT_DIRENT64_H
#include "struct_dirent.h"
#if __SIZEOF_POINTER__ == 8
// Native LP64 directory records already have 64-bit inode and offset fields.
// A tag spelling alias also preserves callback type identity in C and C++.
#define dirent64 dirent
#else
struct dirent64 {
  __UINT64_TYPE__ d_ino;
  __INT64_TYPE__ d_off;
  unsigned short d_reclen;
  unsigned char d_type;
  char d_name[1];
};
#endif
#endif
