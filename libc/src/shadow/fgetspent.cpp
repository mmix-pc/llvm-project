// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/shadow/fgetspent.h"
#include "src/__support/common.h"
#include "src/shadow/stream.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(struct spwd *, fgetspent, (::FILE * stream)) {
  return shadow_stream::read_shared(reinterpret_cast<File *>(stream));
}
} // namespace LIBC_NAMESPACE_DECL
