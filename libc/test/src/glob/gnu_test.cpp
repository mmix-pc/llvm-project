//===-- GNU glob callbacks and home expansion -----------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#include "hdr/errno_macros.h"
#include "hdr/glob_macros.h"
#include "hdr/sys_stat_macros.h"
#include "hdr/types/struct_dirent.h"
#include "hdr/types/struct_stat.h"
#include "src/__support/libc_errno.h"
#include "src/glob/glob.h"
#include "src/glob/globfree.h"
#include "src/pwd/lookup.h"
#include "src/stdlib/setenv.h"
#include "src/string/strcmp.h"
#include "test/UnitTest/Test.h"

namespace {
int position, opens, closes, stats, lstats;
bool fail_read;
void *open_dir(const char *path) {
  ++opens;
  if (LIBC_NAMESPACE::strcmp(path, "virtual/") != 0) {
    LIBC_NAMESPACE::libc_errno = ENOENT;
    return nullptr;
  }
  position = 0;
  return &position;
}
struct dirent *read_dir(void *) {
  static struct dirent entry;
  if (position++ == 0) {
    entry.d_name[0] = 'a';
    entry.d_name[1] = '\0';
    return &entry;
  }
  if (fail_read)
    LIBC_NAMESPACE::libc_errno = EIO;
  return nullptr;
}
void close_dir(void *) { ++closes; }
int get_stat(const char *, struct stat *out) {
  ++stats;
  *out = {};
  out->st_mode = S_IFDIR | 0700;
  return 0;
}
int get_lstat(const char *path, struct stat *out) {
  ++lstats;
  return get_stat(path, out);
}
struct Result {
  glob_t value = {};
  ~Result() { LIBC_NAMESPACE::globfree(&value); }
};
} // namespace

TEST(LlvmLibcGnuGlob, AlternateFilesystemAndReadErrors) {
  for (int fail = 0; fail != 2; ++fail) {
    Result r;
    r.value.gl_opendir = open_dir;
    r.value.gl_readdir = read_dir;
    r.value.gl_closedir = close_dir;
    r.value.gl_stat = get_stat;
    r.value.gl_lstat = get_lstat;
    opens = closes = stats = lstats = 0;
    fail_read = fail;
    EXPECT_EQ(LIBC_NAMESPACE::glob("virtual/*",
                                   GLOB_ALTDIRFUNC | GLOB_MARK | GLOB_ERR,
                                   nullptr, &r.value),
              fail ? GLOB_ABORTED : 0);
    EXPECT_EQ(opens, 1);
    EXPECT_EQ(closes, 1);
    EXPECT_GT(stats, 0);
    EXPECT_GT(lstats, 0);
    ASSERT_EQ(r.value.gl_pathc, size_t(1));
    EXPECT_STREQ(r.value.gl_pathv[0], "virtual/a/");
  }
}

TEST(LlvmLibcGnuGlob, HomeIsLiteralAndNamedLookup) {
  ASSERT_EQ(LIBC_NAMESPACE::setenv("HOME", "testdata/star*", 1), 0);
  Result r;
  ASSERT_EQ(LIBC_NAMESPACE::glob("~", GLOB_TILDE, nullptr, &r.value), 0);
  EXPECT_STREQ(r.value.gl_pathv[0], "testdata/star*");
  EXPECT_EQ(r.value.gl_flags & GLOB_MAGCHAR, 0);
  Result suffix;
  ASSERT_EQ(LIBC_NAMESPACE::glob("~/missing", GLOB_TILDE | GLOB_NOCHECK,
                                 nullptr, &suffix.value),
            0);
  EXPECT_STREQ(suffix.value.gl_pathv[0], "testdata/star*/missing");
  LIBC_NAMESPACE::pwd::TESTONLY_set_lookup_path("testdata/passwd");
  Result named;
  EXPECT_EQ(LIBC_NAMESPACE::glob("~globuser/leaf", GLOB_TILDE_CHECK, nullptr,
                                 &named.value),
            0);
  if (named.value.gl_pathc)
    EXPECT_STREQ(named.value.gl_pathv[0], "testdata/sub/leaf");
  Result unknown;
  EXPECT_EQ(LIBC_NAMESPACE::glob("~no_such_user",
                                 GLOB_TILDE_CHECK | GLOB_NOCHECK, nullptr,
                                 &unknown.value),
            GLOB_NOMATCH);
  LIBC_NAMESPACE::pwd::TESTONLY_set_lookup_path(nullptr);
}
