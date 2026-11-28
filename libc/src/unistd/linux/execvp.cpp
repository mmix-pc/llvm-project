//===-- Implementation of execvp -----------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/unistd/execvp.h"
#include "src/unistd/environ.h"
#include "src/unistd/linux/exec_path.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, execvp, (const char *file, char *const argv[])) {
  return internal::exec_path(file, argv, LIBC_NAMESPACE::environ,
                             internal::ExecSearchMode::Posix);
}
} // namespace LIBC_NAMESPACE_DECL
