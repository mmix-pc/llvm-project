// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/__support/OSUtil/syscall.h"
#include "src/resolv/transport.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
namespace resolver {
long kernel_wait(pollfd *p, timespec *timeout) {
  return syscall_impl<long>(SYS_ppoll, p, 1, timeout, nullptr, 0);
}
} // namespace resolver
} // namespace LIBC_NAMESPACE_DECL
