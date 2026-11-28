// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_HDR_FUNC_ABORT_H
#define LLVM_LIBC_HDR_FUNC_ABORT_H
#include "src/__support/macros/config.h"
#ifdef LIBC_FULL_BUILD
#include "src/stdlib/abort.h"
#else
#include "hdr/stdlib_overlay.h"
namespace LIBC_NAMESPACE_DECL {
using ::abort;
}
#endif
#endif
