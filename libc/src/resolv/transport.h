// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_RESOLV_TRANSPORT_H
#define LLVM_LIBC_SRC_RESOLV_TRANSPORT_H
#include "hdr/stdint_proxy.h"
#include "hdr/types/size_t.h"
#include "hdr/types/struct_pollfd.h"
#include "hdr/types/struct_timespec.h"
#include "src/resolv/config.h"
namespace LIBC_NAMESPACE_DECL {
namespace resolver {
int64_t now();
long kernel_wait(pollfd *, timespec *);
bool matches(const unsigned char *, size_t, const unsigned char *, size_t);
int exchange(const Server &, unsigned char *, size_t, unsigned char *, size_t &,
             bool, int64_t);
} // namespace resolver
} // namespace LIBC_NAMESPACE_DECL
#endif
