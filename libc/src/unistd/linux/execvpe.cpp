//===-- Implementation of execvp -----------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/unistd/execvpe.h"
#include "src/unistd/linux/exec_path.h"

namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, execvpe,
                   (const char *file, char *const argv[], char *const envp[])) {
  return internal::exec_path(file, argv, envp, internal::ExecSearchMode::GNU);
}
} // namespace LIBC_NAMESPACE_DECL
