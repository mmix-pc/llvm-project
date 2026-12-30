//===-- MMIX post-relocation startup --------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "hdr/signal_macros.h"
#include "loader/linux/startup.h"
#include "loader/linux/syscall.h"
#include "src/__support/CPP/new.h"
#include <sys/syscall.h>

using namespace LIBC_NAMESPACE::loader;
extern "C" void __llvm_libc_loader_bridge();
extern "C" void __llvm_libc_loader_restore_arithmetic(Address);

// BSS storage needs neither dynamic initialization nor a relocated pointer.
// Keep main metadata, graph and initializer completion state alive at handoff.
alignas(Startup) static unsigned char state[sizeof(Startup)];
static bool entered;
static Startup *startup;

extern "C" __attribute__((visibility("hidden"))) Address
__llvm_libc_loader_after_relocation(const InitialStack *stack,
                                    const ElfImage *self, Arena *bootstrap) {
  if (entered || !stack || !self || !bootstrap)
    fatal_startup();
  entered = true;
  startup = new (state)
      Startup(stack->value(AuxField::Pagesz),
              reinterpret_cast<Address>(&__llvm_libc_loader_bridge));
  // The self view is no longer needed after preparation. Finish all fallible
  // temporary releases before invoking any newly loaded code.
  if (startup->prepare(*stack, *self).error || bootstrap->reset() ||
      startup->prepare_runtime()) {
    startup->reset();
    bootstrap->reset();
    fatal_startup();
  }
  return startup->entry();
}

extern "C" __attribute__((visibility("hidden"))) Address
__llvm_libc_loader_main_tp() {
  return startup->thread_pointer();
}

// Called in a new activation after the assembly root has installed TP.
extern "C" __attribute__((visibility("hidden"))) void
__llvm_libc_loader_after_tls() {
  if ((startup->thread_pointer() && startup->adopt_runtime()) || startup->run())
    fatal_startup();
}

