//===-- Loader synchronization ----------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_LOADER_LINUX_LOCKS_H
#define LLVM_LIBC_LOADER_LINUX_LOCKS_H

#include "hdr/stdint_proxy.h"
#include "src/__support/CPP/atomic.h"
#include "src/__support/OSUtil/linux/fork_recovery.h"
#include "src/__support/OSUtil/linux/loader_services.h"

namespace LIBC_NAMESPACE_DECL {
namespace loader {

class LoaderLocks {
public:
  class Mutex {
    cpp::Atomic<uint32_t> word{0};

  public:
    bool try_lock();
    long lock();
    void unlock();
    void reset_after_fork() { word.store(0, cpp::MemoryOrder::RELAXED); }
  };

private:
  Mutex mutation, registry, arena;
  cpp::Atomic<long> mutation_owner{0}, registry_owner{0};
  static constexpr uint64_t FORKING = ~uint64_t(0);
  uint64_t mutation_depth = 0; // Accessed only by the owning thread.
  cpp::Atomic<uint64_t> sessions{0};
  bool fork_quiescent = false; // Protected by the fork mutation guard.
  // Only the surviving child writes this, before callbacks/signals resume.
  internal::ForkRecovery fork_recovery;

public:
  // The libc fork owner already masks signals and suppresses cancellation.
  // Acquire after user prepare callbacks and before any pthread registry lock.
  long prepare_fork(bool *quiescent = nullptr);
  // Resume only after libc proves a reconciled, sole-survivor snapshot.
  void finish_fork(bool child, bool resume = false);
  // Read-only callback ownership is narrower than resuming the loader. The
  // inherited published images remain frozen until exec or process exit.
  bool can_borrow_fork_callbacks() {
    return fork_recovery.is_child() && !fork_recovery.allows_loader() &&
           fork_quiescent && sessions.load(cpp::MemoryOrder::ACQUIRE) == 0;
  }
  enum class Kind { None, Mutation, Registry, Arena };
  class Guard;
  class Session {
    friend class Guard;
    LoaderLocks &locks;
    LoaderCancellation cancellation;
    uint64_t saved = 0;
    long tid = 0, failure = 0;
    bool suppressed = false;
    Kind rank = Kind::None;
    Guard *top = nullptr;

  public:
    Session(LoaderLocks &locks, LoaderCancellation cancellation);
    ~Session() noexcept(false);
    uint64_t detach_resolver();
    Session(const Session &) = delete;
    Session &operator=(const Session &) = delete;
    long error() const { return failure; }
    auto initializer_barrier() const { return cancellation.invoke_initializer; }
    auto finalizer_barrier() const { return cancellation.invoke_finalizer; }
    // A callback boundary must retain mutation serialization and cancellation
    // suppression, but never a short registry/arena guard.
    long callback_owner() const {
      return !failure && locks.fork_recovery.allows_loader() && suppressed &&
                     top && rank == Kind::Mutation
                 ? tid
                 : 0;
    }
    // Detached plans retain their code explicitly and invoke outside all
    // loader guards, including a mutation guard held by an outer session.
    long unlocked_callback_owner() const {
      return !failure && locks.fork_recovery.allows_loader() && suppressed &&
                     !top && rank == Kind::None &&
                     locks.mutation_owner.load() != tid
                 ? tid
                 : 0;
    }
    class Callback {
      Session &session;

    public:
      explicit Callback(Session &session, bool unlocked = false)
          : session(session) {
        if (!(unlocked ? session.unlocked_callback_owner()
                       : session.callback_owner()) ||
            bool(session.cancellation.begin_callback) !=
                bool(session.cancellation.end_callback))
          __builtin_trap();
        if (session.cancellation.begin_callback)
          session.cancellation.begin_callback();
      }
      ~Callback() {
        if (session.cancellation.end_callback)
          session.cancellation.end_callback();
      }
      Callback(const Callback &) = delete;
      Callback &operator=(const Callback &) = delete;
    };
  };

  class Guard {
    Session &session;
    Kind kind, previous_rank;
    Guard *previous = nullptr;
    bool held = false;
    long failure;

  public:
    Guard(Session &session, Kind kind);
    ~Guard();
    Guard(const Guard &) = delete;
    Guard &operator=(const Guard &) = delete;
    long error() const { return failure; }
  };

  // Mutation may span user constructors, with same-thread recursion. Registry
  // and arena guards must not span callbacks, public allocation or unwind.
  // Nested guards share their Session and release in reverse order. A nested
  // loader API may create a new Session only outside registry/arena guards.
  // No loader lock may be acquired under the pthread registry lock.
};

} // namespace loader
} // namespace LIBC_NAMESPACE_DECL
#endif
