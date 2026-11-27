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

extern "C" intptr_t __libunwind_mmix_propagation_v1(unsigned, void*);
extern "C" void* __cxa_mmix_begin_catch_impl(void*) noexcept;
extern "C" void __cxa_mmix_end_catch_impl();
extern "C" __attribute__((visibility("hidden"))) void __cxa_mmix_context_completed();
namespace __cxxabiv1 {
namespace {
struct FrameOwner {
  uint64_t lease;
  void* image;
  bool present;
  FrameOwner* next;
};
struct State {
  __cxa_eh_globals globals{};
  FrameOwner* frames     = nullptr;
  FrameOwner* checkpoint = nullptr;
  bool caught_prepared   = false;
  bool terminal_hold     = false;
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
intptr_t retain_foreign_exception(_Unwind_Exception* e) {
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
void undo_foreign_exception(_Unwind_Exception* e) {
  lock_registry();
  auto* owner = find_foreign(e);
  if (!owner)
    std::terminate();
  e->exception_cleanup = owner->cleanup;
  destroy_owner(owner);
  unlock_registry();
}

intptr_t prepare_propagation_callback(void* exception) {
  auto* e = static_cast<_Unwind_Exception*>(exception);
  return __isOurExceptionClass(e) ? 0 : retain_foreign_exception(e);
}
void undo_propagation_callback(void* exception) { undo_foreign_exception(static_cast<_Unwind_Exception*>(exception)); }
void release_frames(State& s, FrameOwner* stop) {
  while (s.frames != stop) {
    auto* p = s.frames;
    if (!p)
      _Exit(127);
    s.frames = p->next;
#ifdef _LIBCXXABI_MMIX_EXCEPTION_OWNERS
    if (__llvm_libc_mmix_release_exception_images(p->lease))
      _Exit(127);
#endif
    free(p);
  }
}
#ifdef _LIBCXXABI_MMIX_EXCEPTION_OWNERS
_Unwind_Reason_Code frame_walk(_Unwind_Trace_Fn callback, void* argument) {
  struct Walk {
    _Unwind_Trace_Fn callback;
    void* argument;
  } walk{callback, argument};
  return static_cast<_Unwind_Reason_Code>(__libunwind_mmix_propagation_v1(13, &walk));
}
void* frame_image(_Unwind_Context* cursor, uintptr_t pc) {
  uintptr_t query[] = {reinterpret_cast<uintptr_t>(cursor), pc, 0};
  if (__libunwind_mmix_propagation_v1(12, query))
    return nullptr;
  return reinterpret_cast<void*>(query[2]);
}
#endif
intptr_t prepare_frames(State& s) {
#ifdef _LIBCXXABI_MMIX_EXCEPTION_OWNERS
  struct Walk {
    State* state;
    int error;
  } walk{&s, 0};
  auto visit = [](_Unwind_Context* cursor, void* argument) {
    auto& walk   = *static_cast<Walk*>(argument);
    uintptr_t pc = _Unwind_GetIP(cursor);
    if (!pc)
      return _URC_NO_REASON;
    pc -= 4; // MMIX return PCs follow a four-byte instruction.
    void* image = frame_image(cursor, pc);
    if (!image) {
      walk.error = ENOENT;
      return _URC_FATAL_PHASE1_ERROR;
    }
    for (auto* p = walk.state->frames; p; p = p->next)
      if (p->image == image)
        return _URC_NO_REASON;
    auto* owner = static_cast<FrameOwner*>(malloc(sizeof(FrameOwner)));
    if (!owner) {
      walk.error = ENOMEM;
      return _URC_FATAL_PHASE1_ERROR;
    }
    *owner     = {0, image, false, nullptr};
    long error = __llvm_libc_mmix_retain_exception_images(reinterpret_cast<uintptr_t>(image), pc, &owner->lease);
    if (error) {
      free(owner);
      walk.error = static_cast<int>(error);
      return _URC_FATAL_PHASE1_ERROR;
    }
    owner->next        = walk.state->frames;
    walk.state->frames = owner;
    return _URC_NO_REASON;
  };
  lock_registry();
  auto result = frame_walk(visit, &walk);
  unlock_registry();
  if (walk.error)
    return -walk.error;
  if (result != _URC_END_OF_STACK)
    return -ENOTSUP;
#endif
  return 0;
}
void rollback_preparation(State& s) {
  if (s.caught_prepared)
    undo_foreign_exception(foreign_head(&s));
  s.caught_prepared = false;
  __libunwind_mmix_propagation_v1(11, reinterpret_cast<void*>(undo_propagation_callback));
  lock_registry();
  release_frames(s, s.checkpoint);
  unlock_registry();
}
void release_completed_frames();
intptr_t prepare_suspension(State& s) {
  release_completed_frames();
  s.checkpoint      = s.frames;
  s.caught_prepared = false;
  struct Hooks {
    intptr_t (*prepare)(void*);
    void (*undo)(void*);
  };
  Hooks hooks{prepare_propagation_callback, undo_propagation_callback};
  auto result = __libunwind_mmix_propagation_v1(10, &hooks);
  if (result < 0)
    return result;
  result = retain_foreign_exception(foreign_head(&s));
  if (result < 0) {
    rollback_preparation(s);
    return result;
  }
  s.caught_prepared = result != 0;
  if (__libunwind_mmix_propagation_v1(4, nullptr) & 1) {
    result = prepare_frames(s);
    if (result < 0) {
      rollback_preparation(s);
      return result;
    }
  }
  return 1; // The failure route must roll back this preparation checkpoint.
}
void release_completed_frames() {
  auto& s = *current();
  if (!s.frames || s.terminal_hold || s.globals.caughtExceptions || (__libunwind_mmix_propagation_v1(4, nullptr) & 1))
    return;
  lock_registry();
#ifdef _LIBCXXABI_MMIX_EXCEPTION_OWNERS
  // A handler can return into the same image after its exception is gone.
  // Drop only leases whose image is absent from the current stack. A failed
  // walk conservatively keeps every lease for the next lifecycle boundary.
  for (auto* p = s.frames; p; p = p->next)
    p->present = false;
  auto visit = [](_Unwind_Context* cursor, void* argument) {
    uintptr_t pc = _Unwind_GetIP(cursor);
    if (!pc)
      return _URC_NO_REASON;
    void* image = frame_image(cursor, pc - 4);
    if (!image)
      return _URC_FATAL_PHASE1_ERROR;
    auto& state = *static_cast<State*>(argument);
    for (auto* p = state.frames; p; p = p->next)
      if (p->image == image)
        p->present = true;
    return _URC_NO_REASON;
  };
  if (s.frames && frame_walk(visit, &s) == _URC_END_OF_STACK) {
    auto** link = &s.frames;
    while (*link) {
      auto* p = *link;
      if (p->present) {
        link = &p->next;
        continue;
      }
      *link = p->next;
      if (__llvm_libc_mmix_release_exception_images(p->lease))
        _Exit(127);
      free(p);
    }
  }
#else
  release_frames(s, nullptr);
#endif
  s.checkpoint = nullptr;
  unlock_registry();
}

} // namespace
namespace mmix {
void destroy_context_exception(void* object, decltype(__cxa_exception::exceptionDestructor) destructor) {
  __libunwind_mmix_propagation_v1(14, nullptr);
  destructor(object);
  __libunwind_mmix_propagation_v1(15, nullptr);
}
} // namespace mmix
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
    auto* s           = storage ? static_cast<State*>(storage) : current();
    unsigned flags    = (s->globals.caughtExceptions ? 1 : 0) | (s->frames ? 4 : 0);
    uint64_t filter[] = {get_vendor_and_language, kOurExceptionClass};
    auto propagating  = __libunwind_mmix_propagation_v1(5, filter);
    if (s->globals.uncaughtExceptions != propagating || registry_locked || cleanup_depth || !mmix::forced_catch_idle())
      flags |= 2;
    return flags;
  }
  case 5:
    return prepare_suspension(*static_cast<State*>(storage));
  case 6:
    rollback_preparation(*static_cast<State*>(storage));
    return 0;
  // Coordinated fork acquires this before allocator/loader locks. An unsafe
  // _Fork snapshot falls back to its existing exec/_exit child contract.
  case 7:
    return try_lock_registry() ? 0 : EAGAIN;
  case 8:
    unlock_registry();
    return 0;
  case 9:
    // The propagation identity has already been retired. Bypass the public
    // takeover entry while disposing its native or foreign exception.
    __cxa_mmix_begin_catch_impl(storage);
    __cxa_mmix_end_catch_impl();
    return 0;
  case 10:
    release_completed_frames();
    return 0;
  case 11:
    current()->terminal_hold = true;
    return 0;
  case 12: {
    // libc calls this after consuming the active root or after its entry
    // function returns. Only permanently resident runtime frames remain.
    auto& s         = *current();
    s.terminal_hold = false;
    lock_registry();
    release_frames(s, nullptr);
    s.checkpoint = nullptr;
    unlock_registry();
    return 0;
  }
  case 16: {
    // Coordinated fork already owns the registry lock; the child loader has
    // resumed before libc discards inactive contexts. No application callback
    // is invoked for these copied code leases.
    auto& s   = *static_cast<State*>(storage);
    bool held = registry_locked;
    if (!held)
      lock_registry();
    release_frames(s, nullptr);
    s.checkpoint = nullptr;
    if (!held)
      unlock_registry();
    return 0;
  }
  default:
    return -1;
  }
}
}
} // namespace __cxxabiv1

extern "C" __attribute__((visibility("hidden"))) void __cxa_mmix_context_completed() {
  __cxxabiv1::__cxa_mmix_context_v1(10, nullptr);
}
