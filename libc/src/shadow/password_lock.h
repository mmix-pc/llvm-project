// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_SHADOW_PASSWORD_LOCK_H
#define LLVM_LIBC_SRC_SHADOW_PASSWORD_LOCK_H
#include "hdr/errno_macros.h"
#include "hdr/types/struct_timespec.h"
#include "src/__support/CPP/atomic.h"
#include "src/__support/CPP/limits.h"
#include "src/__support/macros/config.h"

namespace LIBC_NAMESPACE_DECL {
namespace internal {
// Process-global ownership, not a recursive or per-thread lock. Inherited state
// after fork describes an inherited descriptor, not an inherited record lock.
class PasswordFileLock {
  static constexpr int FREE = -1;
  static constexpr int BUSY = -2;
  static constexpr time_t WAIT_SECONDS = 120;
  alignas(8) cpp::Atomic<int> descriptor{FREE};

  static bool before(const timespec &a, const timespec &b) {
    return a.tv_sec < b.tv_sec ||
           (a.tv_sec == b.tv_sec && a.tv_nsec < b.tv_nsec);
  }

public:
  template <class Ops> int acquire(Ops &ops) {
    int expected = FREE;
    if (!descriptor.compare_exchange_strong(expected, BUSY))
      return EBUSY;
    int fd = ops.open();
    auto fail = [&](int error) {
      if (fd >= 0)
        ops.close(fd); // Linux consumes the descriptor even on EINTR.
      descriptor.store(FREE);
      return error;
    };
    if (fd < 0)
      return fail(-fd);
    int error = ops.try_lock(fd);
    if (error == 0) {
      descriptor.store(fd);
      return 0;
    }
    if (error != EACCES && error != EAGAIN)
      return fail(error);
    timespec start;
    if ((error = ops.clock(start)))
      return fail(error);
    // Allow headroom for slow durable password database updates.
    if (start.tv_sec > cpp::numeric_limits<time_t>::max() - WAIT_SECONDS)
      return fail(EOVERFLOW);
    timespec deadline = start;
    deadline.tv_sec += WAIT_SECONDS;
    for (;;) {
      timespec now;
      if ((error = ops.clock(now)))
        return fail(error);
      if (before(now, start))
        return fail(EIO);
      if (!before(now, deadline))
        return fail(ETIMEDOUT);
      auto remaining = (deadline.tv_sec - now.tv_sec) * 1000000000LL +
                       deadline.tv_nsec - now.tv_nsec;
      timespec delay{0, static_cast<decltype(timespec::tv_nsec)>(
                            remaining < 20000000 ? remaining : 20000000)};
      error = ops.pause(delay);
      if (error && error != EINTR)
        return fail(error);
      if ((error = ops.clock(now)))
        return fail(error);
      if (before(now, start))
        return fail(EIO);
      if (!before(now, deadline))
        return fail(ETIMEDOUT);
      error = ops.try_lock(fd);
      if (!error) {
        descriptor.store(fd);
        return 0;
      }
      if (error != EACCES && error != EAGAIN)
        return fail(error);
    }
  }

  template <class Ops> int release(Ops &ops) {
    int fd = descriptor.load();
    if (fd == FREE)
      return EINVAL;
    if (fd == BUSY || !descriptor.compare_exchange_strong(fd, BUSY))
      return EBUSY;
    int error = ops.close(fd);
    descriptor.store(FREE);
    return error;
  }
};
int lock_password_file();
int unlock_password_file();
} // namespace internal
} // namespace LIBC_NAMESPACE_DECL
#endif
