//===-- Static MMIX Linux TLS resolver ------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/__support/OSUtil/linux/mmix/dynamic_tls.h"
#include "src/__support/threads/linux/mmix/tls.h"

extern "C" void *__tls_get_addr(const LIBC_NAMESPACE::loader::TLSIndex *index) {
  using namespace LIBC_NAMESPACE;
  // The static linker assigns module 1 to the executable. LD requests its
  // base, while GD includes the symbol's module-relative byte offset.
  auto tp = reinterpret_cast<uintptr_t>(__builtin_thread_pointer());
  if (!index ||
      reinterpret_cast<uintptr_t>(index) % alignof(loader::TLSIndex) ||
      index->module_id != 1 || !tp || !app.tls.size ||
      index->offset > app.tls.size)
    mmix::fatal_dynamic_tls();

  // Startup published this validated image before running user code.
  uintptr_t base =
      tp + sizeof(mmix::TLSHeader) + mmix::tls_image_padding(app.tls);
  return reinterpret_cast<void *>(base + index->offset);
}
