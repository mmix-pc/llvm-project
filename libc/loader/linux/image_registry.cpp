//===-- Resident runtime image registry -----------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "loader/linux/image_registry.h"
#include "hdr/errno_macros.h"
#include "loader/linux/dynamic.h"
#include "src/__support/CPP/new.h"

namespace LIBC_NAMESPACE_DECL {
namespace loader {

static bool same_image(const ElfImage &a, const ElfImage &b) {
  return a.load_bias() == b.load_bias() &&
         a.file_backed_bytes(a.table_address(), 1).data() ==
             b.file_backed_bytes(b.table_address(), 1).data();
}

bool RegistrySequence::reserve(uint64_t count, uint64_t &first) {
  if (!can_reserve(count))
    return false;
  first = next;
  uint64_t last = next + count - 1;
  next = last == ~uint64_t(0) ? 0 : last + 1;
  return true;
}

const ImageRegistry::Image *
ImageRegistry::Snapshot::find(uint64_t id, uint64_t module_generation) const {
  for (const Image *image : images)
    if (image->tls.module_id == id &&
        image->tls.generation == module_generation)
      return image;
  return nullptr;
}

long ImageRegistry::Snapshot::reclaimable(
    Arena &scratch, cpp::span<const Image *const> roots,
    cpp::span<const Image *const> &out, bool for_finalization) const {
  out = {};
  const size_t count = images.size();
  if (count > __SIZE_MAX__ / sizeof(Image *))
    return -EOVERFLOW;
  auto index = [&](const Image *image) {
    for (size_t i = 0; i < count; ++i)
      if (images[i] == image)
        return i;
    return count;
  };
  for (size_t i = 0; i < count; ++i) {
    const Image *image = images[i];
    if (!image || index(image) != i)
      return -EINVAL;
    for (const Image *dependency : image->dependencies)
      if (index(dependency) == count)
        return -EINVAL;
    for (const Image *candidate : image->jump_edges())
      if (index(candidate) == count)
        return -EINVAL;
    for (const Binding *edge = image->bindings; edge; edge = edge->next)
      if (index(edge->provider) == count)
        return -EINVAL;
  }
  for (const Image *root : roots)
    if (index(root) == count)
      return -EINVAL;
  if (!count)
    return 0;
  void *storage;
  long error = scratch.allocate(count, 1, storage);
  if (error)
    return error;
  auto *live = static_cast<unsigned char *>(storage);
  for (size_t i = 0; i < count; ++i)
    live[i] = 0;
  error = scratch.allocate(count * sizeof(Image *), alignof(Image *), storage);
  if (error)
    return error;
  auto **queue = static_cast<const Image **>(storage);
  size_t used = 0;
  auto mark = [&](const Image *image) {
    size_t i = index(image);
    if (!live[i]) {
      live[i] = 1;
      new (queue + used++) const Image *(image);
    }
  };
  for (const Image *image : images)
    if (image->ownership.is_permanent() ||
        image->ownership.owners() >
            (for_finalization ? image->ownership.owners(
                                    ModuleOwnership::Kind::ProcessCallback)
                              : 0))
      mark(image);
  for (const Image *root : roots)
    mark(root);
  // Each image enters the queue once, regardless of cycles or duplicate edges.
  for (size_t i = 0; i < used; ++i) {
    for (const Image *dependency : queue[i]->dependencies)
      mark(dependency);
    // A concurrent last binding can only narrow the set validated above.
    for (const Image *candidate : queue[i]->jump_edges())
      mark(candidate);
    for (const Binding *edge = queue[i]->bindings; edge; edge = edge->next)
      mark(edge->provider);
  }
  used = 0;
  for (size_t i = 0; i < count; ++i)
    if (!live[i] && images[i]->ownership.admission() !=
                        ModuleOwnership::State::Reclaimed)
      new (queue + used++) const Image *(images[i]);
  out = {queue, used};
  return 0;
}

long ImageRegistry::Snapshot::without(Arena &arena,
                                      cpp::span<const Image *const> removed,
                                      Snapshot *&out) const {
  out = nullptr;
  if (removed.empty() || images.size() > __SIZE_MAX__ / sizeof(Image *))
    return -EINVAL;
  auto excluded = [&](const Image *image) {
    for (const Image *entry : removed)
      if (entry == image)
        return true;
    return false;
  };
  for (size_t i = 0; i < removed.size(); ++i) {
    const Image *image = removed[i];
    bool found = false;
    for (const Image *entry : images)
      found |= entry == image;
    if (!image || !found)
      return -EINVAL;
    for (size_t j = 0; j < i; ++j)
      if (removed[j] == image)
        return -EINVAL;
    if (image->startup || image->ownership.is_permanent() ||
        image->ownership.owners() ||
        image->ownership.admission() != ModuleOwnership::State::Live)
      return -EBUSY;
  }
  for (const Image *image : images) {
    if (excluded(image))
      continue;
    for (const Image *dependency : image->dependencies)
      if (excluded(dependency))
        return -EBUSY;
    for (const Image *candidate : image->jump_edges())
      if (excluded(candidate))
        return -EBUSY;
    for (const Binding *binding = image->bindings; binding;
         binding = binding->next)
      if (excluded(binding->provider))
        return -EBUSY;
  }
  void *memory;
  long error = arena.allocate(sizeof(Snapshot), alignof(Snapshot), memory);
  if (error)
    return error;
  auto *result = new (memory) Snapshot{generation, {}};
  if (!images.empty()) {
    error = arena.allocate(images.size() * sizeof(Image *), alignof(Image *),
                           memory);
    if (error)
      return error;
    auto **entries = static_cast<const Image **>(memory);
    size_t size = 0;
    for (const Image *image : images)
      if (!excluded(image))
        new (entries + size++) const Image *(image);
    result->images = {entries, size};
  }
  out = result;
  return 0;
}

long ImageRegistry::prepare_jumps(Transaction &transaction, const Image &image,
                                  Address bridge,
                                  cpp::span<const Image *const> scope) {
  size_t n = image.dynamic.jump_count();
  if (!n || !bridge || image.dynamic.bind_now())
    return 0;
  if (transaction.owner != this ||
      transaction.state != Transaction::State::Prepared || image.jumps ||
      scope.empty() || scope.size() > __SIZE_MAX__ / sizeof(Image *))
    return -EINVAL;
  for (const Image *candidate : scope)
    if (!candidate->ownership.available_for_load())
      return -EBUSY;
  void *cells, *order, *memory, *values;
  Arena &arena = transaction.arena;
  long error;
  if ((error = arena.allocate(sizeof(Jumps), alignof(Jumps), memory)) ||
      (error = arena.allocate(scope.size() * sizeof(Image *), alignof(Image *),
                              order)) ||
      (error = arena.allocate(n * sizeof(Image *), alignof(Image *), cells)) ||
      (error = arena.allocate(n * sizeof(Address), alignof(Address), values)))
    return error;
  auto **candidates = static_cast<const Image **>(order);
  auto **providers = static_cast<const Image **>(cells);
  auto *targets = static_cast<Address *>(values);
  for (size_t i = 0; i < scope.size(); ++i)
    new (candidates + i) const Image *(scope[i]);
  for (size_t i = 0; i < n; ++i) {
    new (providers + i) const Image *(nullptr);
    new (targets + i) Address(0);
  }
  image.jumps = new (memory) Jumps{bridge,
                                   image.tls.generation,
                                   {candidates, scope.size()},
                                   {providers, n},
                                   targets,
                                   n};
  return 0;
}

long ImageRegistry::record_binding(Transaction &transaction,
                                   const Image *requester,
                                   const Image *provider) {
  if (transaction.owner != this ||
      transaction.state != Transaction::State::Prepared || !requester ||
      !provider)
    return -EINVAL;
  bool new_requester = false, known_provider = false;
  if (transaction.revision != revision)
    return -EAGAIN;
  const size_t first = current ? current->images.size() : 0;
  const auto &images = transaction.candidate->images;
  for (size_t i = 0; i < images.size(); ++i) {
    new_requester |= i >= first && images[i] == requester;
    known_provider |= images[i] == provider;
  }
  if (!new_requester || !known_provider)
    return -EINVAL;
  if (!provider->ownership.available_for_load())
    return -EBUSY;
  if (requester == provider)
    return 0;
  for (const Binding *edge = requester->bindings; edge; edge = edge->next)
    if (edge->provider == provider)
      return 0;
  void *storage;
  long error =
      transaction.arena.allocate(sizeof(Binding), alignof(Binding), storage);
  if (error)
    return error;
  requester->bindings = new (storage) Binding{provider, requester->bindings};
  return 0;
}

const ImageRegistry::Snapshot *ImageRegistry::Transaction::view() const {
  return state == State::Empty || state == State::Aborting ? nullptr
                                                           : candidate;
}

bool ImageRegistry::Transaction::mark_relocated() {
  if (state != State::Prepared)
    return false;
  state = State::Relocated;
  return true;
}
bool ImageRegistry::Transaction::mark_tls_ready() {
  if (state != State::Relocated)
    return false;
  state = State::TLSReady;
  return true;
}
bool ImageRegistry::Transaction::mark_protected() {
  if (state != State::TLSReady)
    return false;
  state = State::Protected;
  return true;
}

long ImageRegistry::Transaction::abort() {
  if (state == State::Published)
    return -EBUSY;
  state = State::Aborting;
  candidate = nullptr;
  long error = arena.reset();
  long descriptor_error = descriptors.reset();
  if (!error)
    error = descriptor_error;
  if (!error) {
    state = State::Empty;
    owner = nullptr;
    revision = 0;
    storage = nullptr;
  }
  return error;
}

long ImageRegistry::prepare(Transaction &transaction,
                            cpp::span<const ElfImage *const> images,
                            cpp::span<const Discovery> discovery) {
  using State = Transaction::State;
  if (transaction.state != State::Empty)
    return -EBUSY;
  if (images.empty())
    return -EINVAL;
  if (!discovery.empty() && discovery.size() != images.size())
    return -EINVAL;
  const size_t old_count = current ? current->images.size() : 0;
  const size_t max = ~size_t(0);
  if (images.size() > max - old_count || images.size() > max / sizeof(Image) ||
      images.size() > max / sizeof(StartupTLSModule) ||
      images.size() + old_count > max / sizeof(Image *) ||
      !ids.can_reserve(images.size()) || !generations.can_reserve(1))
    return -EOVERFLOW;
  for (size_t i = 0; i < images.size(); ++i) {
    const ElfImage *image = images[i];
    if (!image || !image->header() ||
        (!current && i == 0 ? image->role() != ImageRole::MainExecutable &&
                                  image->role() != ImageRole::MainPIE
                            : image->role() != ImageRole::SharedObject))
      return -EINVAL;
    // An already admitted view must not acquire another identity. Discovery
    // also checks fd-derived file identities before reaching this component.
    for (size_t j = 0; j < i; ++j)
      if (same_image(*images[j], *image))
        return -EEXIST;
    if (current)
      for (const Image *old : current->images)
        if (same_image(old->elf, *image))
          return -EEXIST;
    if (!discovery.empty()) {
      const auto &info = discovery[i];
      if (info.metadata && !info.metadata->is_for(*image))
        return -EINVAL;
      if ((!info.path.empty() && info.path[0] != '/') ||
          (info.parent != ~size_t(0) && info.parent >= old_count + i))
        return -EINVAL;
      for (auto c : info.path)
        if (!c)
          return -EINVAL;
      for (size_t dependency : info.dependencies)
        if (dependency >= old_count + images.size())
          return -EINVAL;
      if (info.identity_known) {
        for (size_t j = 0; j < i; ++j)
          if (discovery[j].identity_known &&
              discovery[j].identity == info.identity)
            return -EEXIST;
        if (current)
          for (const Image *old : current->images)
            if (old->identity_known && old->identity == info.identity)
              return -EEXIST;
      }
    }
  }

  // Failed preparation remains explicitly abortable, including failed unmaps.
  transaction.owner = this;
  if (revision == UINT64_MAX)
    return -EOVERFLOW;
  transaction.revision = revision;
  transaction.state = State::Aborting;
  void *storage;
  long error =
      transaction.arena.allocate(images.size() * sizeof(StartupTLSModule),
                                 alignof(StartupTLSModule), storage);
  if (error)
    return error;
  auto *tls = static_cast<StartupTLSModule *>(storage);
  for (size_t i = 0; i < images.size(); ++i)
    new (tls + i) StartupTLSModule{};
  if (!current) {
    StartupTLSSet set;
    auto result = plan_startup_tls(images, {tls, images.size()}, set);
    if (result != TLSLayoutError::None)
      return result == TLSLayoutError::Overflow ? -EOVERFLOW : -EINVAL;
  } else {
    for (size_t i = 0; i < images.size(); ++i) {
      Address unused_cursor = 0;
      if (!place_tls_module(*images[i], unused_cursor, tls[i]))
        return -EOVERFLOW;
      tls[i].tp_offset = 0;
    }
  }
  // Late descriptors share the lifetime of their entire publication batch.
  // The startup descriptors remain resident for the life of the process.
  Arena &controls = current ? transaction.arena : transaction.descriptors;
  error = controls.allocate(sizeof(Storage), alignof(Storage), storage);
  if (error)
    return error;
  transaction.storage = new (storage) Storage(page);
  error =
      controls.allocate(images.size() * sizeof(Image), alignof(Image), storage);
  if (error)
    return error;
  auto *records = static_cast<Image *>(storage);
  transaction.storage->records = {records, images.size()};
  error = transaction.arena.allocate(
      (old_count + images.size()) * sizeof(Image *), alignof(Image *), storage);
  if (error)
    return error;
  auto **entries = static_cast<const Image **>(storage);
  error =
      transaction.arena.allocate(sizeof(Snapshot), alignof(Snapshot), storage);
  if (error)
    return error;

  uint64_t first = 1, generation = 1;
  // Both counters were preflighted; caller serialization excludes interference.
  // Startup identities are fixed and are reserved only at its first commit.
  if (current) {
    (void)ids.reserve(images.size(), first);
    (void)generations.reserve(1, generation);
  }
  for (size_t i = 0; i < old_count; ++i)
    new (entries + i) const Image *(current->images[i]);
  for (size_t i = 0; i < images.size(); ++i) {
    tls[i].module_id = first + i;
    tls[i].generation = generation;
    DynamicInfo dynamic;
    if (!discovery.empty() && discovery[i].metadata) {
      __builtin_memcpy_inline(&dynamic, discovery[i].metadata, sizeof(dynamic));
    } else {
      (void)DynamicInfo::open(*images[i], dynamic);
    }
    bool nodelete = dynamic.value(DynamicTag::Flags1) & DF_1_NODELETE;
    new (records + i) Image{*images[i], tls[i], !current,
                           {tls[i].module_id, tls[i].generation,
                            !current || nodelete, ~uint64_t(0), events}};
    __builtin_memcpy_inline(&records[i].dynamic, &dynamic, sizeof(dynamic));
    new (entries + old_count + i) const Image *(records + i);
  }
  transaction.candidate =
      new (storage) Snapshot{generation, {entries, old_count + images.size()}};
  for (size_t i = 0; i < discovery.size(); ++i) {
    auto &record = records[i];
    const auto &info = discovery[i];
    record.identity_known = info.identity_known;
    record.identity = info.identity;
    if (info.parent != ~size_t(0)) {
      const auto *parent = entries[info.parent];
      if (parent->ancestry.size() >= max / sizeof(SearchObject))
        return -EOVERFLOW;
      size_t count = parent->ancestry.size() + 1;
      error = transaction.arena.allocate(count * sizeof(SearchObject),
                                         alignof(SearchObject), storage);
      if (error)
        return error;
      auto *ancestors = static_cast<SearchObject *>(storage);
      if (!parent->metadata())
        return -ENOEXEC;
      const DynamicInfo &dynamic = *parent->metadata();
      size_t end = parent->path.size();
      while (end && parent->path[end - 1] != '/')
        --end;
      SearchObject direct{{parent->path.data(), end > 1 ? end - 1 : end},
                          {}, {}, dynamic.has(DynamicTag::Runpath)};
      direct.main_executable =
          parent->elf.role() == ImageRole::MainExecutable ||
          parent->elf.role() == ImageRole::MainPIE;
      if (dynamic.has(DynamicTag::Rpath))
        dynamic.string(dynamic.value(DynamicTag::Rpath), direct.rpath);
      if (direct.has_runpath)
        dynamic.string(dynamic.value(DynamicTag::Runpath), direct.runpath);
      for (size_t j = 0; j < count; ++j) {
        new (ancestors + j) SearchObject(j ? parent->ancestry[j - 1] : direct);
        // Copy every byte view: ancestor mappings and their registry batches
        // may disappear while this image still performs dependency searches.
        Bytes *fields[] = {&ancestors[j].origin, &ancestors[j].rpath,
                           &ancestors[j].runpath};
        for (Bytes *bytes : fields) {
          if (bytes->empty())
            continue;
          error = transaction.arena.allocate(bytes->size(), 1, storage);
          if (error)
            return error;
          auto *copy = static_cast<unsigned char *>(storage);
          for (size_t k = 0; k < bytes->size(); ++k)
            copy[k] = (*bytes)[k];
          *bytes = {copy, bytes->size()};
        }
      }
      record.ancestry = {ancestors, count};
    }
    if (!info.path.empty()) {
      error = transaction.arena.allocate(info.path.size(), 1, storage);
      if (error)
        return error;
      auto *path = static_cast<unsigned char *>(storage);
      for (size_t j = 0; j < info.path.size(); ++j)
        path[j] = info.path[j];
      record.path = {path, info.path.size()};
    }
    if (!info.dependencies.empty()) {
      if (info.dependencies.size() > max / sizeof(Image *))
        return -EOVERFLOW;
      error =
          transaction.arena.allocate(info.dependencies.size() * sizeof(Image *),
                                     alignof(Image *), storage);
      if (error)
        return error;
      auto **edges = static_cast<const Image **>(storage);
      size_t used = 0;
      for (size_t dependency : info.dependencies) {
        const Image *target = entries[dependency];
        size_t j = 0;
        while (j < used && edges[j] != target)
          ++j;
        if (j == used)
          new (edges + used++) const Image *(target);
      }
      record.dependencies = {edges, used};
    }
    record.discovered = true;
  }
  transaction.state = State::Prepared;
  return 0;
}

bool ImageRegistry::can_publish(const Transaction &transaction) const {
  return transaction.owner == this &&
         transaction.state == Transaction::State::Protected &&
         transaction.revision == revision && transaction.storage &&
         resident.can_adopt(transaction.descriptors) &&
         transaction.storage->arena.can_adopt(transaction.arena);
}

long ImageRegistry::publish(Transaction &transaction) {
  if (transaction.owner != this ||
      transaction.state != Transaction::State::Protected)
    return -EINVAL;
  if (transaction.revision != revision)
    return -EAGAIN;
  if (!can_publish(transaction))
    return -EINVAL;
  (void)resident.adopt(transaction.descriptors);
  (void)transaction.storage->arena.adopt(transaction.arena);
  transaction.storage->next = batches;
  batches = transaction.storage;
  if (!current) {
    uint64_t unused;
    (void)ids.reserve(transaction.candidate->images.size(), unused);
    (void)generations.reserve(1, unused);
  }
  ++revision;
  current = transaction.candidate;
  transaction.state = Transaction::State::Published;
  return 0;
}

long ImageRegistry::adopt_removal(const Snapshot &replacement) {
  if (!current || replacement.images.empty())
    return -EINVAL;
  bool same = replacement.images.size() == current->images.size();
  for (size_t i = 0; i < replacement.images.size(); ++i) {
    const auto *image = replacement.images[i];
    bool found = false;
    for (const auto *old : current->images)
      found |= old == image;
    if (!found)
      return -EINVAL;
    for (size_t j = 0; j < i; ++j)
      if (replacement.images[j] == image)
        return -EINVAL;
    same &= i < current->images.size() && current->images[i] == image;
  }
  if (same)
    return 0;
  for (const auto *old : current->images) {
    bool present = false;
    for (const auto *image : replacement.images)
      present |= old == image;
    if (!present && (old->startup || old->ownership.is_permanent() ||
                     old->ownership.admission() == ModuleOwnership::State::Live))
      return -EBUSY;
  }
  // Writer-only high-water storage. A reopen uses the independently owned
  // scope snapshot, so readers never observe this buffer being overwritten.
  if (revision == UINT64_MAX)
    return -EOVERFLOW;
  const size_t count = replacement.images.size();
  if (count > capacity) {
    constexpr size_t max = __SIZE_MAX__ / sizeof(Image *);
    if (count > max)
      return -EOVERFLOW;
    size_t grown = capacity <= max / 2 ? 2 * capacity : max;
    if (grown < count)
      grown = count;
    void *memory;
    long error =
        resident.allocate(grown * sizeof(Image *), alignof(Image *), memory);
    if (error)
      return error;
    compact_entries = static_cast<const Image **>(memory);
    capacity = grown;
  }
  ++revision;
  for (size_t i = 0; i < count; ++i)
    compact_entries[i] = replacement.images[i];
  compact = {replacement.generation, {compact_entries, count}};
  current = &compact;
  return 0;
}

long ImageRegistry::collect_reclaimed() {
  if (long error = discarded.reset())
    return error;
  for (auto **link = &batches; *link;) {
    auto *batch = *link;
    bool ready = true;
    for (const auto &record : batch->records) {
      ready &=
          record.ownership.admission() == ModuleOwnership::State::Reclaimed;
      if (current)
        for (const auto *image : current->images)
          if (image == &record)
            ready = false;
    }
    if (!ready) {
      link = &batch->next;
      continue;
    }
    // The arena contains its own descriptor. Transfer it before unmapping
    // and keep failed unmaps on a separate retry list without reading it.
    *link = batch->next;
    if (!discarded.adopt(batch->arena))
      __builtin_trap();
    if (long error = discarded.reset())
      return error;
  }
  return 0;
}

} // namespace loader
} // namespace LIBC_NAMESPACE_DECL
