//===-- Resident runtime loading services ---------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "loader/linux/runtime_api.h"
#include "loader/linux/io.h"

namespace LIBC_NAMESPACE_DECL {
namespace loader {
long RuntimeAPI::run_startup(RuntimeInitializers::Batch &batch,
                             LoaderCancellation hooks) {
  LoaderLocks::Session session(locks, hooks);
  LoaderLocks::Guard guard(session, LoaderLocks::Kind::Mutation);
  if (guard.error())
    return guard.error();
  if (bridge && !resolver_hooks.enter) {
    if (!hooks.enter_resolver_masked || !hooks.leave_resolver || !hooks.enter ||
        !hooks.leave)
      return -EINVAL;
    // Startup::bind blocks signals before dispatching to the shared
    // resolver. Only that session can borrow the outer mask.
    resolver_hooks = hooks;
    resolver_hooks.enter = hooks.enter_resolver_masked;
  }
  return initializers.run(batch, session, stack, invoke);
}

long RuntimeAPI::finalize(LoaderCancellation hooks) {
  LoaderLocks::Session session(locks, hooks);
  const bool detached = session.unlocked_callback_owner();
  {
    LoaderLocks::Guard guard(session, LoaderLocks::Kind::Mutation);
    if (guard.error())
      return guard.error();
    if (long error = retirement.request_exit(session))
      return error;
    // exit() does not return to a constructor holding an outer mutation
    // guard. Finalize completed objects now; an ordinary retirement drain
    // must still wait until all mutation guards have been released.
    if (!detached)
      return initializers.finalize(session, finish);
  }
  return session.unlocked_callback_owner() ? retirement.drain(session, finish)
                                          : 0;
}

static long string_view(const char *text, Bytes &out,
                        size_t limit = __SIZE_MAX__) {
  if (!text)
    return EINVAL;
  size_t n = 0;
  while (n < limit && text[n])
    ++n;
  if (n == limit)
    return ENAMETOOLONG;
  if (!n)
    return EINVAL;
  out = {reinterpret_cast<const unsigned char *>(text), n};
  return 0;
}

long RuntimeAPI::Request::reset() {
  long error = initialization.abort();
  if (!error)
    error = scope.abort();
  if (!error)
    error = load.abort();
  return error;
}

long RuntimeAPI::open(const char *name, int flags, uintptr_t pc,
                      LoaderCancellation cancellation, uint64_t *out) {
  if (!out)
    return EINVAL;
  *out = 0;
  if (!valid_open_flags(static_cast<unsigned>(flags)))
    return EINVAL;
  Bytes path;
  if (name)
    if (long error = string_view(name, path, DependencySearch::PATH_CAPACITY))
      return error;
  LoaderLocks::Session session(locks, cancellation);
  LoaderLocks::Guard mutation(session, LoaderLocks::Kind::Mutation);
  if (mutation.error())
    return -mutation.error();
  auto *snapshot = scopes.snapshot();
  const ImageRegistry::Image *caller;
  if (!snapshot || !images.snapshot() ||
      RuntimeScopes::caller(*snapshot, pc, caller) != SymbolError::None)
    return EINVAL;
  if (long error = images.adopt_removal(*snapshot->registry))
    return -error;
  if (long error = refresh_queries())
    return error;
  if (pending) {
    long error = pending->reset();
    if (error)
      return -error;
  } else {
    // Reuse only after the graph, initializer records and any partial
    // retirement work have all dropped their references to this request.
    for (auto **link = &loads; *link; link = &(*link)->next) {
      auto *slot = *link;
      if (!slot->load.collected() || !slot->initialization.collected() ||
          retirement.references(slot->load))
        continue;
      *link = slot->next;
      slot->~Request();
      pending = new (slot) Request(page);
      break;
    }
    if (!pending) {
      void *storage;
      long error =
          resident.allocate(sizeof(Request), alignof(Request), storage);
      if (error)
        return -error;
      pending = new (storage) Request(page);
    }
  }
  auto *request = pending;
  long error;
  uint64_t token = 0;
  if (!name) {
    error = scopes.prepare_open(*snapshot->registry, nullptr, false,
                                request->scope, token);
    if (!error)
      error = scopes.prepare_unwind(request->scope);
    if (!error)
      error = scopes.publish(request->scope);
  } else {
    auto result = request->load.prepare(
        images, scopes, *caller, path, environment, flags & OpenGlobal,
        flags & OpenNoLoad, bridge, flags & OpenNow);
    error = result.cleanup_error ? result.cleanup_error : result.error;
    if (!error)
      error = initializers.prepare(*request->load.view()->registry,
                                   request->initialization);
    if (!error)
      error = queries.prepare(*request->load.view()->registry);
    if (!error && request->load.promoted()) {
      LoaderLocks::Guard writer(session, LoaderLocks::Kind::Registry);
      error = writer.error() ? writer.error() : request->load.commit(token);
      if (!error)
        retirement_events.request();
    } else if (!error)
      error = request->load.commit(token);
    if (!error && initializers.attach(request->initialization,
                                      *scopes.snapshot()->registry))
      fatal_startup(); // No fallible work or callback may split commit/attach.
  }
  if (error) {
    long query_cleanup = queries.abort();
    long cleanup = request->reset();
    return cleanup ? -cleanup : query_cleanup ? -query_cleanup : -error;
  }
  queries.publish();
  if (!name) {
    // Global namespace publication transferred its arena to the snapshot.
    request->~Request();
    pending = new (request) Request(page);
  } else {
    // A nested open during initialization needs an independent transaction.
    pending = nullptr;
    request->next = loads;
    loads = request;
    if (flags & OpenNoDelete)
      for (const auto &handle : scopes.snapshot()->handles)
        if (handle.token == token && !handle.global_namespace)
          handle.local->images[0]->ownership.pin();
    error = initializers.run(request->initialization, session, stack, invoke);
    if (error)
      return -error; // Process termination does not roll back user effects.
  }
  *out = token;
  return 0;
}

long RuntimeAPI::lookup(uint64_t handle, const char *name, uintptr_t pc,
                        LoaderCancellation cancellation, uintptr_t *out) {
  if (!out)
    return EINVAL;
  *out = 0;
  Bytes symbol;
  if (long error = string_view(name, symbol))
    return error;
  LoaderLocks::Session session(locks, cancellation);
  LoaderLocks::Guard mutation(session, LoaderLocks::Kind::Mutation);
  if (mutation.error())
    return -mutation.error();
  const auto *snapshot = scopes.snapshot();
  const ImageRegistry::Image *caller;
  if (!snapshot ||
      RuntimeScopes::caller(*snapshot, pc, caller) != SymbolError::None)
    return EINVAL;
  RuntimeScopes::Value result;
  SymbolError error;
  if (handle == LookupDefault)
    error = RuntimeScopes::lookup_default(*snapshot, caller, symbol, result);
  else if (handle == LookupNext)
    error = RuntimeScopes::lookup_next(*snapshot, caller, symbol, result);
  else {
    bool valid = false;
    for (const auto &candidate : snapshot->handles)
      valid |= candidate.token == handle;
    if (!valid)
      return EINVAL;
    error = RuntimeScopes::lookup(*snapshot, handle, symbol, result);
  }
  if (error != SymbolError::None)
    return ENOENT;
  if (!result.symbol.weak_zero && result.image &&
      !result.image->ownership.available_for_load())
    return EBUSY;
  if (result.symbol.tls) {
    if (!result.image || !tls.context || !tls.resolve)
      return ENOSYS;
    TLSIndex index{result.image->tls.module_id, result.symbol.address};
    void *address = tls.resolve(tls.context, &index);
    if (!address)
      fatal_startup(); // Same allocation/failure policy as GD/LD resolution.
    *out = reinterpret_cast<uintptr_t>(address);
  } else
    *out = result.symbol.address;
  return 0;
}

long RuntimeAPI::close(uint64_t handle, LoaderCancellation cancellation) {
  LoaderLocks::Session session(locks, cancellation);
  {
    LoaderLocks::Guard mutation(session, LoaderLocks::Kind::Mutation);
    if (mutation.error())
      return -mutation.error();
    if (long error = retirement.close(handle, session))
      return -error;
  }
  // A nested constructor owns an outer mutation guard. Leave its close queued;
  // never invoke detached finalizers while that guard is held.
  return session.unlocked_callback_owner() ? -collect(session) : 0;
}

long RuntimeAPI::collect(LoaderLocks::Session &session) {
  long error = retirement.drain(session, finish);
  if (error)
    return error;
  LoaderLocks::Guard guard(session, LoaderLocks::Kind::Mutation);
  if (guard.error())
    return guard.error();
  if (retirement.draining())
    return 0; // A recursive close belongs to the active callback owner's pass.
  if ((error = reclamation_scratch.reset()))
    return error;
  size_t count = 0;
  for (auto *request = loads; request; request = request->next)
    ++count;
  if (count > __SIZE_MAX__ / sizeof(RuntimeLoad *))
    return -EOVERFLOW;
  RuntimeLoad **owners = nullptr;
  if (count) {
    void *memory;
    error = reclamation_scratch.allocate(count * sizeof(RuntimeLoad *),
                                         alignof(RuntimeLoad *), memory);
    if (error)
      return error;
    owners = static_cast<RuntimeLoad **>(memory);
    size_t i = 0;
    for (auto *request = loads; request; request = request->next)
      owners[i++] = &request->load;
  }
  error = retirement.reclaim(images, {owners, count}, session);
  long cleanup = reclamation_scratch.reset();
  return error ? error : cleanup;
}

LoaderAPI RuntimeAPI::services() {
  return {this,
          [](void *context, const char *name, int flags, uintptr_t pc,
             LoaderCancellation cancellation, uint64_t *out) {
            return static_cast<RuntimeAPI *>(context)->open(name, flags, pc,
                                                            cancellation, out);
          },
          [](void *context, uint64_t handle, const char *name, uintptr_t pc,
             LoaderCancellation cancellation, uintptr_t *out) {
            return static_cast<RuntimeAPI *>(context)->lookup(
                handle, name, pc, cancellation, out);
          },
          [](void *context, uint64_t handle, LoaderCancellation cancellation) {
            return static_cast<RuntimeAPI *>(context)->close(handle, cancellation);
          }};
}

long RuntimeAPI::retain_image(uintptr_t dso, uintptr_t callback,
                              LoaderCancellation hooks, uint64_t *out,
                              bool process) {
  if (!out || *out || !callback || (process && !dso))
    return EINVAL;
  LoaderLocks::Session session(locks, hooks);
  LoaderLocks::Guard mutation(session, LoaderLocks::Kind::Mutation);
  if (mutation.error())
    return -mutation.error();
  const auto *view = scopes.snapshot();
  if (!view)
    return EINVAL;
  const ImageRegistry::Image *owners[2] = {};
  uintptr_t addresses[] = {dso ? dso : callback, callback};
  for (unsigned i = 0; i != 2; ++i) {
    for (const auto *image : view->registry->images) {
      Address address;
      if (addresses[i] >= image->elf.load_bias() &&
          image->elf.runtime_address(addresses[i] - image->elf.load_bias(), 1,
                                     i ? PF_X : PF_R, address)) {
        if (owners[i])
          return EINVAL;
        owners[i] = image;
      }
    }
    if (!owners[i])
      return ENOENT;
  }
  ImagePin *pin = pins;
  while (pin && pin->token)
    pin = pin->next;
  if (!pin) {
    void *memory;
    long error = resident.allocate(sizeof(ImagePin), alignof(ImagePin), memory);
    if (error)
      return -error;
    pin = new (memory) ImagePin;
    pin->next = pins;
    pins = pin;
  }
  uint64_t token;
  if (!pin_ids.reserve(1, token))
    return EOVERFLOW;
  for (unsigned i = 0; i != 2; ++i) {
    if (i && owners[i] == owners[0])
      continue;
    // Ticket slots die with the image, independent of the reusable pin.
    auto *arena = initializers.ownership_storage(owners[i]);
    long error = owners[i]->ownership.acquire(
        arena ? *arena : resident,
        process && !i ? ModuleOwnership::Kind::ProcessCallback
                      : ModuleOwnership::Kind::Runtime,
        pin->owners[i]);
    if (error) {
      if (i && pin->images[0]) {
        if (pin->images[0]->ownership.release(pin->owners[0]))
          __builtin_trap();
        pin->images[0] = nullptr;
      }
      return -error;
    }
    pin->images[i] = owners[i];
  }
  pin->token = *out = token;
  return 0;
}

long RuntimeAPI::retain_callback(uintptr_t dso, uintptr_t callback,
                                 LoaderCancellation hooks,
                                 LoaderCallbackKind kind,
                                 LoaderCallbackLease *out) {
  if (!out || out->token || out->borrowed_frozen_child || !callback ||
      (kind != LoaderCallbackKind::Process &&
       kind != LoaderCallbackKind::AtFork) ||
      (kind == LoaderCallbackKind::AtFork && dso))
    return EINVAL;
  if (kind == LoaderCallbackKind::AtFork && locks.can_borrow_fork_callbacks()) {
    const auto *view = scopes.snapshot();
    if (!view)
      return EINVAL;
    const ImageRegistry::Image *owner = nullptr;
    for (const auto *image : view->registry->images) {
      Address address;
      if (callback >= image->elf.load_bias() &&
          image->elf.runtime_address(callback - image->elf.load_bias(), 1,
                                     PF_X, address)) {
        if (owner)
          return EINVAL;
        owner = image;
      }
    }
    if (!owner)
      return ENOENT;
    if (owner->ownership.admission() != ModuleOwnership::State::Live)
      return EBUSY;
    // This is an explicit borrow, never a synthetic releasable pin. No writer
    // session, allocation or ownership mutation is allowed in this child.
    out->borrowed_frozen_child = true;
    return 0;
  }
  return retain_image(dso, callback, hooks, &out->token,
                      kind == LoaderCallbackKind::Process);
}

long RuntimeAPI::release_image(uint64_t token, LoaderCancellation hooks) {
  if (!token)
    return EINVAL;
  LoaderLocks::Session session(locks, hooks);
  LoaderLocks::Guard mutation(session, LoaderLocks::Kind::Mutation);
  if (mutation.error())
    return -mutation.error();
  for (ImagePin *pin = pins; pin; pin = pin->next) {
    if (pin->token != token)
      continue;
    for (unsigned i = 0; i != 2; ++i) {
      if (pin->images[i]) {
        if (pin->images[i]->ownership.release(pin->owners[i]))
          __builtin_trap();
        pin->images[i] = nullptr;
      }
    }
    pin->token = 0;
    return 0;
  }
  return EINVAL;
}

long RuntimeAPI::retain_signal(uintptr_t handler, uintptr_t restorer,
                               LoaderSignalLease *out) {
  if (!out || out->snapshot || out->images[0] || out->images[1] || !handler)
    return EINVAL;
  auto lease = scopes.acquire();
  if (!lease.get())
    return EINVAL;
  const ImageRegistry::Image *owners[2] = {};
  uintptr_t addresses[] = {handler, restorer};
  for (unsigned i = 0; i != 2; ++i) {
    if (!addresses[i])
      continue;
    for (const auto *image : lease.get()->registry->images) {
      Address address;
      if (addresses[i] >= image->elf.load_bias() &&
          image->elf.runtime_address(addresses[i] - image->elf.load_bias(), 1,
                                     PF_X, address)) {
        if (owners[i])
          return EINVAL;
        owners[i] = image;
      }
    }
    if (!owners[i])
      return ENOENT;
  }
  if (owners[1] == owners[0])
    owners[1] = nullptr;
  for (unsigned i = 0; i != 2; ++i) {
    if (!owners[i])
      continue;
    long error = owners[i]->ownership.retain_signal();
    if (error) {
      if (i)
        owners[0]->ownership.finish_signal(false);
      return -error;
    }
  }
  out->images[0] = owners[0];
  out->images[1] = owners[1];
  out->snapshot = lease.detach();
  return 0;
}

LoaderSignalAPI RuntimeAPI::signal_services() {
  return {this,
          [](void *p, uintptr_t handler, uintptr_t restorer,
             LoaderSignalLease *out) {
            return static_cast<RuntimeAPI *>(p)->retain_signal(handler, restorer,
                                                               out);
          },
          [](void *, LoaderSignalLease *lease, bool installed) {
            if (!lease || !lease->snapshot || !lease->images[0])
              __builtin_trap();
            for (auto *entry : lease->images)
              if (entry)
                static_cast<const ImageRegistry::Image *>(entry)
                    ->ownership.finish_signal(installed);
            RuntimeScopes::Lease::release_detached(lease->snapshot);
            *lease = {};
          }};
}

LoaderImageAPI RuntimeAPI::image_services() {
  return {this,
          [](void *p, uintptr_t dso, uintptr_t callback, LoaderCancellation c,
             uint64_t *out) {
            return static_cast<RuntimeAPI *>(p)->retain_image(dso, callback, c,
                                                              out);
          },
          [](void *p, uint64_t token, LoaderCancellation c) {
            return static_cast<RuntimeAPI *>(p)->release_image(token, c);
          },
          [](void *p, uintptr_t dso, uintptr_t callback, LoaderCancellation c,
             LoaderCallbackKind kind, LoaderCallbackLease *out) {
            return static_cast<RuntimeAPI *>(p)->retain_callback(
                dso, callback, c, kind, out);
          }};
}

long RuntimeAPI::refresh_queries() {
  long cleanup = scopes.collect_snapshots();
  if (cleanup && cleanup != -EBUSY)
    return -cleanup;
  cleanup = queries.collect_snapshots();
  if (cleanup && cleanup != -EBUSY)
    return -cleanup;
  const auto *view = scopes.snapshot();
  if (!view)
    return EINVAL;
  long error = queries.prepare(*view->registry);
  if (error)
    return -error;
  queries.publish();
  return 0;
}

long RuntimeAPI::address(uintptr_t addr, void *out, LoaderCancellation hooks) {
  if (!out)
    return EINVAL;
  LoaderLocks::Session session(locks, hooks);
  LoaderLocks::Guard mutation(session, LoaderLocks::Kind::Mutation);
  if (mutation.error())
    return -mutation.error();
  if (long error = refresh_queries())
    return error;
  auto lease = queries.acquire();
  long error =
      RuntimeQueries::address(*lease.get(), addr, *static_cast<Dl_info *>(out));
  // FIXME: Returned name/link-map pointers still lack handle-scoped ownership.
  if (!error)
    lease.pin();
  return error;
}

long RuntimeAPI::info(uint64_t token, int request, void *out,
                      LoaderCancellation hooks) {
  if (!out)
    return EINVAL;
  LoaderLocks::Session session(locks, hooks);
  LoaderLocks::Guard mutation(session, LoaderLocks::Kind::Mutation);
  if (mutation.error())
    return -mutation.error();
  const auto *view = scopes.snapshot();
  const ImageRegistry::Image *image = nullptr;
  if (view)
    for (const auto &handle : view->handles)
      if (handle.token == token) {
        image = handle.global_namespace ? view->registry->images[0]
                                        : handle.local->images[0];
        break;
      }
  if (!image || (request != InfoLinkMap && request != InfoTLSModid &&
                 request != InfoTLSData))
    return EINVAL;
  if (long error = refresh_queries())
    return error;
  const auto *record = RuntimeQueries::record(*queries.snapshot(), image);
  if (!record)
    return EINVAL;
  if (request == InfoLinkMap) {
    auto lease = queries.acquire();
    lease.pin();
    *static_cast<link_map **>(out) = const_cast<link_map *>(&record->map);
  } else if (request == InfoTLSModid)
    *static_cast<size_t *>(out) =
        image->elf.tls_header() ? image->tls.module_id : 0;
  else {
    if (image->elf.tls_header() && !peek_tls)
      return ENOSYS;
    *static_cast<void **>(out) =
        image->elf.tls_header() ? peek_tls(tls.context, &image->tls) : nullptr;
  }
  return 0;
}

long RuntimeAPI::iterate(int (*callback)(void *, void *), void *argument,
                         LoaderCancellation hooks, int *result,
                         LoaderQueryLease *owner) {
  if (!callback || !result || !owner || owner->token || owner->release)
    return EINVAL;
  *result = 0;
  const RuntimeQueries::Snapshot *view;
  RuntimeQueries::Lease query_lease;
  // No loader lock spans callbacks; libc retains the cancellation policy.
  {
    LoaderLocks::Session session(locks, hooks);
    LoaderLocks::Guard mutation(session, LoaderLocks::Kind::Mutation);
    if (mutation.error())
      return -mutation.error();
    if (long error = refresh_queries())
      return error;
    query_lease = queries.acquire();
    view = query_lease.get();
    owner->release = RuntimeQueries::Lease::release_detached;
    owner->token = query_lease.detach();
  }
  // The libc caller releases on return or unwind; the interpreter has no EH.
  for (const auto &record : view->records) {
    dl_phdr_info info;
    if (long error = RuntimeQueries::phdr_info(*view, record, tls.context,
                                               peek_tls, info))
      return error;
    *result = callback(&info, argument);
    if (*result)
      break;
  }
  return 0;
}

LoaderProcessAPI RuntimeAPI::process_services() {
  return {this,
          [](void *p, bool *quiescent) {
            return -static_cast<RuntimeAPI *>(p)->locks.prepare_fork(quiescent);
          },
          [](void *p, bool child, bool resume) {
            static_cast<RuntimeAPI *>(p)->locks.finish_fork(child, resume);
          }};
}

LoaderQueryAPI RuntimeAPI::query_services() {
  return {this,
          [](void *p, uintptr_t a, void *out, LoaderCancellation c) {
            return static_cast<RuntimeAPI *>(p)->address(a, out, c);
          },
          [](void *p, uint64_t h, int r, void *out, LoaderCancellation c) {
            return static_cast<RuntimeAPI *>(p)->info(h, r, out, c);
          },
          [](void *p, int (*f)(void *, void *), void *a, LoaderCancellation c,
             int *out, LoaderQueryLease *lease) {
            return static_cast<RuntimeAPI *>(p)->iterate(f, a, c, out, lease);
          }};
}

} // namespace loader
} // namespace LIBC_NAMESPACE_DECL
