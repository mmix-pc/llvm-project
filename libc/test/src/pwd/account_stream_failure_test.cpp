// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/func/malloc.h"
#include "hdr/func/realloc.h"
#include "src/__support/File/account_database.h"
#include "test/UnitTest/Test.h"
using namespace LIBC_NAMESPACE;
static bool fail_allocate;
static void *account_malloc(size_t n) {
  return fail_allocate ? nullptr : ::malloc(n);
}
static void *account_realloc(void *p, size_t n) {
  return fail_allocate ? nullptr : ::realloc(p, n);
}
#define malloc account_malloc
#define realloc account_realloc
#include "src/__support/File/account_output.h"
#include "src/__support/File/account_stream.h"
#undef realloc
#undef malloc
namespace {
class FakeFile : public File {
  static FileIOResult read(File *f, void *p, size_t n) {
    auto *s = static_cast<FakeFile *>(f);
    if (s->read_error)
      return {0, EIO};
    size_t count = 0;
    while (count < n && s->data[s->position])
      static_cast<char *>(p)[count++] = s->data[s->position++];
    return count;
  }
  static FileIOResult write(File *f, const void *, size_t n) {
    auto *s = static_cast<FakeFile *>(f);
    ++s->writes;
    return s->write_error ? FileIOResult{n ? 1UL : 0UL, EIO} : FileIOResult{n};
  }
  static ErrorOr<off_t> seek(File *f, off_t off, int whence) {
    auto *s = static_cast<FakeFile *>(f);
    if (!s->seekable)
      return Error(ESPIPE);
    if (whence == SEEK_SET)
      s->position = off;
    return off_t(s->position);
  }
  static int close(File *f) {
    ++static_cast<FakeFile *>(f)->closes;
    return 0;
  }

public:
  const char *data = "abc\n";
  size_t position = 0;
  unsigned writes = 0, closes = 0;
  bool read_error = false, write_error = false, seekable = true;
  FakeFile()
      : File(write, read, seek, close, nullptr, 0, _IONBF, false,
             File::mode_flags("w+")) {}
};
struct Entry {
  char *name;
};
int parse(char *p, size_t, size_t, Entry *e) {
  e->name = p;
  return 0;
}
} // namespace
TEST(LlvmLibcAccountFailure, AllocationAndSeekableRetry) {
  FakeFile f;
  char longline[200];
  for (unsigned i = 0; i < 198; ++i)
    longline[i] = 'a';
  longline[198] = '\n';
  longline[199] = 0;
  f.data = longline;
  Entry entry{}, *result = nullptr;
  char buffer[256];
  fail_allocate = true;
  libc_errno = EDOM;
  EXPECT_EQ(internal::read_account_stream(
                &f, &entry, buffer, sizeof(buffer), &result,
                static_cast<internal::AccountBuffer<Entry> *>(nullptr), parse),
            ENOMEM);
  fail_allocate = false;
  EXPECT_EQ(result, nullptr);
  EXPECT_EQ(f.position, size_t(0));
  EXPECT_EQ(int(libc_errno), EDOM);
  EXPECT_EQ(f.closes, 0U);
  ASSERT_EQ(internal::read_account_stream(
                &f, &entry, buffer, sizeof(buffer), &result,
                static_cast<internal::AccountBuffer<Entry> *>(nullptr), parse),
            0);
  EXPECT_EQ(result, &entry);
  EXPECT_EQ(entry.name, buffer);
  FakeFile shortfile;
  internal::AccountBuffer<Entry> storage;
  fail_allocate = true;
  EXPECT_EQ(internal::read_account_stream(&shortfile, &entry, nullptr, 0,
                                          &result, &storage, parse),
            ENOMEM);
  fail_allocate = false;
  EXPECT_EQ(result, nullptr);
  EXPECT_EQ(storage.buffer, nullptr);
  EXPECT_EQ(storage.size, size_t(0));
  EXPECT_EQ(shortfile.position, size_t(0));
}
TEST(LlvmLibcAccountFailure, ReadErrorAndNonseekableConsumption) {
  FakeFile f;
  f.read_error = true;
  Entry entry{}, *result = &entry;
  char buffer[20];
  libc_errno = EDOM;
  EXPECT_EQ(internal::read_account_stream(
                &f, &entry, buffer, sizeof(buffer), &result,
                static_cast<internal::AccountBuffer<Entry> *>(nullptr), parse),
            EIO);
  EXPECT_EQ(result, nullptr);
  EXPECT_EQ(int(libc_errno), EDOM);
  EXPECT_EQ(f.closes, 0U);
  FakeFile pipe;
  pipe.seekable = false;
  EXPECT_EQ(internal::read_account_stream(
                &pipe, &entry, buffer, 1, &result,
                static_cast<internal::AccountBuffer<Entry> *>(nullptr), parse),
            ERANGE);
  EXPECT_EQ(pipe.position, size_t(4));
  EXPECT_EQ(result, nullptr);
  EXPECT_EQ(pipe.closes, 0U);
}
TEST(LlvmLibcAccountFailure, OutputAllocationAndPartialError) {
  FakeFile f;
  internal::AccountLine line;
  fail_allocate = true;
  bool ok = true;
  for (unsigned i = 0; i < 200 && ok; ++i)
    ok = line.character('x');
  fail_allocate = false;
  EXPECT_EQ(line.finish(&f, ok), -1);
  EXPECT_EQ(int(libc_errno), ENOMEM);
  EXPECT_EQ(f.writes, 0U);
  internal::AccountLine next;
  ASSERT_TRUE(next.text("abc"));
  f.write_error = true;
  EXPECT_EQ(next.finish(&f, true), -1);
  EXPECT_EQ(int(libc_errno), EIO);
  EXPECT_EQ(f.writes, 1U);
  EXPECT_EQ(f.closes, 0U);
}
