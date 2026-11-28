// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/resolv/res_ninit.h"
#include "hdr/errno_macros.h"
#include "hdr/netdb_macros.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/__support/net/host_error.h"
#include "src/resolv/state.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, res_ninit, (res_state state)) {
  if (!state) {
    libc_errno = EINVAL;
    return -1;
  }
  int saved = libc_errno;
  int error = resolver::initialize(*state);
  if (error) {
    if (error == EAI_MEMORY)
      libc_errno = ENOMEM;
    else if (error != EAI_SYSTEM)
      libc_errno = EINVAL;
    return -1;
  }
  libc_errno = saved;
  return 0;
}
} // namespace LIBC_NAMESPACE_DECL
