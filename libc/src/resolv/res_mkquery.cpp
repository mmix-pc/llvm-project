// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/resolv/res_mkquery.h"
#include "hdr/errno_macros.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/resolv/client.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, res_mkquery,
                   (int op, const char *name, int rr_class, int type,
                    const unsigned char *data, int datalen,
                    const unsigned char *newrr, unsigned char *buffer,
                    int length)) {
  return resolver::make_query(resolver::default_state(), op, name, rr_class,
                              type, data, datalen, newrr, buffer, length);
}
} // namespace LIBC_NAMESPACE_DECL
