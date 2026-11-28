// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_UNISTD_COPY_FILE_RANGE_H
#define LLVM_LIBC_SRC_UNISTD_COPY_FILE_RANGE_H
#include "hdr/types/off_t.h"
#include "hdr/types/size_t.h"
#include "hdr/types/ssize_t.h"
#include "src/__support/macros/config.h"
namespace LIBC_NAMESPACE_DECL {
ssize_t copy_file_range(int input, off_t *input_offset, int output,
                        off_t *output_offset, size_t count, unsigned int flags);
}
#endif