namespace LIBC_NAMESPACE_DECL {
namespace loader {
namespace {
// Copy before releasing a namespace lease. Diagnostics must never retain
// strings owned by a mapping that another thread can now close.
struct Missing {
  unsigned char text[512];
  size_t size = 0;
  void append(Bytes bytes) {
    size_t limit = size + 150;
    for (unsigned char byte : bytes) {
      if (size == limit || size == sizeof(text))
        return;
      text[size++] = byte;
    }
  }
  void capture(Bytes path, const DynamicInfo &info, Address index) {
    static constexpr unsigned char main[] = "<main>";
    static constexpr unsigned char prefix[] = "LLVM loader: unresolved ";
    append({prefix, sizeof(prefix) - 1});
    append(path.empty() ? Bytes(main, sizeof(main) - 1) : path);
    text[size++] = ':';
    Elf64_Sym symbol;
    Bytes name, version;
    if (info.symbol(index, symbol) && info.string(symbol.st_name, name))
      append(name);
    if (info.symbol_version(index, version) && !version.empty()) {
      text[size++] = '@';
      append(version);
    }
    text[size++] = '\n';
  }
  [[noreturn]] void fail() {
    if (size)
      raw_syscall(SYS_write, 2, reinterpret_cast<long>(text), size);
    fatal_startup();
  }
};
} // namespace
Address RuntimeAPI::bind(Address slot, Address arithmetic, uint64_t mask) {
  Missing failure;
  Address target = 0;
  uint64_t state;
  {
    LoaderLocks::Session session(locks, resolver_hooks);
    if (session.error())
      fatal_startup();
    {
      LoaderLocks::Guard writer(session, LoaderLocks::Kind::Registry);
      if (writer.error())
        fatal_startup();
      auto lease = scopes.acquire();
      auto *view = lease.get();
      if (!view)
        fatal_startup();
      for (auto *image : view->registry->images) {
        auto *jumps = image->jumps;
        size_t index;
        if (!jumps || image->tls.generation != jumps->generation ||
            !image->dynamic.slot_index(image->elf.load_bias(), slot, index))
          continue;
        auto *word = reinterpret_cast<Address *>(slot);
        Address current = __atomic_load_n(word, __ATOMIC_ACQUIRE);
        if (jumps->targets[index] || current != bridge) {
          if (current == jumps->targets[index] && jumps->providers[index])
            target = current;
          break;
        }
        DynamicRelocation record;
        if (!image->dynamic.jump(index, record))
          break;
        RuntimeScopes::Value value;
        if (RuntimeScopes::resolve_binding(*view, image, record.info >> 32,
                                           value) != SymbolError::None ||
            !value.symbol.function || value.symbol.address == bridge ||
            !jumps->publish(index, word, value.symbol.address, value.image)) {
          failure.capture(image->path, image->dynamic, record.info >> 32);
          break;
        }
        target = value.symbol.address;
        if (!__atomic_load_n(&jumps->pending, __ATOMIC_ACQUIRE))
          retirement_events.request();
        break;
      }
    }
    state = session.detach_resolver();
  }
  if (!target)
    failure.fail();
  __llvm_libc_loader_restore_arithmetic(arithmetic);
  resolver_hooks.leave_resolver(state, mask);
  return target;
}

Address StartupGraph::bind_fixed(Address slot) {
  size_t requester = 0;
  for (Node *node = head; node; node = node->scope_next, ++requester) {
    const DynamicInfo &info = *node->metadata();
    size_t i;
    if (!node->targets || !info.slot_index(node->image()->load_bias(), slot, i))
      continue;
    auto *word = reinterpret_cast<Address *>(slot);
    Address current = __atomic_load_n(word, __ATOMIC_ACQUIRE);
    Address &target = node->targets[i];
    if (target || current != bridge)
      return target == current ? target : 0;
    DynamicRelocation record;
    SymbolValue value;
    if (!info.jump(i, record))
      return 0;
    if (fixed_symbols.resolve(requester, record.info >> 32, value) !=
            SymbolError::None ||
        !value.function || value.address == bridge)
      return 0;
    target = value.address;
    __atomic_store_n(word, target, __ATOMIC_RELEASE);
    return target;
  }
  return 0;
}

Address Startup::bind(Address slot, Address arithmetic) {
  uint64_t full = ~uint64_t(0), saved;
  if (raw_syscall(SYS_rt_sigprocmask, SIG_BLOCK, reinterpret_cast<long>(&full),
                  reinterpret_cast<long>(&saved), sizeof(saved)))
    fatal_startup();
  Missing failure;
  if (auto *shared = runtime.state())
    return shared->interface().bind(slot, arithmetic, saved);
  long tid = raw_syscall(SYS_gettid);
  if (tid <= 0 || __atomic_load_n(&fixed_owner, __ATOMIC_ACQUIRE) == tid ||
      fixed_writer.lock())
    fatal_startup();
  __atomic_store_n(&fixed_owner, tid, __ATOMIC_RELEASE);
  Address result = graph.bind_fixed(slot);
  __atomic_store_n(&fixed_owner, 0, __ATOMIC_RELEASE);
  fixed_writer.unlock();
  if (!result) {
    for (auto *node = graph.scope(); node; node = node->next()) {
      size_t i;
      DynamicRelocation record;
      if (node->metadata()->slot_index(node->image()->load_bias(), slot, i) &&
          node->metadata()->jump(i, record)) {
        failure.capture(node->path(), *node->metadata(), record.info >> 32);
        break;
      }
    }
    failure.fail();
  }
  __llvm_libc_loader_restore_arithmetic(arithmetic);
  if (raw_syscall(SYS_rt_sigprocmask, SIG_SETMASK,
                  reinterpret_cast<long>(&saved), 0, sizeof(saved)))
    fatal_startup();
  return result;
}
} // namespace loader
} // namespace LIBC_NAMESPACE_DECL

extern "C" __attribute__((visibility("hidden"))) Address
__llvm_libc_loader_resolve(Address slot, Address arithmetic) {
  return startup->bind(slot, arithmetic);
}
