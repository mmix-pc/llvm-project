//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "protocol_headers_test.h"
#include "test/UnitTest/Test.h"

TEST(LlvmLibcProtocolHeadersTest, LayoutNamesAndWireBytes) {
  EXPECT_EQ(check_protocol_headers(), 0);
}
