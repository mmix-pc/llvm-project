// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/shadow/stream.h"
#include "src/shadow/lookup.h"
namespace LIBC_NAMESPACE_DECL {
namespace shadow_stream {
// Borrowed results are process-owned. Callers serialize nonreentrant access.
static internal::AccountBuffer<struct spwd> storage;
int read_entry(File *file, struct spwd *entry, char *buffer, size_t size,
               struct spwd **result,
               internal::AccountBuffer<struct spwd> *owned) {
  return internal::read_account_stream(file, entry, buffer, size, result, owned,
                                       shadow_db::parse_shadow);
}
struct spwd *read_shared(File *file) {
  struct spwd *result = nullptr;
  int error = read_entry(file, &storage.entry, nullptr, 0, &result, &storage);
  if (error && error != ENOENT)
    libc_errno = error;
  return result;
}
} // namespace shadow_stream
} // namespace LIBC_NAMESPACE_DECL
