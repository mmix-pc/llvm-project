// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_PTY_LINUX_OWNED_FD_H
#define LLVM_LIBC_SRC_PTY_LINUX_OWNED_FD_H
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/macros/config.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
namespace pty {
// Own untransferred descriptors across failures and callback unwinding. Close
// is noncanceling and never retried: Linux retires the descriptor on EINTR.
struct OwnedFD {
  int value = -1;
  OwnedFD() = default;
  OwnedFD(const OwnedFD &) = delete;
  OwnedFD &operator=(const OwnedFD &) = delete;
  ~OwnedFD() { reset(); }
  void reset() {
    if (value >= 0) {
      int fd = value;
      value = -1;
      syscall_impl<long>(SYS_close, fd);
    }
  }
  int release() {
    int fd = value;
    value = -1;
    return fd;
  }
};
} // namespace pty
} // namespace LIBC_NAMESPACE_DECL
#endif
