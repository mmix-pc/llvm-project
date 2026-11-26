// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/sys/signalfd/signalfd.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/signal/linux/mmix/private_signals.h"
#include <sys/syscall.h>

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, signalfd, (int fd, const sigset_t *mask, int flags)) {
  // Only the kernel signal word is transferred; private runtime signals
  // must never be consumed through an application descriptor.
  uint64_t filtered =
      mask ? mask->__signals[0] & ~mmix::private_signal_mask : 0;
  if (mask && filtered == 0) {
    libc_errno = EINVAL;
    return -1;
  }
  long result = syscall_impl<long>(
      SYS_signalfd4, fd, mask ? &filtered : nullptr, sizeof(filtered), flags);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  return static_cast<int>(result);
}
} // namespace LIBC_NAMESPACE_DECL
