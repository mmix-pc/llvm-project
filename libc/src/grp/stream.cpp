//===-- Group database stream operations ----------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/grp/stream.h"
#include "hdr/func/realloc.h"
#include "hdr/stdio_macros.h"
#include "src/__support/File/account_stream.h"
#include "src/__support/char_vector.h"
#include "src/string/memory_utils/inline_memcpy.h"

namespace LIBC_NAMESPACE_DECL {
namespace group_db {
// As with the nonreentrant keyed queries, callers serialize database iteration.
static File *database = nullptr;
static internal::AccountBuffer<struct group> stream_buffer;

ErrorOr<File *> enumeration_stream() {
  if (!database) {
    auto opened = openfile(lookup_path(), "r", /*close_on_exec=*/true);
    if (!opened)
      return Error(opened.error());
    database = opened.value();
  }
  return database;
}

int rewind_enumeration() {
  auto opened = enumeration_stream();
  if (!opened)
    return opened.error();
  auto sought = opened.value()->seek(0, SEEK_SET);
  return sought ? 0 : sought.error();
}

int close_enumeration() {
  File *old = database;
  // Close consumes the stream even on error; never retry its descriptor.
  database = nullptr;
  // endgrent is not an invalidator for keyed or enumerated borrowed records.
  return old ? old->close() : 0;
}

int read_entry(File *file, struct group *entry, char *buffer, size_t size,
               struct group **result,
               internal::AccountBuffer<struct group> *storage) {
  return internal::read_account_stream(file, entry, buffer, size, result,
                                       storage, parse_group, true);
}

struct group *read_shared(File *file) {
  struct group *result;
  int error = read_entry(file, &stream_buffer.entry, nullptr, 0, &result,
                         &stream_buffer);
  if (error && error != ENOENT)
    libc_errno = error;
  return result;
}
} // namespace group_db
} // namespace LIBC_NAMESPACE_DECL
