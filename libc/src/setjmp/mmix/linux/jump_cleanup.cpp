//===-- MMIX Linux private jump cleanup state
//------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "jump_cleanup.h"

namespace LIBC_NAMESPACE_DECL {
namespace mmix {

LIBC_CONSTINIT LIBC_THREAD_LOCAL void *jump_context = nullptr;

LIBC_CONSTINIT LIBC_THREAD_LOCAL JumpCleanupStack::Node *jump_cleanup_head =
    nullptr;

} // namespace mmix
} // namespace LIBC_NAMESPACE_DECL
