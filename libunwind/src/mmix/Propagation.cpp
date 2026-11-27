//===-- MMIX context-owned ordinary propagation
//----------------------------===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "Propagation.h"
#include "CursorLifetime.h"
#include <errno.h>
#include <libunwind.h>
#include <stdlib.h>
#include <unwind.h>

namespace {
struct Record {
  _Unwind_Exception *exception;
  Record *previous;
  bool landing;
  bool prepared;
};
struct State {
  static void *operator new(size_t, void *p) { return p; }
  Record *head = nullptr;
  unsigned missing = 0;
  unsigned changing = 0;
  _Unwind_Exception *terminal = nullptr;
  void (*finish)(void *) = nullptr;
};
thread_local State initial;
thread_local void *active;
State &state() {
  if (!active)
    active = &initial;
  return *static_cast<State *>(active);
}
Record *find(State &s, void *e) {
  for (auto *p = s.head; p; p = p->previous)
    if (p->exception == e)
      return p;
  return nullptr;
}
void pop(State &s, void *e) {
  if (auto *p = find(s, e)) {
    if (p != s.head)
      _Exit(127);
    s.head = p->previous;
    free(p);
  } else if (s.missing && !static_cast<_Unwind_Exception *>(e)->private_1) {
    --s.missing;
  }
}
} // namespace
extern "C" void __libunwind_mmix_propagation_callback_begin(void) {
  if (++state().changing == 0)
    _Exit(127);
}
extern "C" void __libunwind_mmix_propagation_callback_end(void) {
  if (!state().changing)
    _Exit(127);
  --state().changing;
}
extern "C" void __libunwind_mmix_propagation_enter(void *e) {
  auto &s = state();
  ++s.changing;
  if (find(s, e))
    _Exit(127);
  auto *p = static_cast<Record *>(malloc(sizeof(Record)));
  if (p) {
    *p = {static_cast<_Unwind_Exception *>(e), s.head, false, false};
    s.head = p;
  } else if (++s.missing == 0) {
    _Exit(127);
  }
  --s.changing;
}
extern "C" void __libunwind_mmix_propagation_landing(void *e) {
  if (auto *p = find(state(), e))
    p->landing = true;
}
extern "C" void __libunwind_mmix_propagation_takeover(void *e) {
  auto &s = state();
  if (s.terminal == e) {
    if (!s.finish || !s.head || s.head->previous || s.head->exception != e ||
        s.missing || s.changing)
      _Exit(127);
    s.finish(e);
    _Exit(127);
  }
}
extern "C" void __libunwind_mmix_propagation_resume(void *e) {
  __libunwind_mmix_propagation_takeover(e);
  if (auto *p = find(state(), e))
    p->landing = false;
}
extern "C" void __libunwind_mmix_propagation_catch(void *e) {
  auto &s = state();
  ++s.changing;
  pop(s, e);
  --s.changing;
}
extern "C" void __libunwind_mmix_propagation_abort(void *e) {
  __libunwind_mmix_propagation_catch(e);
}
// Private matched-provider protocol. Storage and ordered exception identity
// belong to libunwind. The masked libc gateway only selects the active pointer.
extern "C" intptr_t __libunwind_mmix_propagation_v1(unsigned op,
                                                    void *argument) {
  auto &s = state();
  switch (op) {
  case 0:
    return sizeof(State);
  case 1:
    return alignof(State);
  case 2:
    new (argument) State{};
    return 0;
  case 3:
    return reinterpret_cast<intptr_t>(&active);
  case 4: {
    auto &v = argument ? *static_cast<State *>(argument) : s;
    return (v.head ? 1 : 0) |
           ((v.changing || v.terminal || (v.head && !v.head->landing)) ? 2
                                                                       : 0) |
           (v.missing ? 4 : 0);
  }
  case 5: { // Count matching exception classes without exposing native headers.
    auto *filter = static_cast<const uint64_t *>(argument);
    intptr_t count = 0;
    for (auto *p = s.head; p; p = p->previous)
      count += (p->exception->exception_class & filter[0]) == filter[1];
    return count;
  }
  case 6: { // Arm takeover at the outermost propagation, not an inner catch.
    if (!s.head || s.missing || s.changing || s.terminal)
      return EBUSY;
    auto *p = s.head;
    while (p->previous)
      p = p->previous;
    s.terminal = p->exception;
    s.finish = reinterpret_cast<void (*)(void *)>(argument);
    return 0;
  }
  case 7: // Retire identity before ABI disposal callbacks can reuse storage.
    if (!s.terminal || s.terminal != argument || !s.head ||
        s.head->exception != argument || s.head->previous)
      _Exit(127);
    ++s.changing;
    pop(s, argument);
    s.terminal = nullptr;
    s.finish = nullptr;
    --s.changing;
    return 0;
  case 10: { // ABI-owned foreign callback leases, transactionally prepared.
    struct Hooks {
      intptr_t (*prepare)(void *);
      void (*undo)(void *);
    };
    auto *hooks = static_cast<Hooks *>(argument);
    for (auto *p = s.head; p; p = p->previous)
      p->prepared = false;
    for (auto *p = s.head; p; p = p->previous) {
      intptr_t result = hooks->prepare(p->exception);
      if (result < 0) {
        for (auto *q = s.head; q; q = q->previous)
          if (q->prepared) {
            hooks->undo(q->exception);
            q->prepared = false;
          }
        return result;
      }
      p->prepared = result != 0;
    }
    return 0;
  }
  case 11: {
    auto undo = reinterpret_cast<void (*)(void *)>(argument);
    for (auto *p = s.head; p; p = p->previous)
      if (p->prepared) {
        undo(p->exception);
        p->prepared = false;
      }
    return 0;
  }
  case 12: {
#ifdef _LIBUNWIND_MMIX_STARTUP_IMAGES
    // Borrow identity from this registered backtrace cursor. This does not
    // allocate a public loader-query snapshot or require a main pathname.
    auto *q = static_cast<uintptr_t *>(argument);
    void *previous =
        __libunwind_mmix_cursor_query_enter(reinterpret_cast<void *>(q[0]));
    MMIXUnwindImage image{};
    bool owned = false;
    bool found = mmixFindCursorImage(q[1], image, owned);
    __libunwind_mmix_cursor_query_leave(previous);
    if (!found)
      return ENOTSUP;
    if (!owned) {
      __libunwind_mmix_release_startup_image(image.token);
      return ENOTSUP;
    }
    q[2] = image.phdr_address;
    return 0;
#else
    return ENOTSUP;
#endif
  }
  case 13: {
    struct Walk {
      _Unwind_Trace_Fn callback;
      void *argument;
    };
    auto *walk = static_cast<Walk *>(argument);
    unw_context_t context;
    unw_cursor_t cursor;
    MMIXCursorLifetime owner{};
    __libunwind_mmix_cursor_begin(&owner, &cursor);
    _Unwind_Reason_Code result = _URC_FATAL_PHASE1_ERROR;
    if (unw_getcontext(&context) == UNW_ESUCCESS &&
        unw_init_local(&cursor, &context) == UNW_ESUCCESS) {
      for (;;) {
        int step = unw_step(&cursor);
        if (step <= 0) {
          result = step ? _URC_FATAL_PHASE1_ERROR : _URC_END_OF_STACK;
          break;
        }
        result = walk->callback(reinterpret_cast<_Unwind_Context *>(&cursor),
                                walk->argument);
        if (result != _URC_NO_REASON)
          break;
      }
    }
    __libunwind_mmix_cursor_end(&owner);
    return result;
  }
  case 14:
    __libunwind_mmix_propagation_callback_begin();
    return 0;
  case 15:
    __libunwind_mmix_propagation_callback_end();
    return 0;
  default:
    return -1;
  }
}
