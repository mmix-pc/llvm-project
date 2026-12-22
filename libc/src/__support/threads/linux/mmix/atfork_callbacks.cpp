//===-- MMIX Linux fork callback phases -----------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#include "atfork_callbacks.h"
#include "hdr/errno_macros.h"
#include "src/__support/threads/raw_mutex.h"
#ifdef LIBC_MMIX_SHARED_STARTUP
#include "callback_ownership.h"
#endif
namespace LIBC_NAMESPACE_DECL {
namespace mmix {
namespace {
struct Triple {
  ForkCallback *prepare = nullptr, *parent = nullptr, *child = nullptr;
#ifdef LIBC_MMIX_SHARED_STARTUP
  loader::LoaderCallbackLease leases[3] = {};
#endif
};
struct Registry {
  alignas(8) RawMutex mutex;
  Triple callbacks[32];
  size_t count = 0;
};
static LIBC_CONSTINIT Registry registry;
#ifdef LIBC_MMIX_SHARED_STARTUP
// The phase belongs to the calling thread: a recoverable child handler can
// create other threads, which must not inherit its registration permission.
static LIBC_CONSTINIT LIBC_THREAD_LOCAL bool child_callbacks_active = false;
class ChildCallbackPhase {
  bool child, previous = false;

public:
  explicit ChildCallbackPhase(bool child) : child(child) {
    if (child) {
      previous = child_callbacks_active;
      child_callbacks_active = true;
    }
  }
  ~ChildCallbackPhase() {
    if (child)
      child_callbacks_active = previous;
  }
};
#endif
} // namespace
bool register_fork_callbacks(ForkCallback *prepare, ForkCallback *parent,
                             ForkCallback *child) {
  Triple pending{prepare, parent, child};
#ifdef LIBC_MMIX_SHARED_STARTUP
  CallbackOwnershipScope scope;
  ForkCallback *callbacks[] = {prepare, parent, child};
  for (unsigned i = 0; i != 3; ++i) {
    if (callbacks[i] && retain_shared_fork_callback(
                            reinterpret_cast<uintptr_t>(callbacks[i]),
                            child_callbacks_active, &pending.leases[i])) {
      while (i)
        if (auto pin = pending.leases[--i].token)
          if (release_shared_tls_destructor(pin))
            __builtin_trap();
      return false;
    }
  }
#endif
  registry.mutex.lock();
  bool accepted = registry.count != 32;
  if (accepted)
    registry.callbacks[registry.count++] = pending;
  registry.mutex.unlock();
#ifdef LIBC_MMIX_SHARED_STARTUP
  // No unregister API: accepted registrations retain their code for the
  // process lifetime. An exec-only child's explicit borrowed lease instead
  // relies on its frozen image set, which cannot be unloaded before exec/_exit.
  if (!accepted)
    for (auto lease : pending.leases)
      if (lease.token && release_shared_tls_destructor(lease.token))
        __builtin_trap();
#endif
  return accepted;
}
size_t prepare_fork_callbacks() {
  registry.mutex.lock();
  size_t count = registry.count;
  registry.mutex.unlock();
  // Published entries are immutable. Later registrations belong to later forks.
  for (size_t i = count; i; --i)
    if (auto *callback = registry.callbacks[i - 1].prepare)
      callback();
  return count;
}
bool try_lock_fork_callbacks() { return registry.mutex.try_lock(); }
void unlock_fork_callbacks() { registry.mutex.unlock(); }
int lock_empty_fork_callbacks() {
  if (!try_lock_fork_callbacks())
    return EAGAIN;
  if (!registry.count)
    return 0;
  registry.mutex.unlock();
  return ENOTSUP;
}
void finish_fork_callbacks(size_t count, bool child, bool locked) {
  if (child && !locked)
    __builtin_trap();
  if (locked)
    registry.mutex.unlock();
#ifdef LIBC_MMIX_SHARED_STARTUP
  ChildCallbackPhase phase(child);
#endif
  // Prepared entries are immutable. A failed nonblocking admission may run
  // its parent callbacks without acquiring or releasing a peer's registration
  // lock; later entries never belong to this fork's snapshot.
  for (size_t i = 0; i < count; ++i) {
    auto *callback =
        child ? registry.callbacks[i].child : registry.callbacks[i].parent;
    if (callback)
      callback();
  }
}
} // namespace mmix
} // namespace LIBC_NAMESPACE_DECL
