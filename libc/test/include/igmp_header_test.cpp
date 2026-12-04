//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "igmp_header_test.h"
#include "test/UnitTest/Test.h"

TEST(LlvmLibcIgmpHeaderTest, LayoutConstantsAndWireBytes) {
  EXPECT_EQ(check_igmp_header(), 0);
}
