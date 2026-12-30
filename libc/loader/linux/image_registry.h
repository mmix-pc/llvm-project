//===-- Resident image registry ---------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_LOADER_LINUX_IMAGE_REGISTRY_H
#define LLVM_LIBC_LOADER_LINUX_IMAGE_REGISTRY_H

#include "loader/linux/arena.h"
#include "loader/linux/dynamic.h"
#include "loader/linux/io.h"
#include "loader/linux/module_ownership.h"
#include "loader/linux/search.h"
#include "loader/linux/tls_layout.h"

namespace LIBC_NAMESPACE_DECL {
namespace loader {

// Zero is reserved. Exhaustion never wraps into an earlier identity.
class RegistrySequence {
  uint64_t next = 1;

public:
  bool can_reserve(uint64_t count) const {
    return next && count && count - 1 <= ~uint64_t(0) - next;
  }
  bool reserve(uint64_t count, uint64_t &first);
};

class ImageRegistry {
  struct Storage;
public:
  struct Image;
  struct Binding {
    const Image *provider;
    const Binding *next;
  };
  // The candidate list and cells belong to the requesting image's batch.
  // The registry writer publishes each exact edge before its slot target.
  struct Jumps {
    Address bridge, generation;
    cpp::span<const Image *const> candidates;
    cpp::span<const Image *> providers;
    Address *targets;
    size_t pending;

    cpp::span<const Image *const> edges() const {
      if (__atomic_load_n(&pending, __ATOMIC_ACQUIRE))
        return candidates;
      return {providers.data(), providers.size()};
    }
    bool publish(size_t i, Address *word, Address address,
                 const Image *provider) {
      Address observed = __atomic_load_n(word, __ATOMIC_ACQUIRE);
      if (observed != bridge || targets[i])
        return observed == address && targets[i] == address &&
               providers[i] == provider;
      providers[i] = provider;
      targets[i] = address;
      __atomic_store_n(word, address, __ATOMIC_RELEASE);
      __atomic_sub_fetch(&pending, 1, __ATOMIC_RELEASE);
      return true;
    }
  };
  struct Image {
    ElfImage elf;
    StartupTLSModule tls;
    bool startup;
    mutable ModuleOwnership ownership{tls.module_id, tls.generation, startup};
    bool discovered = false, identity_known = false;
    FileIdentity identity{};
    Bytes path{};
    // Deep-copied search metadata, not a code-lifetime edge to the requester.
    cpp::span<const SearchObject> ancestry{};
    cpp::span<const Image *const> dependencies{};
    // Written only in the private transaction, before relocation completes.
    mutable const Binding *bindings = nullptr;
    // Validated before publication; borrowed bytes share this image's lifetime.
    // Scope snapshots must not repeat whole-image relocation validation.
    DynamicInfo dynamic{};
    mutable Jumps *jumps = nullptr;
    cpp::span<const Image *const> jump_edges() const {
      return jumps ? jumps->edges() : cpp::span<const Image *const>{};
    }
    const DynamicInfo *metadata() const {
      return dynamic.is_valid() ? &dynamic : nullptr;
    }
  };
  // Indices refer to the complete candidate snapshot (old images first).
  // Parent is the first-discovery ancestor, never a dependency back-edge.
  struct Discovery {
    bool identity_known = false;
    FileIdentity identity{};
    Bytes path{};
    size_t parent = ~size_t(0);
    cpp::span<const size_t> dependencies{};
    // Optional admitted metadata for the exact input ElfImage. The image's
    // immutable backing must outlive the published registry record.
    const DynamicInfo *metadata = nullptr;
  };
  struct Snapshot {
    uint64_t generation;
    cpp::span<const Image *const> images;
    bool same_images(const Snapshot &other) const {
      if (generation != other.generation || images.size() != other.images.size())
        return false;
      for (size_t i = 0; i < images.size(); ++i)
        if (images[i] != other.images[i])
          return false;
      return true;
    }
    const Image *find(uint64_t id, uint64_t module_generation) const;
    // Caller holds mutation serialization. Explicit roots supplement permanent
    // roots and external ownership tickets. Edges are not reference-counted:
    // unreachable cycles belong to the returned set together. Finalization
    // may ignore owner-local process callbacks, which it must drain itself;
    // physical retirement always includes every ticket. Does not retire
    // or unmap; storage belongs to scratch and must not escape its lifetime.
    long reclaimable(Arena &scratch, cpp::span<const Image *const> roots,
                     cpp::span<const Image *const> &out,
                     bool for_finalization = false) const;
    // Prepare an independent discovery view. Descriptor ownership and the
    // admission transition stay with the serialized publication coordinator.
    long without(Arena &, cpp::span<const Image *const> removed,
                 Snapshot *&out) const;
  };
  class Transaction {
    friend class ImageRegistry;
    enum class State {
      Empty,
      Prepared,
      Relocated,
      TLSReady,
      Protected,
      Published,
      Aborting
    };
    Arena arena;
    Arena descriptors;
    Storage *storage = nullptr;
    State state = State::Empty;
    const ImageRegistry *owner = nullptr;
    uint64_t revision = 0;
    Snapshot *candidate = nullptr;

