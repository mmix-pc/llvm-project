// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/shadow/fgetspent_r.h"
#include "src/__support/common.h"
#include "src/shadow/stream.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, fgetspent_r,
                   (::FILE * stream, struct spwd *entry, char *buffer,
                    size_t size, struct spwd **result)) {
  return shadow_stream::read_entry(reinterpret_cast<File *>(stream), entry,
                                   buffer, size, result);
}
} // namespace LIBC_NAMESPACE_DECL
