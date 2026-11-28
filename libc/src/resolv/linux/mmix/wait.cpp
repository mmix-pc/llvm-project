// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/__support/threads/linux/mmix/cancellation_point.h"
#include "src/resolv/transport.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
namespace resolver {
long kernel_wait(pollfd *p, timespec *timeout) {
  return mmix::cancellation_syscall(SYS_ppoll, reinterpret_cast<long>(p), 1,
                                    reinterpret_cast<long>(timeout), 0, 0);
}
} // namespace resolver
} // namespace LIBC_NAMESPACE_DECL
