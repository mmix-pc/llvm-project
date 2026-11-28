// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_RESOLV_CLIENT_H
#define LLVM_LIBC_SRC_RESOLV_CLIENT_H
#include "src/resolv/state.h"
namespace LIBC_NAMESPACE_DECL {
namespace resolver {
int make_query(State &, int, const char *, int, int, const unsigned char *, int,
               const unsigned char *, unsigned char *, int);
int send_query(State &, bool, const unsigned char *, int, unsigned char *, int);
int query(State &, bool, const char *, int, int, unsigned char *, int, bool);
int query_domain(State &, bool, const char *, const char *, int, int,
                 unsigned char *, int);
} // namespace resolver
} // namespace LIBC_NAMESPACE_DECL
#endif
