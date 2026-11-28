// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/unistd/gettid.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/common.h"
#include <sys/syscall.h>

namespace LIBC_NAMESPACE_DECL {
// Do not reuse a copied TLS identifier after fork or caller-managed clone.
LLVM_LIBC_FUNCTION(pid_t, gettid, ()) {
  return syscall_impl<pid_t>(SYS_gettid);
}
} // namespace LIBC_NAMESPACE_DECL
