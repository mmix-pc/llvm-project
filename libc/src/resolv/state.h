// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_RESOLV_STATE_H
#define LLVM_LIBC_SRC_RESOLV_STATE_H
#include "src/resolv/config.h"
namespace LIBC_NAMESPACE_DECL {
namespace resolver {
State &default_state();
int initialize(State &state, const char *path = "/etc/resolv.conf");
int snapshot(State &state, Config &config, bool automatic,
             const char *path = "/etc/resolv.conf");
void close(State &state);
} // namespace resolver
} // namespace LIBC_NAMESPACE_DECL
#endif
