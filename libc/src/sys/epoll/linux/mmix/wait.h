// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef LLVM_LIBC_SRC_SYS_EPOLL_LINUX_MMIX_WAIT_H
#define LLVM_LIBC_SRC_SYS_EPOLL_LINUX_MMIX_WAIT_H
#include "hdr/signal_macros.h"
#include "hdr/types/sigset_t.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/libc_errno.h"
#include "src/signal/linux/mmix/private_signals.h"
#ifdef LIBC_MMIX_CANCELLATION_WINDOWS
#include "src/__support/threads/linux/mmix/cancellation_point.h"
#endif
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
namespace mmix {
inline int epoll_wait_impl(unsigned long number, int fd, void *events,
                           int count, long timeout, const sigset_t *mask) {
  uint64_t filtered = 0;
  if (mask) {
    uint64_t previous = 0;
    if constexpr (notification_signal_mask != 0) {
      long result = syscall_impl<long>(SYS_rt_sigprocmask, SIG_BLOCK, nullptr,
                                       &previous, sizeof(previous));
      if (result < 0) {
        libc_errno = static_cast<int>(-result);
        return -1;
      }
    }
    filtered = public_replacement_mask(mask->__signals[0], previous);
  }
#ifdef LIBC_MMIX_CANCELLATION_WINDOWS
  long result = cancellation_syscall(
      number, fd, reinterpret_cast<long>(events), count, timeout,
      mask ? reinterpret_cast<long>(&filtered) : 0, sizeof(filtered));
#else
  long result =
      syscall_impl<long>(number, fd, events, count, timeout,
                         mask ? &filtered : nullptr, sizeof(filtered));
#endif
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  return static_cast<int>(result);
}
} // namespace mmix
} // namespace LIBC_NAMESPACE_DECL
#endif
