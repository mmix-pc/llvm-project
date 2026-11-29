//===-- MMIX Linux thread names -------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "hdr/errno_macros.h"
#include "hdr/fcntl_macros.h"
#include "hdr/signal_macros.h"
#include "lifecycle.h"
#include "src/__support/CPP/stringstream.h"
#include "src/__support/OSUtil/linux/mmix/syscall.h"
#include "src/__support/threads/thread.h"
#include <sys/syscall.h>

namespace LIBC_NAMESPACE_DECL {
namespace {
constexpr size_t NAME_SIZE = 16;
constexpr int GET_NAME = 16;
constexpr int SET_NAME = 15;

// Keep the target TID alive and defer signal/cancellation delivery until after
// closing the proc descriptor and releasing both the lease and registry pin.
class NameLease {
  uint64_t saved = 0;
  bool masked = false;
  mmix::ThreadControl *control = nullptr;

public:
  int tid = 0;
  int acquire(ThreadAttributes *handle) {
    if (!handle)
      return ESRCH;
    uint64_t blocked = UINT64_MAX;
    long result = syscall_impl(SYS_rt_sigprocmask, SIG_SETMASK,
                               reinterpret_cast<long>(&blocked),
                               reinterpret_cast<long>(&saved), sizeof(saved));
    if (result < 0)
      return int(-result);
    if (result)
      __builtin_trap();
    masked = true;
    mmix::ThreadRegistryLock lock(mmix::thread_registry);
    auto *candidate = lock.pin(handle);
    if (!candidate)
      return ESRCH;
    if (!lock.acquire_lease(*candidate)) {
      if (!lock.unpin(*candidate))
        __builtin_trap();
      return ESRCH;
    }
    control = candidate;
    tid = control->attributes.tid;
    if (tid <= 0)
      __builtin_trap();
    return 0;
  }
  ~NameLease() {
    if (control) {
      mmix::ThreadRegistryLock lock(mmix::thread_registry);
      if (!lock.release_lease(*control) || !lock.unpin(*control))
        __builtin_trap();
    }
    if (masked &&
        syscall_impl(SYS_rt_sigprocmask, SIG_SETMASK,
                     reinterpret_cast<long>(&saved), 0, sizeof(saved)) != 0)
      __builtin_trap();
  }
};

long open_name(int tid, bool write) {
  char path[64];
  cpp::StringStream stream(path);
  stream << "/proc/self/task/" << tid << "/comm" << cpp::StringStream::ENDS;
  return syscall_impl(SYS_openat, AT_FDCWD, reinterpret_cast<long>(path),
                      (write ? O_WRONLY : O_RDONLY) | O_CLOEXEC, 0);
}
} // namespace

int Thread::set_name(const cpp::string_view &name) {
  if (name.size() >= NAME_SIZE)
    return ERANGE;
  if (attrib == current_thread().attrib) {
    long result = syscall_impl(SYS_prctl, SET_NAME,
                               reinterpret_cast<long>(name.data()), 0, 0, 0);
    return result < 0 ? int(-result) : 0;
  }
  NameLease lease;
  if (int error = lease.acquire(attrib))
    return error;
  long fd = open_name(lease.tid, true);
  if (fd < 0)
    return int(-fd);
  long result;
  do {
    result = syscall_impl(SYS_write, fd, reinterpret_cast<long>(name.data()),
                          name.size());
  } while (result == -EINTR);
  syscall_impl(SYS_close, fd);
  return result < 0 ? int(-result) : size_t(result) == name.size() ? 0 : EIO;
}

int Thread::get_name(cpp::StringStream &name) const {
  if (name.bufsize() < NAME_SIZE)
    return ERANGE;
  char buffer[NAME_SIZE + 1];
  if (attrib == current_thread().attrib) {
    long result = syscall_impl(SYS_prctl, GET_NAME,
                               reinterpret_cast<long>(buffer), 0, 0, 0);
    if (result < 0)
      return int(-result);
  } else {
    NameLease lease;
    if (int error = lease.acquire(attrib))
      return error;
    long fd = open_name(lease.tid, false);
    if (fd < 0)
      return int(-fd);
    long result;
    do {
      result = syscall_impl(SYS_read, fd, reinterpret_cast<long>(buffer),
                            sizeof(buffer));
    } while (result == -EINTR);
    syscall_impl(SYS_close, fd);
    if (result < 0)
      return int(-result);
    if (!result)
      return EIO;
    // proc appends exactly one newline, including for an empty task name.
    if (buffer[result - 1] == '\n')
      --result;
    if (size_t(result) >= NAME_SIZE)
      return ERANGE;
    buffer[result] = '\0';
    name << buffer << cpp::StringStream::ENDS;
    return 0;
  }
  name << buffer << cpp::StringStream::ENDS;
  return 0;
}
} // namespace LIBC_NAMESPACE_DECL
