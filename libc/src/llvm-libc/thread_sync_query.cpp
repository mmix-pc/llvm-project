// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "hdr/errno_macros.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "thread_sync.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, __llvm_libc_thread_sync_query_v1,
                   (struct __llvm_libc_thread_sync_info_v1 * info,
                    size_t size)) {
  if (!info || size != sizeof(*info)) {
    libc_errno = EINVAL;
    return -1;
  }
  *info = {1, sizeof(*info), LLVM_LIBC_THREAD_SYNC_CLOSED_RUNTIME,
           LLVM_LIBC_THREAD_SYNC_FATAL_127, 63};
  return 0;
}
} // namespace LIBC_NAMESPACE_DECL
