// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/shadow/password_lock.h"
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      __builtin_trap();                                                        \
  } while (0)
using LIBC_NAMESPACE::internal::PasswordFileLock;
struct Operations {
  int opens = 0, closes = 0, attempts = 0, clocks = 0, sleeps = 0;
  int open_error = 0, lock_error = 0, clock_error = 0, sleep_error = 0,
      close_error = 0;
  long long available = 0, elapsed = 0;
  bool overflow = false;
  int open() {
    ++opens;
    return open_error ? -open_error : 3;
  }
  int close(int fd) {
    CHECK(fd == 3);
    ++closes;
    return close_error;
  }
  int try_lock(int fd) {
    CHECK(fd == 3);
    ++attempts;
    return lock_error ? lock_error : elapsed < available ? EAGAIN : 0;
  }
  int clock(timespec &t) {
    ++clocks;
    t = {overflow ? LIBC_NAMESPACE::cpp::numeric_limits<time_t>::max()
                  : elapsed / 1000000000,
         elapsed % 1000000000};
    return clock_error;
  }
  int pause(const timespec &t) {
    ++sleeps;
    CHECK(t.tv_sec == 0 && t.tv_nsec > 0 && t.tv_nsec <= 20000000);
    elapsed += t.tv_nsec;
    return sleep_error;
  }
};
int main() {
  {
    PasswordFileLock lock;
    Operations ops;
    CHECK(lock.release(ops) == EINVAL);
    CHECK(!lock.acquire(ops));
    CHECK(ops.clocks == 0);
    CHECK(lock.acquire(ops) == EBUSY && ops.opens == 1);
    CHECK(!lock.release(ops) && ops.closes == 1);
    CHECK(lock.release(ops) == EINVAL);
  }
  {
    PasswordFileLock lock;
    Operations ops;
    ops.available = 120000000000LL;
    CHECK(lock.acquire(ops) == ETIMEDOUT);
    CHECK(ops.elapsed == 120000000000LL && ops.closes == 1);
    CHECK(!lock.acquire(ops));
    CHECK(!lock.release(ops));
  }
  {
    PasswordFileLock lock;
    Operations ops;
    ops.available = 40000000;
    ops.sleep_error = EINTR;
    CHECK(!lock.acquire(ops) && ops.sleeps == 2);
    CHECK(!lock.release(ops));
  }
  {
    PasswordFileLock lock;
    Operations ops;
    ops.available = 121000000000LL;
    ops.sleep_error = EINTR;
    CHECK(lock.acquire(ops) == ETIMEDOUT && ops.elapsed == 120000000000LL);
  }
  {
    PasswordFileLock lock;
    Operations ops;
    ops.open_error = EMFILE;
    CHECK(lock.acquire(ops) == EMFILE && !ops.closes);
    ops.open_error = 0;
    CHECK(!lock.acquire(ops));
    CHECK(!lock.release(ops));
  }
  {
    PasswordFileLock lock;
    Operations ops;
    ops.lock_error = EBADF;
    ops.close_error = EIO;
    CHECK(lock.acquire(ops) == EBADF && ops.closes == 1);
    CHECK(lock.release(ops) == EINVAL);
  }
  {
    PasswordFileLock lock;
    Operations ops;
    ops.available = 1;
    ops.clock_error = EIO;
    CHECK(lock.acquire(ops) == EIO && ops.closes == 1);
  }
  {
    PasswordFileLock lock;
    Operations ops;
    ops.available = 1;
    ops.sleep_error = EINVAL;
    CHECK(lock.acquire(ops) == EINVAL && ops.closes == 1);
  }
  {
    PasswordFileLock lock;
    Operations ops;
    CHECK(!lock.acquire(ops));
    ops.close_error = EINTR;
    CHECK(lock.release(ops) == EINTR && ops.closes == 1);
    CHECK(lock.release(ops) == EINVAL && ops.closes == 1);
  }
  {
    PasswordFileLock lock;
    Operations ops;
    ops.available = 1;
    ops.overflow = true;
    CHECK(lock.acquire(ops) == EOVERFLOW && ops.closes == 1);
  }
  return 0;
}
