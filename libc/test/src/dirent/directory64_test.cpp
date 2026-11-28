// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/errno_macros.h"
#include "hdr/fcntl_macros.h"
#include "hdr/func/free.h"
#include "src/__support/libc_errno.h"
#include "src/dirent/alphasort64.h"
#include "src/dirent/closedir.h"
#include "src/dirent/getdents64.h"
#include "src/dirent/opendir.h"
#include "src/dirent/readdir64.h"
#include "src/dirent/scandir.h"
#include "src/dirent/scandir64.h"
#include "src/fcntl/open.h"
#include "src/unistd/close.h"
#include "test/UnitTest/Test.h"
#include <stddef.h>
static_assert(__is_same(decltype(&LIBC_NAMESPACE::scandir),
                        decltype(&LIBC_NAMESPACE::scandir64)),
              "native callback type identity");
TEST(LlvmLibcDirectory64, BulkRecordsAndErrors) {
  int fd = LIBC_NAMESPACE::open("testdata/positions", O_RDONLY | O_DIRECTORY);
  ASSERT_GE(fd, 0);
  alignas(struct dirent64) unsigned char buffer[512];
  for (auto &byte : buffer)
    byte = 0xa5;
  EXPECT_EQ(LIBC_NAMESPACE::getdents64(fd, buffer, 8), ssize_t(-1));
  EXPECT_EQ(int(libc_errno), EINVAL);
  for (auto byte : buffer)
    EXPECT_EQ(byte, static_cast<unsigned char>(0xa5));
  unsigned count = 0, long_names = 0, calls = 0;
  for (;;) {
    libc_errno = EDOM;
    ssize_t bytes = LIBC_NAMESPACE::getdents64(fd, buffer, sizeof(buffer));
    ASSERT_GE(bytes, ssize_t(0));
    if (!bytes) {
      EXPECT_EQ(int(libc_errno), EDOM);
      break;
    }
    ++calls;
    size_t pos = 0;
    while (pos < size_t(bytes)) {
      auto *entry = reinterpret_cast<struct dirent64 *>(buffer + pos);
      ASSERT_GE(entry->d_reclen, static_cast<unsigned short>(20));
      ASSERT_LE(size_t(entry->d_reclen), size_t(bytes) - pos);
      size_t length = 0;
      while (length < size_t(entry->d_reclen) - 19 && entry->d_name[length])
        ++length;
      ASSERT_LT(length, size_t(entry->d_reclen) - 19);
      long_names += length == 255;
      pos += entry->d_reclen;
      ++count;
    }
  }
  EXPECT_GE(count, 163U);
  EXPECT_EQ(long_names, 1U);
  EXPECT_GT(calls, 1U);
  EXPECT_EQ(LIBC_NAMESPACE::close(fd), 0);
  EXPECT_EQ(LIBC_NAMESPACE::getdents64(-1, buffer, sizeof(buffer)),
            ssize_t(-1));
  EXPECT_EQ(int(libc_errno), EBADF);
}
static int file_filter(const struct dirent64 *entry) {
  return entry->d_name[0] == 'f';
}
TEST(LlvmLibcDirectory64, BorrowedStreamAndOwnedScan) {
  DIR *dir = LIBC_NAMESPACE::opendir("testdata");
  ASSERT_NE(dir, nullptr);
  unsigned count = 0;
  while (LIBC_NAMESPACE::readdir64(dir))
    ++count;
  EXPECT_GE(count, 6U);
  EXPECT_EQ(LIBC_NAMESPACE::closedir(dir), 0);
  struct dirent64 **list = nullptr;
  int n = LIBC_NAMESPACE::scandir64("testdata", &list, file_filter,
                                    LIBC_NAMESPACE::alphasort64);
  ASSERT_GE(n, 2);
  ASSERT_NE(list, nullptr);
  for (int i = 0; i < n; ++i) {
    EXPECT_EQ(list[i]->d_name[0], 'f');
    ::free(list[i]);
  }
  ::free(list);
}
