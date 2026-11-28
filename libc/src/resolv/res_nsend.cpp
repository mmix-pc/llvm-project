// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/resolv/res_nsend.h"
#include "hdr/errno_macros.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/resolv/client.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, res_nsend,
                   (res_state state, const unsigned char *packet, int count,
                    unsigned char *answer, int length)) {
  if (!state) {
    libc_errno = EINVAL;
    return -1;
  }
  return resolver::send_query(*state, false, packet, count, answer, length);
}
} // namespace LIBC_NAMESPACE_DECL
