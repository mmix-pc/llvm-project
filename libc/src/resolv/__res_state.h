// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_RESOLV___RES_STATE_H
#define LLVM_LIBC_SRC_RESOLV___RES_STATE_H
#include "hdr/types/res_state.h"
#include "src/__support/macros/config.h"
namespace LIBC_NAMESPACE_DECL {
struct __res_state *__res_state(void);
}
#endif
