//===-- MMIX context-owned caught exception globals -----------------------===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "../cxa_exception.h"
#include "ForcedCatch.h"
#include <errno.h>
#include <exception>
#include <new>
#include <stdint.h>
#include <stdlib.h>
extern "C" int __llvm_libc_mmix_context_register(intptr_t (*)(unsigned, void*)) __attribute__((weak));
#ifdef _LIBCXXABI_MMIX_EXCEPTION_OWNERS
extern "C" long __llvm_libc_mmix_retain_exception_images(uintptr_t, uintptr_t, uint64_t*);
extern "C" long __llvm_libc_mmix_release_exception_images(uint64_t);
#endif

namespace __cxxabiv1 {
namespace {
struct State {
  __cxa_eh_globals globals{};
};
// A foreign producer can take ownership after rethrow, release its original
// fiber stack, and delete the exception on another thread. The lease follows
// the exception, never a context's storage or a thread-local linked list.
struct ForeignOwner {
  _Unwind_Exception* exception;
  decltype(_Unwind_Exception::exception_cleanup) cleanup;
  uint64_t lease;
  ForeignOwner* next;
};
ForeignOwner* foreign_owners;
alignas(uintptr_t) uintptr_t foreign_lock;
constinit thread_local bool registry_locked;
constinit thread_local unsigned cleanup_depth;
static_assert(__atomic_always_lock_free(sizeof(uintptr_t), nullptr));
bool try_lock_registry() {
  uintptr_t expected = 0;
  if (!__atomic_compare_exchange_n(&foreign_lock, &expected, 1, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
    return false;
  registry_locked = true;
  return true;
}
void lock_registry() {
  while (!try_lock_registry()) {
  }
}
void unlock_registry() {
  registry_locked = false;
  __atomic_store_n(&foreign_lock, 0, __ATOMIC_RELEASE);
}
ForeignOwner* find_foreign(_Unwind_Exception* e) {
  for (auto* p = foreign_owners; p; p = p->next)
    if (p->exception == e)
      return p;
  return nullptr;
}
void destroy_owner(ForeignOwner* owner) {
  ForeignOwner** p = &foreign_owners;
  while (*p && *p != owner)
    p = &(*p)->next;
  if (!*p)
    std::terminate();
  *p = owner->next;
#ifdef _LIBCXXABI_MMIX_EXCEPTION_OWNERS
  if (owner->lease && __llvm_libc_mmix_release_exception_images(owner->lease))
    std::terminate();
#endif
  free(owner);
}
constinit thread_local State home;
constinit thread_local void* active = nullptr;
State* current() {
  if (!active)
    active = &home;
  return static_cast<State*>(active);
}
_Unwind_Exception* foreign_head(State* s) {
  for (auto* p = s->globals.caughtExceptions; p;) {
    if (!__isOurExceptionClass(&p->unwindHeader))
      return &p->unwindHeader;
    p = p->nextException;
  }
  return nullptr;
}
void foreign_cleanup(_Unwind_Reason_Code reason, _Unwind_Exception* e) {
  lock_registry();
  ForeignOwner* owner = find_foreign(e);
  if (!owner)
    std::terminate();
  auto cleanup         = owner->cleanup;
  e->exception_cleanup = cleanup;
  // Its address may be reused once the callback frees the exception. Keep the
  // lease published for fork, but stop matching this retired object identity.
  owner->exception = nullptr;
  unlock_registry();
  if (++cleanup_depth == 0)
    __builtin_trap();
  if (cleanup)
    cleanup(reason, e);
  --cleanup_depth;
  // Keep the owner published during the callback, including a fork from it.
  // The callback may free e; only the independent record is read afterwards.
  lock_registry();
  destroy_owner(owner);
  unlock_registry();
}
intptr_t retain_foreign(State* s) {
  auto* e = foreign_head(s);
  if (!e)
    return 0;
  lock_registry();
  if (find_foreign(e)) {
    unlock_registry();
    return 0;
  }
  auto* owner = static_cast<ForeignOwner*>(malloc(sizeof(ForeignOwner)));
  if (!owner) {
    unlock_registry();
    return -ENOMEM;
  }
  *owner = {e, e->exception_cleanup, 0, nullptr};
#ifdef _LIBCXXABI_MMIX_EXCEPTION_OWNERS
  auto callback = reinterpret_cast<uintptr_t>(owner->cleanup);
  if (callback) {
    if (long error = __llvm_libc_mmix_retain_exception_images(callback, callback, &owner->lease)) {
      free(owner);
      unlock_registry();
      return -error;
    }
  }
#endif
  owner->next          = foreign_owners;
  foreign_owners       = owner;
  e->exception_cleanup = foreign_cleanup;
  unlock_registry();
  return 1; // A failed handoff must undo this newly acquired ownership.
}
void undo_foreign(State* s) {
  auto* e = foreign_head(s);
  lock_registry();
  auto* owner = find_foreign(e);
  if (!owner)
    std::terminate();
  e->exception_cleanup = owner->cleanup;
  destroy_owner(owner);
  unlock_registry();
}

} // namespace
extern "C" {
_LIBCXXABI_FUNC_VIS intptr_t __cxa_mmix_context_v1(unsigned, void*);
_LIBCXXABI_FUNC_VIS __cxa_eh_globals* __cxa_get_globals() {
  auto* s = current();
  if (__llvm_libc_mmix_context_register && __llvm_libc_mmix_context_register(__cxa_mmix_context_v1))
    __builtin_trap(); // Exception globals are unavailable even to terminate().
  return &s->globals;
}
_LIBCXXABI_FUNC_VIS __cxa_eh_globals* __cxa_get_globals_fast() {
  auto* s = current();
  if (__llvm_libc_mmix_context_register && __llvm_libc_mmix_context_register(__cxa_mmix_context_v1))
    __builtin_trap(); // Exception globals are unavailable even to terminate().
  return &s->globals;
}
// Private versioned protocol: size, alignment, initialize, active slot,
// inspect. Inspection returns bit 0 for ownership and bit 1 for busy state.
// libc prepares storage before requesting initialization; the masked gateway
// writes the slot without calling into this provider or allocating storage.
_LIBCXXABI_FUNC_VIS intptr_t __cxa_mmix_context_v1(unsigned op, void* storage) {
  switch (op) {
  case 0:
    return sizeof(State);
  case 1:
    return alignof(State);
  case 2:
    new (storage) State{};
    return 0;
  case 3:
    current();
    return reinterpret_cast<intptr_t>(&active);
  case 4: {
    auto* s        = storage ? static_cast<State*>(storage) : current();
    unsigned flags = s->globals.caughtExceptions ? 1 : 0;
    if (s->globals.uncaughtExceptions || registry_locked || cleanup_depth || !mmix::forced_catch_idle())
      flags |= 2;
    return flags;
  }
  case 5:
    return retain_foreign(static_cast<State*>(storage));
  case 6:
    undo_foreign(static_cast<State*>(storage));
    return 0;
  // Coordinated fork acquires this before allocator/loader locks. An unsafe
  // _Fork snapshot falls back to its existing exec/_exit child contract.
  case 7:
    return try_lock_registry() ? 0 : EAGAIN;
  case 8:
    unlock_registry();
    return 0;
  default:
    return -1;
  }
}
}
} // namespace __cxxabiv1
