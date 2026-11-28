// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_RESOLV_STATE_TYPES_H
#define LLVM_LIBC_SRC_RESOLV_STATE_TYPES_H
#include "hdr/resolv_macros.h"
#include "hdr/types/struct_sockaddr_in.h"
#include "hdr/types/struct_sockaddr_storage.h"
#include "src/__support/macros/config.h"
#ifdef LIBC_FULL_BUILD
#include "hdr/types/res_state.h"
#endif
namespace LIBC_NAMESPACE_DECL {
namespace resolver {
#ifdef LIBC_FULL_BUILD
using State = struct ::__res_state;
using Server = struct ::__res_server;
using Snapshot = struct ::__res_config_snapshot;
#else
#include "include/llvm-libc-types/__res_state_data.h"
using State = struct __res_state;
using Server = struct __res_server;
using Snapshot = struct __res_config_snapshot;
#endif
} // namespace resolver
} // namespace LIBC_NAMESPACE_DECL
#endif
