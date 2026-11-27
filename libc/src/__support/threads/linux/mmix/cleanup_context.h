//===-- MMIX context-owned pending cleanup state ----------------*- C++ -*-===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC___SUPPORT_THREADS_LINUX_MMIX_CLEANUP_CONTEXT_H
#define LLVM_LIBC_SRC___SUPPORT_THREADS_LINUX_MMIX_CLEANUP_CONTEXT_H

#include "cleanup.h"
#ifdef LIBC_MMIX_SHARED_STARTUP
#include "cleanup_ownership.h"
#endif

namespace LIBC_NAMESPACE_DECL {
namespace mmix {

// Stable storage owned by the live context, never a copy of callback leases.
// Serial allocation and active dispatch remain thread-wide. Activating another
// pending list is allowed only after excluding dispatch and detached
// invocations.
struct CleanupContext {
  MmixCleanupLink head{};
#ifdef LIBC_MMIX_SHARED_STARTUP
  CleanupOwners owners;
#endif
  constexpr CleanupContext() = default;
  CleanupContext(const CleanupContext &) = delete;
  CleanupContext &operator=(const CleanupContext &) = delete;
};

// Initial threads need no allocation or context-runtime dependency. These
// interfaces are private; callers must exclude signals across a state change.
CleanupContext &current_cleanup_context();
CleanupContext **cleanup_context_slot();
bool cleanup_context_dispatch_idle();
void discard_fork_cleanup_context(CleanupContext &);
bool cleanup_context_at_checkpoint(const CleanupContext &, const MmixCleanupLink &);

} // namespace mmix
} // namespace LIBC_NAMESPACE_DECL
#endif
