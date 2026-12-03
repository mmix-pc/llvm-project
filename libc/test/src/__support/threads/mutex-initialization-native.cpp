//===-- Mutex initialization on nonzero storage ----------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#include "include/llvm-libc-types/__mutex_type.h"
#include "include/llvm-libc-macros/pthread-macros.h"
#include "src/__support/threads/unix_mutex.h"
#include "src/__support/threads/linux/mmix/robust_protect_mutex.h"
#include "src/__support/threads/linux/mmix/protect_mutex.h"
#include <cstdlib>
#include <cstring>
#include <new>

using LIBC_NAMESPACE::Mutex;
using namespace LIBC_NAMESPACE::mmix;
static void check(bool value) {
  if (!value)
    std::abort();
}
struct Public {
  char prefix[19];
  __mutex_type mutex = PTHREAD_MUTEX_INITIALIZER;
};
struct Internal {
  char prefix[19];
  Mutex mutex{false, false, false, false};
};
static_assert(sizeof(Mutex) == sizeof(__mutex_type));
static_assert(alignof(Mutex) == alignof(__mutex_type));
static_assert(sizeof(__mutex_type) == 24 && alignof(__mutex_type) == 8);
static_assert(offsetof(__mutex_type, __owner) == 8);
static_assert(offsetof(__mutex_type, __lock_count) == 16);
int main() {
  const unsigned char fills[] = {0x04, 0x55, 0xa5, 0xff};
  for (unsigned char fill : fills) {
    alignas(Public) unsigned char pub[sizeof(Public)];
    alignas(Internal) unsigned char priv[sizeof(Internal)];
    std::memset(pub, fill, sizeof(pub));
    std::memset(priv, fill, sizeof(priv));
    auto *p = new (pub) Public;
    auto *q = new (priv) Internal;
    check(mutex_flags(&p->mutex) == 0 && mutex_flags(&q->mutex) == 0);
    check(!uses_protect_mutex(&p->mutex) && !uses_kernel_mutex(&p->mutex));
    check(!uses_robust_protect_mutex(&q->mutex));
    check(!p->mutex.__owner && !p->mutex.__lock_count);
    p->~Public();
    q->~Internal();
  }
  for (unsigned flags = 0; flags != 32; ++flags) {
    alignas(Mutex) unsigned char buf[sizeof(Mutex)];
    std::memset(buf, 0xff, sizeof(buf));
    auto *m = new (buf) Mutex(flags & 1, flags & 2, flags & 4,
                              flags & 8, flags & 16);
    uint32_t expected = 0;
    for (unsigned bit = 0; bit != 5; ++bit)
      if (flags & (1u << bit))
        expected |= mutex_flag(bit);
    check(mutex_flags(m) == expected);
    check(!uses_protect_mutex(m) && !uses_robust_protect_mutex(m));
    m->~Mutex();
  }
  RobustMutex robust(false, false, false);
  RobustMutex pi(false, false, false, true, false);
  ProtectMutex protect(1, false, false, false);
  RobustProtectMutex both(1, false, false, false);
  check(uses_kernel_mutex(&robust) && !uses_protect_mutex(&robust));
  check(uses_kernel_mutex(&pi) && !uses_protect_mutex(&pi));
  check(uses_protect_mutex(&protect) && !uses_kernel_mutex(&protect));
  check(uses_robust_protect_mutex(&both) && !uses_protect_mutex(&both));
}
