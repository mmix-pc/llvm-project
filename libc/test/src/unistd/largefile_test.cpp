// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/fcntl_macros.h"
#include "hdr/stdio_macros.h"
#include "hdr/sys_resource_macros.h"
#include "src/fcntl/open64.h"
#include "src/stdio/fclose.h"
#include "src/stdio/fgetpos64.h"
#include "src/stdio/fopen64.h"
#include "src/stdio/fseeko64.h"
#include "src/stdio/fsetpos64.h"
#include "src/stdio/ftello64.h"
#include "src/stdio/remove.h"
#include "src/sys/resource/getrlimit.h"
#include "src/sys/resource/getrlimit64.h"
#include "src/sys/stat/fstat.h"
#include "src/sys/stat/fstat64.h"
#include "src/unistd/close.h"
#include "src/unistd/ftruncate64.h"
#include "src/unistd/lseek64.h"
#include "src/unistd/pread64.h"
#include "src/unistd/pwrite64.h"
#include "test/UnitTest/Test.h"
using namespace LIBC_NAMESPACE;
TEST(LlvmLibcLargeFile, SparseOffsetsAndNativeStatus) {
  const char *path = libc_make_test_file_path("largefile");
  int fd = LIBC_NAMESPACE::open64(path, O_CREAT | O_TRUNC | O_RDWR, 0600);
  ASSERT_GE(fd, 0);
  constexpr off64_t offset = (off64_t(1) << 33) + 37;
  ASSERT_EQ(LIBC_NAMESPACE::pwrite64(fd, "abc", 3, offset), ssize_t(3));
  char bytes[4] = {};
  ASSERT_EQ(LIBC_NAMESPACE::pread64(fd, bytes, 3, offset), ssize_t(3));
  EXPECT_STREQ(bytes, "abc");
  struct stat ordinary{};
  struct stat64 explicit64{};
  ASSERT_EQ(LIBC_NAMESPACE::fstat(fd, &ordinary), 0);
  ASSERT_EQ(LIBC_NAMESPACE::fstat64(fd, &explicit64), 0);
  EXPECT_EQ(explicit64.st_size, offset + 3);
  EXPECT_EQ(explicit64.st_ino, ordinary.st_ino);
  EXPECT_EQ(explicit64.st_mode, ordinary.st_mode);
  EXPECT_EQ(explicit64.st_blocks, ordinary.st_blocks);
  EXPECT_EQ(LIBC_NAMESPACE::lseek64(fd, offset, SEEK_SET), offset);
  EXPECT_EQ(LIBC_NAMESPACE::ftruncate64(fd, offset), 0);
  ASSERT_EQ(LIBC_NAMESPACE::fstat64(fd, &explicit64), 0);
  EXPECT_EQ(explicit64.st_size, offset);
  EXPECT_EQ(LIBC_NAMESPACE::close(fd), 0);
  EXPECT_EQ(LIBC_NAMESPACE::remove(path), 0);
}
TEST(LlvmLibcLargeFile, PositionStateAndLimits) {
  const char *path = libc_make_test_file_path("largefile-position");
  ::FILE *f = LIBC_NAMESPACE::fopen64(path, "w+");
  ASSERT_NE(f, nullptr);
  constexpr off64_t offset = (off64_t(1) << 33) + 19;
  ASSERT_EQ(LIBC_NAMESPACE::fseeko64(f, offset, SEEK_SET), 0);
  EXPECT_EQ(LIBC_NAMESPACE::ftello64(f), offset);
  fpos64_t position{};
  ASSERT_EQ(LIBC_NAMESPACE::fgetpos64(f, &position), 0);
  ASSERT_EQ(LIBC_NAMESPACE::fseeko64(f, 0, SEEK_SET), 0);
  ASSERT_EQ(LIBC_NAMESPACE::fsetpos64(f, &position), 0);
  EXPECT_EQ(LIBC_NAMESPACE::ftello64(f), offset);
  EXPECT_EQ(LIBC_NAMESPACE::fclose(f), 0);
  EXPECT_EQ(LIBC_NAMESPACE::remove(path), 0);
  struct rlimit native{};
  struct rlimit64 wide{};
  ASSERT_EQ(LIBC_NAMESPACE::getrlimit(RLIMIT_NOFILE, &native), 0);
  ASSERT_EQ(LIBC_NAMESPACE::getrlimit64(RLIMIT_NOFILE, &wide), 0);
  EXPECT_EQ(wide.rlim_cur, native.rlim_cur);
  EXPECT_EQ(wide.rlim_max, native.rlim_max);
}
