// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef LLVM_LIBC_SRC___SUPPORT_THREADS_LINUX_THREAD_SYNC_OPERATION_H
#define LLVM_LIBC_SRC___SUPPORT_THREADS_LINUX_THREAD_SYNC_OPERATION_H
#include "src/__support/macros/config.h"
#include <linux/capability.h>
#include <linux/prctl.h>
#include <linux/securebits.h>
#include <stdint.h>
#include <sys/syscall.h>

namespace LIBC_NAMESPACE_DECL {
namespace internal {
// Transport-independent Linux operation policy. Storage is owned by the
// coordinator until every participant has departed; pointers never name an
// application's payload while executing on a peer.
static_assert(CAP_LAST_CAP < 64);
struct ThreadSyncOperation {
  long number, args[6];
  __user_cap_header_struct header{};
  __user_cap_data_struct data[2]{};
  uint64_t expected[8]{};

  bool supported() const {
    if (number == SYS_getpid) {
      for (long arg : args)
        if (arg)
          return false;
      return true;
    }
    if (number == SYS_capset)
      return !args[2] && !args[3] && !args[4] && !args[5];
    if (number != SYS_prctl || args[3] || args[4] || args[5])
      return false;
    switch (args[0]) {
    case PR_SET_KEEPCAPS:
      return (args[1] == 0 || args[1] == 1) && !args[2];
    case PR_SET_SECUREBITS:
      return args[1] >= 0 &&
             !(args[1] & ~(SECURE_ALL_BITS | SECURE_ALL_LOCKS)) && !args[2];
    case PR_CAPBSET_DROP:
      return args[1] >= 0 && args[1] <= CAP_LAST_CAP && !args[2];
    case PR_CAP_AMBIENT:
      if (args[1] == PR_CAP_AMBIENT_CLEAR_ALL)
        return !args[2];
      return (args[1] == PR_CAP_AMBIENT_RAISE ||
              args[1] == PR_CAP_AMBIENT_LOWER) &&
             args[2] >= 0 && args[2] <= CAP_LAST_CAP;
    default:
      return false;
    }
  }

  template <class Call> long execute(Call call) const {
    if (number == SYS_capset)
      return call(number, reinterpret_cast<long>(&header),
                  reinterpret_cast<long>(data), 0, 0, 0, 0);
    return call(number, args[0], args[1], args[2], args[3], args[4], args[5]);
  }

  // Observe the affected security state, independently of the mutation's
  // return value. capset can mask effective/permitted bits in the kernel.
  template <class Call> bool observe(Call call, uint64_t (&out)[8]) const {
    for (auto &v : out)
      v = 0;
    if (number == SYS_capset) {
      __user_cap_header_struct h{_LINUX_CAPABILITY_VERSION_3, 0};
      __user_cap_data_struct d[2]{};
      if (call(SYS_capget, reinterpret_cast<long>(&h),
               reinterpret_cast<long>(d), 0, 0, 0, 0))
        return false;
      for (unsigned i = 0; i < 2; ++i) {
        out[i * 3] = d[i].effective;
        out[i * 3 + 1] = d[i].permitted;
        out[i * 3 + 2] = d[i].inheritable;
      }
      // capset also intersects ambient with permitted/inheritable sets.
      for (int cap = 0; cap <= CAP_LAST_CAP; ++cap) {
        long value = call(SYS_prctl, PR_CAP_AMBIENT, PR_CAP_AMBIENT_IS_SET, cap,
                          0, 0, 0);
        if (value < 0)
          return false;
        if (value)
          out[6] |= uint64_t(1) << cap;
      }
      return true;
    }
    if (number == SYS_getpid) {
      long pid = call(SYS_getpid, 0, 0, 0, 0, 0, 0);
      out[0] = pid;
      return pid > 0;
    }
    long value;
    if (args[0] == PR_CAP_AMBIENT && args[1] == PR_CAP_AMBIENT_CLEAR_ALL) {
      for (int cap = 0; cap <= CAP_LAST_CAP; ++cap) {
        value = call(SYS_prctl, PR_CAP_AMBIENT, PR_CAP_AMBIENT_IS_SET, cap, 0,
                     0, 0);
        if (value < 0)
          return false;
        if (value)
          out[0] |= uint64_t(1) << cap;
      }
      return true;
    }
    value = args[0] == PR_SET_KEEPCAPS
                ? call(SYS_prctl, PR_GET_KEEPCAPS, 0, 0, 0, 0, 0)
            : args[0] == PR_SET_SECUREBITS
                ? call(SYS_prctl, PR_GET_SECUREBITS, 0, 0, 0, 0, 0)
            : args[0] == PR_CAPBSET_DROP
                ? call(SYS_prctl, PR_CAPBSET_READ, args[1], 0, 0, 0, 0)
                : call(SYS_prctl, PR_CAP_AMBIENT, PR_CAP_AMBIENT_IS_SET,
                       args[2], 0, 0, 0);
    out[0] = value;
    return value >= 0;
  }
};
} // namespace internal
} // namespace LIBC_NAMESPACE_DECL
#endif
