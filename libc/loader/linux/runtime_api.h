//===-- Runtime loading and retirement services -----------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_LOADER_LINUX_RUNTIME_API_H
#define LLVM_LIBC_LOADER_LINUX_RUNTIME_API_H

#include "loader/linux/runtime_initialization.h"
#include "loader/linux/runtime_load.h"
#include "loader/linux/runtime_queries.h"
#include "loader/linux/runtime_retirement.h"

namespace LIBC_NAMESPACE_DECL {
namespace loader {

// Post-adoption service owner. Registry, scopes, TLS, startup completion order,
// stack and search environment are already prepared and remain resident.
// Startup and late initialization share this mutation/finalization owner.
class RuntimeAPI {
  struct Request {
    RuntimeLoad load;
    RuntimeScopes::Transaction scope;
    RuntimeInitializers::Batch initialization;
    Request *next = nullptr;
    explicit Request(Address page)
        : load(page), scope(page), initialization(page) {}
    long reset();
  };
  Address page;
  Arena resident;
  LoaderLocks locks;
  Address bridge = 0;
  LoaderCancellation resolver_hooks{};
  ImageRegistry &images;
  RuntimeScopes &scopes;
  RuntimeInitializers &initializers;
  const InitialStack &stack;
  const SearchEnvironment &environment;
  StartupTLSResolver tls;
  Request *pending = nullptr;
  Request *loads = nullptr;
  // Close polls this queue at a callback-safe boundary. Release producers must
  // never run finalizers inline; asynchronous dispatch is a separate service.
  RetirementEvents retirement_events{nullptr, [](void *) {}};
  RuntimeQueries queries;
  RuntimeRetirement retirement;
  Arena reclamation_scratch;
  RuntimeQueries::PeekTLS peek_tls = nullptr;
  RuntimeInitializers::Invoker invoke;
  RuntimeInitializers::Finalizer finish;
  struct ImagePin {
    uint64_t token = 0;
    const ImageRegistry::Image *images[2] = {};
    ModuleOwnership::Token owners[2] = {};
    ImagePin *next = nullptr;
  };
  ImagePin *pins = nullptr;
  RegistrySequence pin_ids;
  long retain_image(uintptr_t, uintptr_t, LoaderCancellation, uint64_t *,
                    bool process = false);
  long release_image(uint64_t, LoaderCancellation);
  long retain_callback(uintptr_t, uintptr_t, LoaderCancellation,
                       LoaderCallbackKind, LoaderCallbackLease *);
  long retain_signal(uintptr_t, uintptr_t, LoaderSignalLease *);
  long open(const char *, int, uintptr_t, LoaderCancellation, uint64_t *);
  long lookup(uint64_t, const char *, uintptr_t, LoaderCancellation,
              uintptr_t *);
  long close(uint64_t, LoaderCancellation);
  long address(uintptr_t, void *, LoaderCancellation);
  long info(uint64_t, int, void *, LoaderCancellation);
  long iterate(int (*)(void *, void *), void *, LoaderCancellation, int *,
               LoaderQueryLease *);
  long refresh_queries();
  long collect(LoaderLocks::Session &);

public:
  RuntimeAPI(Address page, ImageRegistry &images, RuntimeScopes &scopes,
             RuntimeInitializers &initializers, const InitialStack &stack,
             const SearchEnvironment &environment, StartupTLSResolver tls,
             RuntimeInitializers::Invoker invoke = nullptr,
             RuntimeQueries::PeekTLS peek_tls = nullptr,
             r_debug *debug = nullptr,
             RuntimeInitializers::Finalizer finish = nullptr)
      : page(page), resident(page), images(images), scopes(scopes),
        initializers(initializers), stack(stack), environment(environment),
        tls(tls), queries(page, debug, &retirement_events),
        retirement(page, retirement_events, scopes, queries, initializers),
        reclamation_scratch(page), peek_tls(peek_tls), invoke(invoke),
        finish(finish) {}
  void install_bridge(Address entry) { bridge = entry; }
  Address bind(Address slot, Address arithmetic, uint64_t mask);
  LoaderAPI services();
  LoaderQueryAPI query_services();
  LoaderProcessAPI process_services();
  LoaderImageAPI image_services();
  LoaderSignalAPI signal_services();
  long run_startup(RuntimeInitializers::Batch &, LoaderCancellation);
  long finalize(LoaderCancellation);
  RuntimeQueries &query_metadata() { return queries; }
};

} // namespace loader
} // namespace LIBC_NAMESPACE_DECL
#endif
