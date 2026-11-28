// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_PWD_STREAM_H
#define LLVM_LIBC_SRC_PWD_STREAM_H
#include "hdr/types/struct_passwd.h"
#include "src/__support/File/account_stream.h"
namespace LIBC_NAMESPACE_DECL {
namespace pwd_stream {
int read_entry(File *, struct passwd *, char *, size_t, struct passwd **,
               internal::AccountBuffer<struct passwd> * = nullptr);
struct passwd *read_shared(File *);
} // namespace pwd_stream
} // namespace LIBC_NAMESPACE_DECL
#endif
