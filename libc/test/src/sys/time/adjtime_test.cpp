// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/sys_timex_macros.h"
#include "hdr/time_macros.h"
#include "src/__support/libc_errno.h"
#include "src/sys/time/adjtime.h"
#include "src/time/clock_adjtime.h"
#include "test/UnitTest/Test.h"
#include <errno.h>
#include <limits.h>
static int calls, reply;
static unsigned mode;
static long offset, returned_offset;
namespace LIBC_NAMESPACE_DECL {
int clock_adjtime(clockid_t clock, struct timex *value) {
  ++calls;
  mode = value->modes;
  offset = value->offset;
  if (clock != CLOCK_REALTIME)
    return -1;
  value->offset = returned_offset;
  if (reply < 0)
    libc_errno = EPERM;
  return reply;
}
} // namespace LIBC_NAMESPACE_DECL
TEST(LlvmLibcAdjtimeTest, SignedUnitsAndQuery) {
  struct timeval input{1, -1500000}, old{71, 72};
  returned_offset = -1500001;
  reply = TIME_ERROR;
  calls = 0;
  ASSERT_EQ(LIBC_NAMESPACE::adjtime(&input, &old), 0);
  EXPECT_EQ(calls, 1);
  EXPECT_EQ(mode, unsigned(ADJ_OFFSET_SINGLESHOT));
  EXPECT_EQ(offset, -500000L);
  EXPECT_EQ(old.tv_sec, time_t(-1));
  EXPECT_EQ(old.tv_usec, suseconds_t(-500001));
  EXPECT_EQ(input.tv_sec, time_t(1));
  EXPECT_EQ(input.tv_usec, suseconds_t(-1500000));
  returned_offset = LONG_MIN;
  ASSERT_EQ(LIBC_NAMESPACE::adjtime(nullptr, &old), 0);
  EXPECT_EQ(mode, unsigned(ADJ_OFFSET_SS_READ));
  EXPECT_EQ(old.tv_sec, time_t(LONG_MIN / 1000000L));
  EXPECT_EQ(old.tv_usec, suseconds_t(LONG_MIN % 1000000L));
  EXPECT_EQ(LIBC_NAMESPACE::adjtime(nullptr, nullptr), 0);
}
TEST(LlvmLibcAdjtimeTest, OverflowAndFailurePreserveOutput) {
  struct timeval bad{LONG_MAX, 1000000}, old{71, 72};
  calls = 0;
  reply = 0;
  EXPECT_EQ(LIBC_NAMESPACE::adjtime(&bad, &old), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(calls, 0);
  EXPECT_EQ(old.tv_sec, time_t(71));
  EXPECT_EQ(old.tv_usec, suseconds_t(72));
  bad = {2146, 0};
  EXPECT_EQ(LIBC_NAMESPACE::adjtime(&bad, &old), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(calls, 0);
  bad = {1, 0};
  reply = -1;
  EXPECT_EQ(LIBC_NAMESPACE::adjtime(&bad, &old), -1);
  EXPECT_EQ(int(libc_errno), EPERM);
  EXPECT_EQ(calls, 1);
  EXPECT_EQ(old.tv_sec, time_t(71));
  EXPECT_EQ(old.tv_usec, suseconds_t(72));
}
