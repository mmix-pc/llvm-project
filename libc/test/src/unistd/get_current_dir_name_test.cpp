// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/fcntl_macros.h"
#include "hdr/func/free.h"
#include "src/__support/libc_errno.h"
#include "src/stdlib/getenv.h"
#include "src/sys/stat/fstatat.h"
#include "src/unistd/get_current_dir_name.h"
#include "src/unistd/getcwd.h"
#include "test/UnitTest/Test.h"
#include <errno.h>
static const char *pwd;
static int cwd_error = ENAMETOOLONG;
namespace LIBC_NAMESPACE_DECL {
char *getenv(const char *) { return const_cast<char *>(pwd); }
char *getcwd(char *, size_t) {
  libc_errno = cwd_error;
  return nullptr;
}
} // namespace LIBC_NAMESPACE_DECL
TEST(LlvmLibcCurrentDirTest, LogicalPathIsOwned) {
  pwd = ".";
  char *a = LIBC_NAMESPACE::get_current_dir_name();
  char *b = LIBC_NAMESPACE::get_current_dir_name();
  ASSERT_NE(a, nullptr);
  ASSERT_NE(b, nullptr);
  EXPECT_NE(a, b);
  EXPECT_STREQ(a, ".");
  a[0] = 'x';
  EXPECT_STREQ(b, ".");
  ::free(a);
  ::free(b);
}
TEST(LlvmLibcCurrentDirTest, PhysicalWalkAndStaleEnvironment) {
  const char *values[] = {nullptr, "/does-not-exist"};
  for (const char *value : values) {
    pwd = value;
    cwd_error = ENAMETOOLONG;
    char *path = LIBC_NAMESPACE::get_current_dir_name();
    ASSERT_NE(path, nullptr);
    EXPECT_EQ(path[0], '/');
    struct stat a, b;
    ASSERT_EQ(LIBC_NAMESPACE::fstatat(AT_FDCWD, ".", &a, 0), 0);
    ASSERT_EQ(LIBC_NAMESPACE::fstatat(AT_FDCWD, path, &b, 0), 0);
    EXPECT_EQ(a.st_ino, b.st_ino);
    EXPECT_EQ(a.st_dev, b.st_dev);
    ::free(path);
  }
}
TEST(LlvmLibcCurrentDirTest, PreserveGetcwdFailure) {
  pwd = nullptr;
  cwd_error = ENOENT;
  EXPECT_EQ(LIBC_NAMESPACE::get_current_dir_name(), nullptr);
  EXPECT_EQ(int(libc_errno), ENOENT);
  cwd_error = ENOMEM;
  EXPECT_EQ(LIBC_NAMESPACE::get_current_dir_name(), nullptr);
  EXPECT_EQ(int(libc_errno), ENOMEM);
}
