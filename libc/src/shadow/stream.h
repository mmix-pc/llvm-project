// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_SHADOW_STREAM_H
#define LLVM_LIBC_SRC_SHADOW_STREAM_H
#include "hdr/types/struct_spwd.h"
#include "src/__support/File/account_stream.h"
namespace LIBC_NAMESPACE_DECL {
namespace shadow_stream {
int read_entry(File *, struct spwd *, char *, size_t, struct spwd **,
               internal::AccountBuffer<struct spwd> * = nullptr);
struct spwd *read_shared(File *);
} // namespace shadow_stream
} // namespace LIBC_NAMESPACE_DECL
#endif
