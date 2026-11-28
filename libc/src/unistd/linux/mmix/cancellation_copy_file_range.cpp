// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/__support/macros/sanitizer.h"
#include "src/__support/threads/linux/mmix/cancellation_point.h"
#include "src/unistd/copy_file_range.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
static_assert(sizeof(long) == 8 && sizeof(off_t) == 8,
              "requires native LP64 Linux syscall packing");
LLVM_LIBC_FUNCTION(ssize_t, copy_file_range,
                   (int input, off_t *input_offset, int output,
                    off_t *output_offset, size_t count, unsigned int flags)) {
  long result = mmix::cancellation_syscall(
      SYS_copy_file_range, input, reinterpret_cast<long>(input_offset), output,
      reinterpret_cast<long>(output_offset), count, flags);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  return static_cast<ssize_t>(result);
}
} // namespace LIBC_NAMESPACE_DECL
