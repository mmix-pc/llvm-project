// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/sys_resource_macros.h"
#include "src/__support/libc_errno.h"
#include "src/sys/resource/getrlimit.h"
#include "src/sys/resource/prlimit.h"
#include "test/UnitTest/Test.h"
#include <errno.h>
TEST(LlvmLibcPrlimitTest, QueryAndOptionalPointers) {
  struct rlimit expected{}, actual{}, old{};
  ASSERT_EQ(LIBC_NAMESPACE::getrlimit(RLIMIT_NOFILE, &expected), 0);
  libc_errno = 77;
  ASSERT_EQ(LIBC_NAMESPACE::prlimit(0, RLIMIT_NOFILE, nullptr, &actual), 0);
  EXPECT_EQ(actual.rlim_cur, expected.rlim_cur);
  EXPECT_EQ(actual.rlim_max, expected.rlim_max);
  EXPECT_EQ(int(libc_errno), 77);
  ASSERT_EQ(LIBC_NAMESPACE::prlimit(0, RLIMIT_NOFILE, &actual, &old), 0);
  EXPECT_EQ(old.rlim_cur, expected.rlim_cur);
  EXPECT_EQ(old.rlim_max, expected.rlim_max);
  EXPECT_EQ(LIBC_NAMESPACE::prlimit(0, RLIMIT_NOFILE, nullptr, nullptr), 0);
}
TEST(LlvmLibcPrlimitTest, InvalidRangeDoesNotChangeLimit) {
  struct rlimit before{}, after{}, invalid{2, 1};
  ASSERT_EQ(LIBC_NAMESPACE::prlimit(0, RLIMIT_NOFILE, nullptr, &before), 0);
  EXPECT_EQ(LIBC_NAMESPACE::prlimit(0, RLIMIT_NOFILE, &invalid, nullptr), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  ASSERT_EQ(LIBC_NAMESPACE::prlimit(0, RLIMIT_NOFILE, nullptr, &after), 0);
  EXPECT_EQ(before.rlim_cur, after.rlim_cur);
  EXPECT_EQ(before.rlim_max, after.rlim_max);
  EXPECT_EQ(LIBC_NAMESPACE::prlimit(0, -1, nullptr, nullptr), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
}
