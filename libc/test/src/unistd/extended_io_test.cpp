// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/fcntl_macros.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/libc_errno.h"
#include "src/fcntl/fallocate.h"
#include "src/fcntl/splice.h"
#include "src/fcntl/tee.h"
#include "src/fcntl/vmsplice.h"
#include "src/sys/uio/preadv.h"
#include "src/sys/uio/preadv2.h"
#include "src/sys/uio/pwritev.h"
#include "src/sys/uio/pwritev2.h"
#include "src/unistd/copy_file_range.h"
#include "test/UnitTest/Test.h"
#include <errno.h>
#include <sys/syscall.h>
using LIBC_NAMESPACE::syscall_impl;
namespace {
struct File {
  int fd;
  File()
      : fd(static_cast<int>(
            syscall_impl<long>(SYS_memfd_create, "io-test", 1))) {}
  ~File() {
    if (fd >= 0)
      syscall_impl<long>(SYS_close, fd);
  }
};
} // namespace
TEST(LlvmLibcExtendedIo, PositionedVectors) {
  File file;
  ASSERT_GE(file.fd, 0);
  char a[] = "ab", b[] = "cde", out[8] = {};
  iovec input[] = {{a, 2}, {b, 3}}, output[] = {{out, 3}, {out + 3, 5}};
  ASSERT_EQ(LIBC_NAMESPACE::pwritev(file.fd, input, 2, off_t(1) << 33),
            ssize_t(5));
  ASSERT_EQ(LIBC_NAMESPACE::preadv(file.fd, output, 2, off_t(1) << 33),
            ssize_t(5));
  EXPECT_STREQ(out, "abcde");
  EXPECT_EQ(syscall_impl<long>(SYS_lseek, file.fd, 0, 1), 0L);
  ASSERT_EQ(LIBC_NAMESPACE::pwritev2(file.fd, input, 2, -1, 0), ssize_t(5));
  EXPECT_EQ(syscall_impl<long>(SYS_lseek, file.fd, 0, 1), 5L);
  ASSERT_EQ(syscall_impl<long>(SYS_lseek, file.fd, 0, 0), 0L);
  ASSERT_EQ(LIBC_NAMESPACE::preadv2(file.fd, output, 2, -1, 0), ssize_t(8));
  EXPECT_EQ(syscall_impl<long>(SYS_lseek, file.fd, 0, 1), 8L);
  EXPECT_EQ(LIBC_NAMESPACE::preadv(file.fd, output, 2, -1), ssize_t(-1));
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(LIBC_NAMESPACE::pwritev(file.fd, input, 1025, 0), ssize_t(-1));
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(LIBC_NAMESPACE::preadv2(file.fd, output, 2, 0, 0x40000000),
            ssize_t(-1));
  EXPECT_EQ(int(libc_errno), EOPNOTSUPP);
  EXPECT_EQ(LIBC_NAMESPACE::pwritev(file.fd, nullptr, 0, 0), ssize_t(0));
}
TEST(LlvmLibcExtendedIo, RangeCopy) {
  File source, dest;
  ASSERT_GE(source.fd, 0);
  ASSERT_GE(dest.fd, 0);
  ASSERT_EQ(syscall_impl<long>(SYS_write, source.fd, "abcdef", 6), 6L);
  off_t in = 1, out = 2;
  ASSERT_EQ(
      LIBC_NAMESPACE::copy_file_range(source.fd, &in, dest.fd, &out, 9, 0),
      ssize_t(5));
  EXPECT_EQ(in, off_t(6));
  EXPECT_EQ(out, off_t(7));
  EXPECT_EQ(syscall_impl<long>(SYS_lseek, source.fd, 0, 1), 6L);
  EXPECT_EQ(syscall_impl<long>(SYS_lseek, dest.fd, 0, 1), 0L);
  char bytes[6] = {};
  ASSERT_EQ(syscall_impl<long>(SYS_pread64, dest.fd, bytes, 5, 2), 5L);
  EXPECT_STREQ(bytes, "bcdef");
  EXPECT_EQ(
      LIBC_NAMESPACE::copy_file_range(source.fd, &in, dest.fd, &out, 1, 0),
      ssize_t(0));
  in = 0;
  out = 1;
  EXPECT_EQ(
      LIBC_NAMESPACE::copy_file_range(source.fd, &in, source.fd, &out, 3, 0),
      ssize_t(-1));
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(in, off_t(0));
  EXPECT_EQ(out, off_t(1));
}
TEST(LlvmLibcExtendedIo, PipeTransferAndDuplication) {
  int a[2], b[2];
  ASSERT_EQ(syscall_impl<long>(SYS_pipe2, a, 0), 0L);
  ASSERT_EQ(syscall_impl<long>(SYS_pipe2, b, 0), 0L);
  char data[] = "sample";
  iovec v{data, 6};
  ASSERT_EQ(LIBC_NAMESPACE::vmsplice(a[1], &v, 1, 0), ssize_t(6));
  ASSERT_EQ(LIBC_NAMESPACE::tee(a[0], b[1], 6, 0), ssize_t(6));
  char first[7] = {}, second[7] = {};
  ASSERT_EQ(syscall_impl<long>(SYS_read, b[0], first, 6), 6L);
  EXPECT_STREQ(first, "sample");
  File file;
  ASSERT_GE(file.fd, 0);
  off_t off = 0;
  ASSERT_EQ(LIBC_NAMESPACE::splice(a[0], nullptr, file.fd, &off, 6, 0),
            ssize_t(6));
  EXPECT_EQ(off, off_t(6));
  ASSERT_EQ(syscall_impl<long>(SYS_pread64, file.fd, second, 6, 0), 6L);
  EXPECT_STREQ(second, "sample");
  EXPECT_EQ(LIBC_NAMESPACE::tee(a[0], b[1], 1, 2), ssize_t(-1));
  EXPECT_EQ(int(libc_errno), EAGAIN);
  for (int fd : a)
    syscall_impl<long>(SYS_close, fd);
  for (int fd : b)
    syscall_impl<long>(SYS_close, fd);
}
TEST(LlvmLibcExtendedIo, AllocationModesAndErrors) {
  File file;
  ASSERT_GE(file.fd, 0);
  ASSERT_EQ(LIBC_NAMESPACE::fallocate(file.fd, 0, 0, 8192), 0);
  EXPECT_EQ(syscall_impl<long>(SYS_lseek, file.fd, 0, 2), 8192L);
  ASSERT_EQ(LIBC_NAMESPACE::fallocate(file.fd, 1, 8192, 8192), 0);
  EXPECT_EQ(syscall_impl<long>(SYS_lseek, file.fd, 0, 2), 8192L);
  ASSERT_EQ(syscall_impl<long>(SYS_pwrite64, file.fd, "data", 4, 0), 4L);
  ASSERT_EQ(LIBC_NAMESPACE::fallocate(file.fd, 3, 0, 4096), 0);
  char bytes[4] = {1, 1, 1, 1};
  ASSERT_EQ(syscall_impl<long>(SYS_pread64, file.fd, bytes, 4, 0), 4L);
  for (char c : bytes)
    EXPECT_EQ(c, char(0));
  EXPECT_EQ(LIBC_NAMESPACE::fallocate(file.fd, 0, -1, 1), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(LIBC_NAMESPACE::fallocate(file.fd, 0, 0, 0), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(LIBC_NAMESPACE::fallocate(file.fd, 0x40000000, 0, 1), -1);
  EXPECT_EQ(int(libc_errno), EOPNOTSUPP);
}
