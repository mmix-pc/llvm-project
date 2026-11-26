// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/sys/epoll/epoll_wait.h"
#include "src/__support/common.h"
#include "src/sys/epoll/linux/mmix/wait.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, epoll_wait,
                   (int fd, struct epoll_event *events, int count,
                    int timeout)) {
  return mmix::epoll_wait_impl(SYS_epoll_pwait, fd, events, count, timeout,
                               nullptr);
}
} // namespace LIBC_NAMESPACE_DECL
