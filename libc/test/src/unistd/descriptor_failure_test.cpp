// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/__support/libc_errno.h"
#include "src/sys/resource/getrlimit.h"
#include "src/unistd/closefrom.h"
#include "src/unistd/getdtablesize.h"
#include "test/UnitTest/Test.h"
#include <errno.h>
#include <limits.h>
static bool fail;
static rlim_t limit_value;
namespace LIBC_NAMESPACE_DECL {
int getrlimit(int, struct rlimit *limit) {
  if (fail) {
    libc_errno = EPERM;
    return -1;
  }
  limit->rlim_cur = limit_value;
  return 0;
}
int close_range(unsigned int, unsigned int, int) {
  libc_errno = ENOSYS;
  return -1;
}
} // namespace LIBC_NAMESPACE_DECL
TEST(LlvmLibcDescriptorFailure, LimitErrorAndOverflow) {
  fail = true;
  EXPECT_EQ(LIBC_NAMESPACE::getdtablesize(), -1);
  EXPECT_EQ(int(libc_errno), EPERM);
  fail = false;
  limit_value = static_cast<rlim_t>(INT_MAX) + 1;
  EXPECT_EQ(LIBC_NAMESPACE::getdtablesize(), -1);
  EXPECT_EQ(int(libc_errno), EOVERFLOW);
  limit_value = 37;
  EXPECT_EQ(LIBC_NAMESPACE::getdtablesize(), 37);
}
TEST(LlvmLibcDescriptorFailure, ClosefromCannotReturnFailure) {
  EXPECT_DEATH([] { LIBC_NAMESPACE::closefrom(10); }, WITH_SIGNAL(-1));
}
