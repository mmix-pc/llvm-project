// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef LLVM_LIBC_TYPES_STRUCT_AR_HDR_H
#define LLVM_LIBC_TYPES_STRUCT_AR_HDR_H

// On-disk archive member header. Numeric fields contain ASCII digits padded
// with spaces, not native integers. None of these fields is NUL-terminated.
struct ar_hdr {
  char ar_name[16];
  char ar_date[12]; // Decimal seconds since the epoch.
  char ar_uid[6];  // Decimal user ID.
  char ar_gid[6];  // Decimal group ID.
  char ar_mode[8]; // Octal mode.
  char ar_size[10]; // Decimal member size in bytes, excluding alignment padding.
  char ar_fmag[2];
};

#endif // LLVM_LIBC_TYPES_STRUCT_AR_HDR_H
