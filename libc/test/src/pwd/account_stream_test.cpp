// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/errno_macros.h"
#include "hdr/stdio_macros.h"
#include "src/__support/File/file.h"
#include "src/__support/libc_errno.h"
#include "src/pwd/fgetpwent.h"
#include "src/pwd/fgetpwent_r.h"
#include "src/pwd/putpwent.h"
#include "src/shadow/fgetspent.h"
#include "src/shadow/fgetspent_r.h"
#include "src/shadow/putspent.h"
#include "src/stdio/remove.h"
#include "test/UnitTest/Test.h"
using namespace LIBC_NAMESPACE;
struct OwnedFile {
  const char *path = libc_make_test_file_path("account-stream");
  File *file = nullptr;
  OwnedFile() {
    auto opened = openfile(path, "w+");
    if (opened)
      file = opened.value();
  }
  ~OwnedFile() {
    if (file)
      file->close();
    LIBC_NAMESPACE::remove(path);
  }
  ::FILE *stream() { return reinterpret_cast<::FILE *>(file); }
};
TEST(LlvmLibcAccountStream, PasswdRecordsRetryAndEof) {
  OwnedFile f;
  ASSERT_NE(f.file, nullptr);
  const char rows[] = "# "
                      "comment\n\nbad\nnul:x:1:2:a\0b:/a:/b\nfirst:x:7:8:User:/"
                      "home:/bin/sh\nlast::9:10::/:";
  ASSERT_EQ(f.file->write(rows, sizeof(rows) - 1).value, sizeof(rows) - 1);
  ASSERT_TRUE(bool(f.file->seek(0, SEEK_SET)));
  passwd entry{}, *result = nullptr;
  char buffer[1024];
  entry.pw_uid = 99;
  libc_errno = EDOM;
  EXPECT_EQ(LIBC_NAMESPACE::fgetpwent_r(f.stream(), &entry, buffer, 1, &result),
            ERANGE);
  EXPECT_EQ(result, nullptr);
  EXPECT_EQ(entry.pw_uid, uid_t(99));
  EXPECT_EQ(int(libc_errno), EDOM);
  ASSERT_EQ(LIBC_NAMESPACE::fgetpwent_r(f.stream(), &entry, buffer,
                                        sizeof(buffer), &result),
            0);
  EXPECT_EQ(result, &entry);
  EXPECT_STREQ(entry.pw_name, "first");
  EXPECT_EQ(entry.pw_uid, uid_t(7));
  EXPECT_STREQ(entry.pw_shell, "/bin/sh");
  auto *borrowed = LIBC_NAMESPACE::fgetpwent(f.stream());
  ASSERT_NE(borrowed, nullptr);
  EXPECT_STREQ(borrowed->pw_name, "last");
  EXPECT_EQ(borrowed->pw_gid, gid_t(10));
  EXPECT_EQ(LIBC_NAMESPACE::fgetpwent_r(f.stream(), &entry, buffer,
                                        sizeof(buffer), &result),
            ENOENT);
  EXPECT_EQ(result, nullptr);
  EXPECT_EQ(int(libc_errno), EDOM);
  EXPECT_EQ(LIBC_NAMESPACE::fgetpwent(f.stream()), nullptr);
  EXPECT_EQ(int(libc_errno), EDOM);
  ASSERT_TRUE(bool(f.file->seek(0, SEEK_SET)));
  EXPECT_NE(LIBC_NAMESPACE::fgetpwent(f.stream()), nullptr);
}
TEST(LlvmLibcAccountStream, ShadowRecordsAndBorrowedStorage) {
  OwnedFile f;
  ASSERT_NE(f.file, nullptr);
  const char rows[] = "bad\nwrong:x:-2::::::\nfirst:!:0:1:90:7:::\nlast:*::::::"
                      ":18446744073709551614";
  ASSERT_EQ(f.file->write(rows, sizeof(rows) - 1).value, sizeof(rows) - 1);
  ASSERT_TRUE(bool(f.file->seek(0, SEEK_SET)));
  spwd entry{}, *result = nullptr;
  char buffer[512];
  libc_errno = EDOM;
  EXPECT_EQ(LIBC_NAMESPACE::fgetspent_r(f.stream(), &entry, buffer, 2, &result),
            ERANGE);
  EXPECT_EQ(result, nullptr);
  ASSERT_EQ(LIBC_NAMESPACE::fgetspent_r(f.stream(), &entry, buffer,
                                        sizeof(buffer), &result),
            0);
  EXPECT_EQ(result, &entry);
  EXPECT_STREQ(entry.sp_namp, "first");
  EXPECT_EQ(entry.sp_lstchg, 0L);
  EXPECT_EQ(entry.sp_inact, -1L);
  EXPECT_EQ(entry.sp_flag, ~0UL);
  auto *borrowed = LIBC_NAMESPACE::fgetspent(f.stream());
  ASSERT_NE(borrowed, nullptr);
  EXPECT_STREQ(borrowed->sp_namp, "last");
  EXPECT_EQ(borrowed->sp_flag, ~0UL - 1);
  EXPECT_EQ(borrowed->sp_max, -1L);
  EXPECT_EQ(LIBC_NAMESPACE::fgetspent_r(f.stream(), &entry, buffer,
                                        sizeof(buffer), &result),
            ENOENT);
  EXPECT_EQ(result, nullptr);
  EXPECT_EQ(int(libc_errno), EDOM);
}
TEST(LlvmLibcAccountStream, SerializedBytesAndRoundTrips) {
  OwnedFile f;
  ASSERT_NE(f.file, nullptr);
  char name[] = "alice", password[] = "!", gecos[] = "A:B\nC", dir[] = "/home",
       shell[] = "/bin/sh";
  passwd p{name, password, 7, 8, gecos, dir, shell};
  ASSERT_EQ(LIBC_NAMESPACE::putpwent(&p, f.stream()), 0);
  spwd sp{name, password, 0, 1, 90, 7, -1, -1, ~0UL};
  ASSERT_EQ(LIBC_NAMESPACE::putspent(&sp, f.stream()), 0);
  ASSERT_TRUE(bool(f.file->seek(0, SEEK_SET)));
  char bytes[256] = {};
  constexpr char expected[] =
      "alice:!:7:8:A B C:/home:/bin/sh\nalice:!:0:1:90:7:::\n";
  ASSERT_EQ(f.file->read(bytes, sizeof(bytes) - 1).value, sizeof(expected) - 1);
  EXPECT_STREQ(bytes, expected);
  ASSERT_TRUE(bool(f.file->seek(0, SEEK_SET)));
  auto *pwd = LIBC_NAMESPACE::fgetpwent(f.stream());
  ASSERT_NE(pwd, nullptr);
  EXPECT_STREQ(pwd->pw_gecos, "A B C");
  EXPECT_EQ(pwd->pw_uid, uid_t(7));
  auto *shadow = LIBC_NAMESPACE::fgetspent(f.stream());
  ASSERT_NE(shadow, nullptr);
  EXPECT_EQ(shadow->sp_warn, 7L);
  EXPECT_EQ(shadow->sp_flag, ~0UL);
  off_t before = f.file->tell().value();
  char bad[] = "bad:name";
  p.pw_name = bad;
  EXPECT_EQ(LIBC_NAMESPACE::putpwent(&p, f.stream()), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(f.file->tell().value(), before);
  sp.sp_pwdp = bad;
  EXPECT_EQ(LIBC_NAMESPACE::putspent(&sp, f.stream()), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(f.file->tell().value(), before);
}
TEST(LlvmLibcAccountStream, NullableMarkerAndLongRecord) {
  OwnedFile f;
  ASSERT_NE(f.file, nullptr);
  char marker[] = "+remote";
  passwd p{marker, nullptr, 123, 456, nullptr, nullptr, nullptr};
  ASSERT_EQ(LIBC_NAMESPACE::putpwent(&p, f.stream()), 0);
  ASSERT_TRUE(bool(f.file->seek(0, SEEK_SET)));
  char bytes[64] = {};
  ASSERT_EQ(f.file->read(bytes, sizeof(bytes) - 1).value, size_t(14));
  EXPECT_STREQ(bytes, "+remote::::::\n");
  ASSERT_TRUE(bool(f.file->seek(0, SEEK_SET)));
  char name[301];
  for (unsigned i = 0; i < 300; ++i)
    name[i] = 'n';
  name[300] = 0;
  p.pw_name = name;
  p.pw_uid = 42;
  p.pw_gid = 43;
  ASSERT_EQ(LIBC_NAMESPACE::putpwent(&p, f.stream()), 0);
  ASSERT_TRUE(bool(f.file->seek(0, SEEK_SET)));
  passwd entry{}, *result = nullptr;
  char buffer[512];
  ASSERT_EQ(LIBC_NAMESPACE::fgetpwent_r(f.stream(), &entry, buffer,
                                        sizeof(buffer), &result),
            0);
  EXPECT_STREQ(entry.pw_name, name);
  EXPECT_EQ(entry.pw_uid, uid_t(42));
  EXPECT_EQ(LIBC_NAMESPACE::fgetpwent_r(nullptr, &entry, buffer, sizeof(buffer),
                                        &result),
            EINVAL);
  EXPECT_EQ(result, nullptr);
  EXPECT_EQ(LIBC_NAMESPACE::putspent(nullptr, f.stream()), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
}
