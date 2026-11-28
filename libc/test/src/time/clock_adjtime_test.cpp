// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/sys_timex_macros.h"
#include "hdr/time_macros.h"
#include "src/__support/libc_errno.h"
#include "src/time/clock_adjtime.h"
#include "test/UnitTest/Test.h"
#include <errno.h>
TEST(LlvmLibcClockAdjtimeTest, QueryAndInvalidClockDoNotAdjustHost) {
  struct timex state{};
  int result = LIBC_NAMESPACE::clock_adjtime(CLOCK_REALTIME, &state);
  ASSERT_GE(result, 0);
  EXPECT_LE(result, TIME_ERROR);
  EXPECT_GT(state.tick, 0L);
  state.offset = 123;
  state.freq = 456;
  EXPECT_EQ(LIBC_NAMESPACE::clock_adjtime(clockid_t(12345), &state), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(state.offset, 123L);
  EXPECT_EQ(state.freq, 456L);
}
