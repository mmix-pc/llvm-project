// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC___SUPPORT_FILE_LARGE_FILE_H
#define LLVM_LIBC_SRC___SUPPORT_FILE_LARGE_FILE_H
#include "src/__support/macros/config.h"
namespace LIBC_NAMESPACE_DECL {
namespace internal {
template <typename To, typename From> void copy_stat(To &to, const From &from) {
  to.st_dev = from.st_dev;
  to.st_ino = from.st_ino;
  to.st_mode = from.st_mode;
  to.st_nlink = from.st_nlink;
  to.st_uid = from.st_uid;
  to.st_gid = from.st_gid;
  to.st_rdev = from.st_rdev;
  to.st_size = from.st_size;
  to.st_atim = from.st_atim;
  to.st_mtim = from.st_mtim;
  to.st_ctim = from.st_ctim;
  to.st_blksize = from.st_blksize;
  to.st_blocks = from.st_blocks;
}
template <typename To, typename From>
void copy_statfs(To &to, const From &from) {
  to.f_type = from.f_type;
  to.f_bsize = from.f_bsize;
  to.f_blocks = from.f_blocks;
  to.f_bfree = from.f_bfree;
  to.f_bavail = from.f_bavail;
  to.f_files = from.f_files;
  to.f_ffree = from.f_ffree;
  to.f_fsid = from.f_fsid;
  to.f_namelen = from.f_namelen;
  to.f_frsize = from.f_frsize;
  to.f_flags = from.f_flags;
  for (unsigned i = 0; i < 4; ++i)
    to.f_spare[i] = from.f_spare[i];
}
template <typename To, typename From>
void copy_statvfs(To &to, const From &from) {
  to.f_bsize = from.f_bsize;
  to.f_frsize = from.f_frsize;
  to.f_blocks = from.f_blocks;
  to.f_bfree = from.f_bfree;
  to.f_bavail = from.f_bavail;
  to.f_files = from.f_files;
  to.f_ffree = from.f_ffree;
  to.f_favail = from.f_favail;
  to.f_fsid = from.f_fsid;
  to.f_flag = from.f_flag;
  to.f_namemax = from.f_namemax;
}
template <typename To, typename From>
void copy_rlimit(To &to, const From &from) {
  to.rlim_cur = from.rlim_cur;
  to.rlim_max = from.rlim_max;
}
} // namespace internal
} // namespace LIBC_NAMESPACE_DECL
#endif
