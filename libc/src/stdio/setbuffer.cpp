// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/stdio/setbuffer.h"
#include "hdr/stdio_macros.h"
#include "src/__support/common.h"
#include "src/stdio/setvbuf.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(void, setbuffer,
                   (::FILE * stream, char *buffer, size_t size)) {
  // Both a null buffer and zero size select unbuffered operation.
  if (buffer == nullptr || size == 0)
    LIBC_NAMESPACE::setvbuf(stream, nullptr, _IONBF, 0);
  else
    LIBC_NAMESPACE::setvbuf(stream, buffer, _IOFBF, size);
}
} // namespace LIBC_NAMESPACE_DECL
