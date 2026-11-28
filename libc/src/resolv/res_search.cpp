// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/resolv/res_search.h"
#include "hdr/errno_macros.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/resolv/client.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, res_search,
                   (const char *name, int rr_class, int type,
                    unsigned char *answer, int length)) {
  return resolver::query(resolver::default_state(), true, name, rr_class, type,
                         answer, length, true);
}
} // namespace LIBC_NAMESPACE_DECL
