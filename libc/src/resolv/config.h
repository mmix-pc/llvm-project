// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_RESOLV_CONFIG_H
#define LLVM_LIBC_SRC_RESOLV_CONFIG_H
#include "src/resolv/state_types.h"
namespace LIBC_NAMESPACE_DECL {
namespace resolver {
struct Config : Snapshot {
  Config() : Snapshot{} {
    ndots = 1;
    timeout = RES_TIMEOUT;
    attempts = RES_DFLRETRY;
    options = RES_DEFAULT;
  }
};
int read_config(Config &, const char *path = "/etc/resolv.conf");
} // namespace resolver
} // namespace LIBC_NAMESPACE_DECL
#endif
