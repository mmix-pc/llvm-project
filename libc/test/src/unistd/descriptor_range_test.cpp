// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/fcntl_macros.h"
#include "hdr/sys_resource_macros.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/libc_errno.h"
#include "src/sys/resource/getrlimit.h"
#include "src/unistd/close_range.h"
#include "src/unistd/closefrom.h"
#include "src/unistd/getdtablesize.h"
#include "test/UnitTest/Test.h"
#include <errno.h>
#include <sys/syscall.h>
using LIBC_NAMESPACE::syscall_impl;
TEST(LlvmLibcDescriptorRange, FlagsAndEndpoints) {
  int fd = static_cast<int>(
      syscall_impl<long>(SYS_openat, AT_FDCWD, "/dev/null", O_RDONLY, 0));
  ASSERT_GE(fd, 0);
  EXPECT_EQ(LIBC_NAMESPACE::close_range(fd + 1, fd, 0), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(LIBC_NAMESPACE::close_range(fd, fd, 1), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  ASSERT_EQ(LIBC_NAMESPACE::close_range(fd, fd, 4), 0);
  EXPECT_EQ(syscall_impl<long>(SYS_fcntl, fd, F_GETFD), long(FD_CLOEXEC));
  ASSERT_EQ(LIBC_NAMESPACE::close_range(fd, fd, 0), 0);
  EXPECT_EQ(syscall_impl<long>(SYS_fcntl, fd, F_GETFD), long(-EBADF));
  EXPECT_EQ(LIBC_NAMESPACE::close_range(~0U, ~0U, 0), 0);
}
TEST(LlvmLibcDescriptorRange, LimitAndHighClosefrom) {
  struct rlimit limit;
  ASSERT_EQ(LIBC_NAMESPACE::getrlimit(RLIMIT_NOFILE, &limit), 0);
  EXPECT_EQ(LIBC_NAMESPACE::getdtablesize(), static_cast<int>(limit.rlim_cur));
  int fd = static_cast<int>(
      syscall_impl<long>(SYS_openat, AT_FDCWD, "/dev/null", O_RDONLY, 0));
  ASSERT_GE(fd, 0);
  int high = static_cast<int>(syscall_impl<long>(SYS_fcntl, fd, F_DUPFD, 100));
  ASSERT_GE(high, 100);
  LIBC_NAMESPACE::closefrom(high);
  EXPECT_EQ(syscall_impl<long>(SYS_fcntl, high, F_GETFD), long(-EBADF));
  EXPECT_GE(syscall_impl<long>(SYS_fcntl, fd, F_GETFD), 0L);
  syscall_impl<long>(SYS_close, fd);
}
