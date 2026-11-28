// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC___SUPPORT_NET_HOST_ERROR_H
#define LLVM_LIBC_SRC___SUPPORT_NET_HOST_ERROR_H
#include "src/__support/macros/config.h"
namespace LIBC_NAMESPACE_DECL { namespace internal_netdb { inline thread_local int host_error; } }
#endif
