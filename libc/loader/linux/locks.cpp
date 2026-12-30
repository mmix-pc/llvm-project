//===-- Loader synchronization --------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "loader/linux/locks.h"
#include "hdr/errno_macros.h"
#include "loader/linux/syscall.h"
#include <linux/futex.h>
#include <sys/syscall.h>

namespace LIBC_NAMESPACE_DECL {
namespace loader {

bool LoaderLocks::Mutex::try_lock() {
  uint32_t expected = 0;
  return word.compare_exchange_strong(expected, 1, cpp::MemoryOrder::ACQUIRE,
                                      cpp::MemoryOrder::RELAXED);
}

long LoaderLocks::Mutex::lock() {
  uint32_t expected = 0;
  if (word.compare_exchange_strong(expected, 1, cpp::MemoryOrder::ACQUIRE,
                                   cpp::MemoryOrder::RELAXED))
    return 0;
  // The same 0/1/2 protocol as RawMutex, without its libc/time dependencies.
  while (word.exchange(2, cpp::MemoryOrder::ACQUIRE) != 0) {
    long result = raw_syscall(SYS_futex, reinterpret_cast<long>(&word),
                              FUTEX_WAIT_PRIVATE, 2);
    if (result < 0 && result != -EINTR && result != -EAGAIN)
      return result;
  }
  return 0;
}

void LoaderLocks::Mutex::unlock() {
  uint32_t previous = word.exchange(0, cpp::MemoryOrder::RELEASE);
  if (!previous || previous > 2)
    __builtin_trap();
  if (previous == 2 && raw_syscall(SYS_futex, reinterpret_cast<long>(&word),
                                   FUTEX_WAKE_PRIVATE, 1) < 0)
    __builtin_trap();
}

LoaderLocks::Session::Session(LoaderLocks &owner, LoaderCancellation hooks)
    : locks(owner), cancellation(hooks) {
  if (!locks.fork_recovery.allows_loader()) {
    failure = -ENOTSUP;
    return;
  }
  if (!hooks.enter || !hooks.leave) {
    failure = -EINVAL;
    return;
  }
  failure = cancellation.enter(&saved);
  if (failure)
    return;
  suppressed = true;
  // Close admission atomically with fork's zero-session check. The
  // parent opens the gate again without waiting for blocked entrants.
  uint64_t count = locks.sessions.load();
  for (;;) {
    if (count == FORKING) {
      raw_syscall(SYS_sched_yield);
      count = locks.sessions.load();
      continue;
    }
    if (count == FORKING - 1)
      __builtin_trap();
    if (locks.sessions.compare_exchange_weak(count, count + 1))
      break;
  }
  tid = raw_syscall(SYS_gettid);
  if (tid <= 0)
    failure = tid < 0 ? tid : -EINVAL;
}

long LoaderLocks::prepare_fork(bool *quiescent) {
  if (quiescent)
    *quiescent = false;
  if (!fork_recovery.allows_loader())
    return -ENOTSUP;
  long tid = raw_syscall(SYS_gettid);
  if (tid <= 0)
    return tid < 0 ? tid : -EINVAL;
  // A constructor cannot fork a half-completed same-owner transaction.
  if (mutation_owner.load(cpp::MemoryOrder::ACQUIRE) == tid)
    return -EDEADLK;
  // User constructors can wait for the forking thread. Do not wait for their
  // transaction, or copy detached work whose owner may disappear in the child.
  if (!mutation.try_lock())
    return -EAGAIN;
  uint64_t expected = 0;
  if (!sessions.compare_exchange_strong(expected, FORKING)) {
    mutation.unlock();
    return -EAGAIN;
  }
  if (!registry.try_lock()) {
    sessions.store(0);
    mutation.unlock();
    return -EAGAIN;
  }
  mutation_depth = 1;
  mutation_owner.store(tid, cpp::MemoryOrder::RELEASE);
  fork_quiescent = true;
  if (quiescent)
    *quiescent = fork_quiescent;
  return 0;
}

void LoaderLocks::finish_fork(bool child, bool resume) {
  if (!mutation_owner.load(cpp::MemoryOrder::RELAXED) || mutation_depth != 1)
    __builtin_trap();
  if (!child &&
      mutation_owner.load(cpp::MemoryOrder::RELAXED) != raw_syscall(SYS_gettid))
    __builtin_trap();
  if (sessions.load() != FORKING)
    __builtin_trap();
  mutation_depth = 0;
  mutation_owner.store(0, cpp::MemoryOrder::RELEASE);
  if (child) {
    if (resume && !fork_quiescent)
      __builtin_trap();
    // Without a quiescent single-thread snapshot, retain the exec/_exit-only
    // boundary. Never clear copied tickets or readers to manufacture safety.
    fork_recovery = internal::ForkRecovery::child(resume, fork_quiescent);
    // The copied wait queues name vanished threads. Do not wake/unlock them.
    arena.reset_after_fork();
    registry.reset_after_fork();
    mutation.reset_after_fork();
  } else {
    registry.unlock();
    mutation.unlock();
  }
  sessions.store(0);
}

uint64_t LoaderLocks::Session::detach_resolver() {
  if (top || !suppressed || failure || !cancellation.leave_resolver ||
      !locks.sessions.fetch_sub(1, cpp::MemoryOrder::ACQ_REL))
    __builtin_trap();
  suppressed = false;
  return saved;
}

LoaderLocks::Session::~Session() noexcept(false) {
  if (top)
    __builtin_trap();
  if (suppressed) {
    if (!locks.sessions.fetch_sub(1, cpp::MemoryOrder::ACQ_REL))
      __builtin_trap();
    if (cancellation.leave(saved))
      __builtin_trap();
  }
}

LoaderLocks::Guard::Guard(Session &scope, Kind requested)
    : session(scope), kind(requested), previous_rank(scope.rank),
      failure(scope.error()) {
  if (failure)
    return;
  if (!session.locks.fork_recovery.allows_loader()) {
    failure = -ENOTSUP;
    return;
  }
  if (kind == Kind::None || kind > Kind::Arena || kind < previous_rank ||
      (kind == previous_rank && kind != Kind::Mutation)) {
    failure = -EDEADLK;
    return;
  }
  LoaderLocks &locks = session.locks;
  if (kind == Kind::Mutation) {
    if (locks.mutation_owner.load(cpp::MemoryOrder::ACQUIRE) == session.tid) {
      if (locks.mutation_depth == ~uint64_t(0)) {
        failure = -EOVERFLOW;
        return;
      }
      ++locks.mutation_depth;
    } else {
      failure = locks.mutation.lock();
      if (failure)
        return;
      locks.mutation_depth = 1;
      locks.mutation_owner.store(session.tid, cpp::MemoryOrder::RELEASE);
    }
  } else {
    if (kind == Kind::Registry && locks.registry_owner.load() == session.tid) {
      failure = -EDEADLK;
      return;
    }
    failure = (kind == Kind::Registry ? locks.registry : locks.arena).lock();
    if (failure)
      return;
  }
  if (kind == Kind::Registry)
    locks.registry_owner.store(session.tid);
  previous = session.top;
  session.top = this;
  session.rank = kind;
  held = true;
}

LoaderLocks::Guard::~Guard() {
  if (!held)
    return;
  if (session.top != this)
    __builtin_trap();
  LoaderLocks &locks = session.locks;
  if (kind == Kind::Mutation) {
    if (locks.mutation_owner.load(cpp::MemoryOrder::RELAXED) != session.tid ||
        !locks.mutation_depth)
      __builtin_trap();
    if (--locks.mutation_depth == 0) {
      locks.mutation_owner.store(0, cpp::MemoryOrder::RELEASE);
      locks.mutation.unlock();
    }
  } else {
    if (kind == Kind::Registry)
      locks.registry_owner.store(0);
    (kind == Kind::Registry ? locks.registry : locks.arena).unlock();
  }
  session.top = previous;
  session.rank = previous_rank;
}

} // namespace loader
} // namespace LIBC_NAMESPACE_DECL
