// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/pwd/stream.h"
#include "src/pwd/pwd_utils.h"
namespace LIBC_NAMESPACE_DECL {
namespace pwd_stream {
// Borrowed results are process-owned. Callers serialize nonreentrant access.
static internal::AccountBuffer<struct passwd> storage;
int read_entry(File *file, struct passwd *entry, char *buffer, size_t size,
               struct passwd **result,
               internal::AccountBuffer<struct passwd> *owned) {
  return internal::read_account_stream(
      file, entry, buffer, size, result, owned,
      [](char *line, size_t length, size_t, struct passwd *entry) {
        return pwd::parse_line(cpp::span<char>(line, length), entry) ? 0
                                                                     : EINVAL;
      });
}
struct passwd *read_shared(File *file) {
  struct passwd *result = nullptr;
  int error = read_entry(file, &storage.entry, nullptr, 0, &result, &storage);
  if (error && error != ENOENT)
    libc_errno = error;
  return result;
}
} // namespace pwd_stream
} // namespace LIBC_NAMESPACE_DECL
