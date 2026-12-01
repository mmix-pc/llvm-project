// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/shadow/password_lock.h"
#include "hdr/fcntl_macros.h"
#include "hdr/stdio_macros.h"
#include "hdr/time_macros.h"
#include "src/__support/OSUtil/linux/syscall_wrappers/close.h"
#include "src/__support/OSUtil/linux/syscall_wrappers/fcntl.h"
#include "src/__support/OSUtil/linux/syscall_wrappers/nanosleep.h"
#include "src/__support/time/clock_gettime.h"

namespace LIBC_NAMESPACE_DECL {
namespace internal {
namespace {
PasswordFileLock lock;
struct LinuxOperations {
  int open() {
    return syscall_impl<int>(SYS_openat, AT_FDCWD, "/etc/.pwd.lock",
                             O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
  }
  int close(int fd) {
    auto result = linux_syscalls::close(fd);
    return result ? 0 : result.error();
  }
  int try_lock(int fd) {
    struct flock record{};
    record.l_type = F_WRLCK;
    record.l_whence = SEEK_SET;
    auto result = linux_syscalls::fcntl(fd, F_SETLK, &record);
    return result ? 0 : result.error();
  }
  int clock(timespec &time) {
    auto result = internal::clock_gettime(CLOCK_MONOTONIC, &time);
    return result ? 0 : result.error();
  }
  int pause(const timespec &delay) {
    auto result = linux_syscalls::nanosleep(&delay, nullptr);
    return result ? 0 : result.error();
  }
};
} // namespace
int lock_password_file() {
  LinuxOperations ops;
  return lock.acquire(ops);
}
int unlock_password_file() {
  LinuxOperations ops;
  return lock.release(ops);
}
} // namespace internal
} // namespace LIBC_NAMESPACE_DECL
