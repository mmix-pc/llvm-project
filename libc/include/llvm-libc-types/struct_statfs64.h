// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_TYPES_STRUCT_STATFS64_H
#define LLVM_LIBC_TYPES_STRUCT_STATFS64_H
#include "struct_statfs.h"
#include "fsblkcnt64_t.h"
#include "fsfilcnt64_t.h"
struct statfs64 {
  unsigned long f_type;
  unsigned long f_bsize;
  fsblkcnt64_t f_blocks;
  fsblkcnt64_t f_bfree;
  fsblkcnt64_t f_bavail;
  fsfilcnt64_t f_files;
  fsfilcnt64_t f_ffree;
  fsid_t f_fsid;
  unsigned long f_namelen;
  unsigned long f_frsize;
  unsigned long f_flags;
  unsigned long f_spare[4];
};
#endif
