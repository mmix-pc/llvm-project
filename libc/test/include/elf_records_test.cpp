//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "elf_records_test.h"
#include "test/UnitTest/Test.h"

TEST(LlvmLibcElfRecordsTest, LayoutAndMacroSemantics) {
  EXPECT_EQ(check_elf_records(), 0);
}
