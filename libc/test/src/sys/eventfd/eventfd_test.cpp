// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/__support/libc_errno.h"
#include "src/sys/eventfd/eventfd.h"
#include "src/sys/eventfd/eventfd_read.h"
#include "src/sys/eventfd/eventfd_write.h"
#include "src/unistd/close.h"
#include "test/UnitTest/Test.h"
#include <errno.h>
#include <sys/eventfd.h>

TEST(LlvmLibcEventfdTest, CounterAndExhaustion) {
  int fd = LIBC_NAMESPACE::eventfd(3, EFD_NONBLOCK);
  ASSERT_GE(fd, 0);
  ASSERT_EQ(LIBC_NAMESPACE::eventfd_write(fd, 7), 0);
  eventfd_t value = 0;
  ASSERT_EQ(LIBC_NAMESPACE::eventfd_read(fd, &value), 0);
  EXPECT_EQ(value, eventfd_t(10));
  EXPECT_EQ(LIBC_NAMESPACE::eventfd_read(fd, &value), -1);
  EXPECT_EQ(int(libc_errno), EAGAIN);
  EXPECT_EQ(LIBC_NAMESPACE::close(fd), 0);
}
TEST(LlvmLibcEventfdTest, Semaphore) {
  int fd = LIBC_NAMESPACE::eventfd(2, EFD_SEMAPHORE | EFD_NONBLOCK);
  ASSERT_GE(fd, 0);
  eventfd_t value = 0;
  for (int i = 0; i < 2; ++i) {
    ASSERT_EQ(LIBC_NAMESPACE::eventfd_read(fd, &value), 0);
    EXPECT_EQ(value, eventfd_t(1));
  }
  EXPECT_EQ(LIBC_NAMESPACE::eventfd_read(fd, &value), -1);
  EXPECT_EQ(int(libc_errno), EAGAIN);
  EXPECT_EQ(LIBC_NAMESPACE::close(fd), 0);
}
TEST(LlvmLibcEventfdTest, InvalidAndBackpressure) {
  EXPECT_EQ(LIBC_NAMESPACE::eventfd(0, -1), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  eventfd_t value = 0;
  EXPECT_EQ(LIBC_NAMESPACE::eventfd_read(-1, &value), -1);
  EXPECT_EQ(int(libc_errno), EBADF);
  EXPECT_EQ(LIBC_NAMESPACE::eventfd_write(-1, 1), -1);
  EXPECT_EQ(int(libc_errno), EBADF);
  int fd = LIBC_NAMESPACE::eventfd(0, EFD_NONBLOCK);
  ASSERT_GE(fd, 0);
  EXPECT_EQ(LIBC_NAMESPACE::eventfd_write(fd, eventfd_t(-1)), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  ASSERT_EQ(LIBC_NAMESPACE::eventfd_write(fd, eventfd_t(-2)), 0);
  EXPECT_EQ(LIBC_NAMESPACE::eventfd_write(fd, 1), -1);
  EXPECT_EQ(int(libc_errno), EAGAIN);
  ASSERT_EQ(LIBC_NAMESPACE::eventfd_read(fd, &value), 0);
  EXPECT_EQ(value, eventfd_t(-2));
  EXPECT_EQ(LIBC_NAMESPACE::close(fd), 0);
}