  public:
    explicit Transaction(size_t page_size)
        : arena(page_size), descriptors(page_size) {}
    Transaction(const Transaction &) = delete;
    Transaction &operator=(const Transaction &) = delete;
    const Snapshot *view() const;
    // The transaction coordinator attests completed operations, in order.
    // These methods do not themselves relocate, allocate TLS or mprotect.
    bool mark_relocated();
    bool mark_tls_ready();
    bool mark_protected();
    // Explicit lifetime: abort unpublished storage before destroying this
    // object. Published storage is process-owned and cannot be reset here. On
    // failed cleanup, retain the arena and refuse reuse until another abort
    // succeeds.
    long abort();
  };

private:
  struct Storage {
    Arena arena;
    cpp::span<Image> records;
    Storage *next = nullptr;
    bool detached = false;
    explicit Storage(size_t page) : arena(page) {}
  };
  size_t page;
  Arena resident;
  Storage *batches = nullptr;
  RegistrySequence ids, generations;
  const Snapshot *current = nullptr;
  RetirementEvents *events;
  Arena discarded;
  Snapshot compact{0, {}};
  const Image **compact_entries = nullptr;
  size_t capacity = 0;
  // A compact view can retain its address across distinct publications.
  uint64_t revision = 0;

public:
  explicit ImageRegistry(size_t page_size, RetirementEvents *events = nullptr)
      : page(page_size), resident(page_size), events(events),
        discarded(page_size) {}
  ImageRegistry(const ImageRegistry &) = delete;
  ImageRegistry &operator=(const ImageRegistry &) = delete;
  // Caller serializes ALL access. Concurrent publication is not provided by
  // this component. ELF byte views and mappings must outlive published records.
  // The first batch is main-first startup order. Later batches contain new
  // shared images only; file-identity deduplication belongs to graph discovery.
  // Startup uses the existing layout planner; late records have no TP offset.
  // Optional discovery metadata is deep-copied, including cyclic dependency
  // edges. Runtime graph discovery requires it for every resident image.
  long prepare(Transaction &, cpp::span<const ElfImage *const> images,
               cpp::span<const Discovery> discovery = {});
  // Allocate exact provider storage and hold the initial candidate set
  // while any slot is pending. Only used on fresh image records.
  long prepare_jumps(Transaction &, const Image &, Address bridge,
                     cpp::span<const Image *const> candidates);
  // Retain the actual eager binding, not a later lookup result. Both ends must
  // belong to this candidate; only new requesters may be modified. Repeated
  // resolver preflight/write visits are allocation-free after the first edge.
  long record_binding(Transaction &, const Image *requester,
                      const Image *provider);
  long publish(Transaction &);
  bool can_publish(const Transaction &) const;
  const Snapshot *snapshot() const { return current; }
  // Writer-only synchronization after scope removal; copy before freeing a
  // publication batch. Requires a subset of the current image set.
  long adopt_removal(const Snapshot &);
  // Only called after reader drain and mark_reclaimed for affected images.
  // A late batch owns its descriptors until the last image is reclaimed.
  // Only numeric identities survive retirement and they are never reissued.
  long collect_reclaimed();
};

} // namespace loader
} // namespace LIBC_NAMESPACE_DECL
#endif
