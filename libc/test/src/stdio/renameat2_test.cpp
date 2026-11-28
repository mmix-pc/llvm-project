// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/fcntl_macros.h"
#include "hdr/stdio_macros.h"
#include "src/__support/libc_errno.h"
#include "src/fcntl/open.h"
#include "src/stdio/renameat2.h"
#include "src/unistd/close.h"
#include "src/unistd/read.h"
#include "src/unistd/unlink.h"
#include "src/unistd/write.h"
#include "test/UnitTest/Test.h"
#include <errno.h>
namespace {
int create(const char *name, char value) {
  int fd = LIBC_NAMESPACE::open(name, O_CREAT | O_TRUNC | O_WRONLY, 0600);
  if (fd < 0)
    return -1;
  auto result = LIBC_NAMESPACE::write(fd, &value, 1);
  int closed = LIBC_NAMESPACE::close(fd);
  return result == 1 && closed == 0 ? 0 : -1;
}
int contents(const char *name) {
  int fd = LIBC_NAMESPACE::open(name, O_RDONLY);
  if (fd < 0)
    return -1;
  unsigned char value = 0;
  auto result = LIBC_NAMESPACE::read(fd, &value, 1);
  int closed = LIBC_NAMESPACE::close(fd);
  return result == 1 && closed == 0 ? value : -1;
}
} // namespace
TEST(LlvmLibcRenameat2Test, AtomicModesAndNonmutatingErrors) {
  const char *a = "testdata/renameat2-a", *b = "testdata/renameat2-b";
  ASSERT_EQ(create(a, 'a'), 0);
  ASSERT_EQ(create(b, 'b'), 0);
  EXPECT_EQ(
      LIBC_NAMESPACE::renameat2(AT_FDCWD, a, AT_FDCWD, b, RENAME_NOREPLACE),
      -1);
  EXPECT_EQ(int(libc_errno), EEXIST);
  EXPECT_EQ(contents(a), int('a'));
  EXPECT_EQ(contents(b), int('b'));
  ASSERT_EQ(
      LIBC_NAMESPACE::renameat2(AT_FDCWD, a, AT_FDCWD, b, RENAME_EXCHANGE), 0);
  EXPECT_EQ(contents(a), int('b'));
  EXPECT_EQ(contents(b), int('a'));
  EXPECT_EQ(LIBC_NAMESPACE::renameat2(AT_FDCWD, a, AT_FDCWD, b,
                                      RENAME_NOREPLACE | RENAME_EXCHANGE),
            -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(contents(a), int('b'));
  EXPECT_EQ(contents(b), int('a'));
  ASSERT_EQ(LIBC_NAMESPACE::renameat2(AT_FDCWD, a, AT_FDCWD, b, 0), 0);
  EXPECT_EQ(contents(a), -1);
  EXPECT_EQ(contents(b), int('b'));
  EXPECT_EQ(LIBC_NAMESPACE::unlink(b), 0);
}
