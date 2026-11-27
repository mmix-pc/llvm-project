// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/sys/stat/statx.h"
#include "hdr/fcntl_macros.h"
#include "src/__support/libc_errno.h"
#include "src/fcntl/open.h"
#include "src/unistd/close.h"
#include "src/unistd/unlink.h"
#include "src/unistd/write.h"
#include "test/UnitTest/Test.h"

TEST(LlvmLibcStatxTest, DescriptorAndErrors) {
  const char *path = libc_make_test_file_path("statx.test");
  int fd = LIBC_NAMESPACE::open(path, O_CREAT | O_EXCL | O_RDWR, 0600);
  ASSERT_GE(fd, 0);
  ASSERT_EQ(LIBC_NAMESPACE::write(fd, "hello", 5), ssize_t(5));
  struct statx by_path = {}, by_fd = {};
  libc_errno = EDOM;
  ASSERT_EQ(LIBC_NAMESPACE::statx(AT_FDCWD, path, 0, STATX_BASIC_STATS,
                                &by_path), 0);
  EXPECT_EQ(int(libc_errno), EDOM);
  ASSERT_EQ(by_path.stx_mask & STATX_SIZE, unsigned(STATX_SIZE));
  EXPECT_EQ(by_path.stx_size, decltype(by_path.stx_size)(5));
  ASSERT_EQ(LIBC_NAMESPACE::unlink(path), 0);
  ASSERT_EQ(LIBC_NAMESPACE::statx(fd, "", AT_EMPTY_PATH, STATX_BASIC_STATS,
                                &by_fd), 0);
  EXPECT_EQ(by_fd.stx_ino, by_path.stx_ino);
  EXPECT_EQ(by_fd.stx_size, by_path.stx_size);
  EXPECT_EQ(LIBC_NAMESPACE::statx(AT_FDCWD, path, 0, STATX_TYPE, &by_fd), -1);
  EXPECT_EQ(int(libc_errno), ENOENT);
  EXPECT_EQ(LIBC_NAMESPACE::statx(-1, "", AT_EMPTY_PATH, STATX_TYPE, &by_fd), -1);
  EXPECT_EQ(int(libc_errno), EBADF);
  EXPECT_EQ(LIBC_NAMESPACE::statx(fd, "", AT_EMPTY_PATH,
                                STATX__RESERVED, &by_fd), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(LIBC_NAMESPACE::statx(fd, "", AT_EMPTY_PATH | AT_STATX_FORCE_SYNC | AT_STATX_DONT_SYNC,
                                STATX_TYPE, &by_fd), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  ASSERT_EQ(LIBC_NAMESPACE::close(fd), 0);
}
