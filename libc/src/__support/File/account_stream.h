// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC___SUPPORT_FILE_ACCOUNT_STREAM_H
#define LLVM_LIBC_SRC___SUPPORT_FILE_ACCOUNT_STREAM_H
#include "hdr/stdio_macros.h"
#include "src/__support/File/account_database.h"
#include "src/__support/char_vector.h"
#include "src/string/memory_utils/inline_memcpy.h"
namespace LIBC_NAMESPACE_DECL {
namespace internal {
// EOF is ENOENT for stream queries, unlike keyed lookup's successful not-found.
// Only a seekable caller stream can replay a consumed record on buffer failure.
template <typename Entry, typename Parse>
int read_account_stream(File *file, Entry *entry, char *buffer, size_t size,
                        Entry **result, AccountBuffer<Entry> *storage,
                        Parse parse, bool member_vector = false) {
  if (!result)
    return EINVAL;
  *result = nullptr;
  if (!file || !entry || (!storage && !buffer))
    return EINVAL;
  if (!storage && !size)
    return ERANGE;
  struct ErrnoGuard {
    int saved = libc_errno;
    ~ErrnoGuard() { libc_errno = saved; }
  } errno_guard;
  File::FileLock lock(file);
  for (;;) {
    auto start = file->tell();
    auto retry_error = [&](int error) {
      // Pipes remain readable, but only seekable streams can retry a record.
      if (start)
        file->seek(start.value(), SEEK_SET);
      return error;
    };
    CharVector line;
    bool eof = false, embedded_null = false;
    size_t members = 1;
    for (;;) {
      char ch;
      auto read = file->read_unlocked(&ch, 1);
      if (read.has_error())
        return read.error;
      if (!read.value) {
        eof = true;
        break;
      }
      if (ch == '\n')
        break;
      embedded_null |= ch == '\0';
      members += ch == ',';
      if (!line.append(ch))
        return retry_error(ENOMEM);
    }
    if (!line.length() && eof)
      return ENOENT;
    if (!line.length() || line.c_str()[0] == '#' || embedded_null)
      continue;
    size_t length = line.length() + 1;
    if (storage) {
      size_t required = length;
      if (member_vector) {
        // Reserve aligned member pointers before parsing separators.
        size_t available = (static_cast<size_t>(-1) - length) / sizeof(char *);
        if (available < 2 || members > available - 2)
          return retry_error(ENOMEM);
        required = length + (members + 2) * sizeof(char *);
      }
      if (storage->size < required) {
        void *allocation = ::realloc(storage->buffer, required);
        if (!allocation)
          return retry_error(ENOMEM);
        storage->buffer = static_cast<char *>(allocation);
        storage->size = required;
      }
      buffer = storage->buffer;
      size = storage->size;
    }
    if (length > size)
      return retry_error(ERANGE);
    inline_memcpy(buffer, line.c_str(), length);
    Entry candidate{};
    int error = parse(buffer, length, size, &candidate);
    if (error == ERANGE)
      return retry_error(error);
    if (error)
      continue;
    *entry = candidate;
    *result = entry;
    return 0;
  }
}

} // namespace internal
} // namespace LIBC_NAMESPACE_DECL
#endif
