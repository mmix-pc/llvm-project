// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "thread_sync.h"
#include "hdr/errno_macros.h"
#include "src/__support/OSUtil/linux/mmix/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/__support/threads/linux/mmix/cancellation.h"
#include "src/__support/threads/linux/mmix/credentials.h"
#include "src/__support/threads/linux/mmix/lifecycle.h"
#include "src/__support/threads/linux/thread_sync_operation.h"
#include <pthread.h>
#include <sys/syscall.h>

namespace LIBC_NAMESPACE_DECL {
namespace {
long error(long code) {
  libc_errno = static_cast<int>(code);
  return -1;
}
long copy_input(void *to, long from, size_t size) {
  struct Vector {
    void *base;
    size_t length;
  };
  Vector local{to, size}, remote{reinterpret_cast<void *>(from), size};
  long pid = syscall_impl<long>(SYS_getpid);
  if (pid < 0)
    return pid;
  long copied =
      syscall_impl<long>(SYS_process_vm_readv, pid, &local, 1, &remote, 1, 0);
  return copied < 0 ? copied : copied == static_cast<long>(size) ? 0 : -EFAULT;
}
} // namespace
LLVM_LIBC_FUNCTION(long, __llvm_libc_thread_sync_syscall6_v1,
                   (long number, long a, long b, long c, long d, long e,
                    long f)) {
  auto *self = mmix::current_control;
  if (!self || self->vfork_state ||
      !self->fork_recovery.allows_thread_creation() ||
      self->cancellation_suppression.load(cpp::MemoryOrder::ACQUIRE) ||
      self->cancellation_transfer.load(cpp::MemoryOrder::ACQUIRE))
    return error(ENOTSUP);
  if (!mmix::ordinary_fork_context(*self))
    return error(EDEADLK);
  internal::ThreadSyncOperation op{number, {a, b, c, d, e, f}};
  if (!op.supported())
    return error(ENOTSUP);
  int saved_errno = libc_errno;
  int old_state;
  int status = mmix::set_cancel_state(PTHREAD_CANCEL_DISABLE, &old_state);
  if (status)
    return error(status);
  long result = 0;
  if (number == SYS_capset) {
    result = copy_input(&op.header, a, sizeof(op.header));
    if (!result &&
        (op.header.version != _LINUX_CAPABILITY_VERSION_3 || op.header.pid))
      result = -ENOTSUP;
    if (!result)
      result = copy_input(op.data, b, sizeof(op.data));
  }
  if (!result)
    result = mmix::synchronize_threads(op);
  // The gate and all handler references have been released before cancellation
  // can resume. Pending deferred cancellation is retained, not delivered here.
  if (mmix::set_cancel_state(old_state, nullptr))
    __builtin_trap();
  if (result < 0)
    return error(-result);
  libc_errno = saved_errno;
  return result;
}
} // namespace LIBC_NAMESPACE_DECL
