// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/sched/clone.h"
#include "hdr/errno_macros.h"
#include "hdr/sched_macros.h"
#include "hdr/stdint_proxy.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include <stdarg.h>
#ifdef LIBC_MMIX_CANCELLATION_WINDOWS
#include "src/__support/threads/linux/mmix/cancellation_point.h"
#endif

extern "C" __attribute__((visibility("hidden"))) long
__llvm_libc_mmix_clone_callback(unsigned long flags, uintptr_t stack,
                               int *parent_tid, int *child_tid, void *tls,
                               int (*function)(void *), void *argument);

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, clone,
                   (int (*function)(void *), void *stack, int flags,
                    void *argument, ...)) {
  // The callback starts on a fresh register-stack root. No parent C frame is
  // resumed in the child, and no pthread-private state is manufactured here.
  uintptr_t top = reinterpret_cast<uintptr_t>(stack) & ~uintptr_t(7);
  if (!function || !top) {
    libc_errno = EINVAL;
    return -1;
  }
  int *parent_tid = nullptr, *child_tid = nullptr;
  void *tls = nullptr;
  const unsigned options = static_cast<unsigned>(flags);
  constexpr unsigned child_flags = CLONE_CHILD_SETTID | CLONE_CHILD_CLEARTID;
  va_list arguments;
  va_start(arguments, argument);
  if (options & (CLONE_PARENT_SETTID | CLONE_PIDFD | CLONE_SETTLS | child_flags))
    parent_tid = va_arg(arguments, int *);
  if (options & (CLONE_SETTLS | child_flags))
    tls = va_arg(arguments, void *);
  if (options & child_flags)
    child_tid = va_arg(arguments, int *);
  va_end(arguments);
#ifdef LIBC_MMIX_CANCELLATION_WINDOWS
  // Unregistered children invalidate the same startup-only admission as raw
  // clone syscalls. This revocation does not introduce a cancellation point.
  mmix::revoke_startup_io_fast_path();
#endif
  long result = __llvm_libc_mmix_clone_callback(options, top, parent_tid,
                                               child_tid, tls, function, argument);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  return static_cast<int>(result);
}
} // namespace LIBC_NAMESPACE_DECL
