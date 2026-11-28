// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/sys/time/adjtime.h"
#include "hdr/sys_timex_macros.h"
#include "hdr/time_macros.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/time/clock_adjtime.h"
#include <limits.h>
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, adjtime,
                   (const struct timeval *delta, struct timeval *old_delta)) {
  struct timex request{};
  if (delta) {
    // Preserve the historical GNU adjtime range independently of native long.
    constexpr long MaxSeconds = INT_MAX / 1000000L - 2;
    constexpr long MinSeconds = INT_MIN / 1000000L + 2;
    time_t seconds;
    if (__builtin_add_overflow(delta->tv_sec, delta->tv_usec / 1000000L,
                               &seconds) ||
        seconds > MaxSeconds || seconds < MinSeconds) {
      libc_errno = EINVAL;
      return -1;
    }
    request.offset = seconds * 1000000L + delta->tv_usec % 1000000L;
    request.modes = ADJ_OFFSET_SINGLESHOT;
  } else {
    request.modes = ADJ_OFFSET_SS_READ;
  }
  if (LIBC_NAMESPACE::clock_adjtime(CLOCK_REALTIME, &request) < 0)
    return -1;
  if (old_delta) {
    // Signed division also handles LONG_MIN without negating it.
    old_delta->tv_sec = request.offset / 1000000L;
    old_delta->tv_usec = request.offset % 1000000L;
  }
  return 0;
}
} // namespace LIBC_NAMESPACE_DECL
