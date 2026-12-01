// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/pty/forkpty.h"
#include "owned_fd.h"
#include "src/__support/OSUtil/exit.h"
#include "src/__support/common.h"
#include "src/pty/login_tty.h"
#include "src/pty/openpty.h"
#include "src/unistd/fork.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(pid_t, forkpty,
                   (int *master, char *name, const struct termios *term,
                    const struct winsize *window)) {
  pty::OwnedFD manager, terminal;
  if (LIBC_NAMESPACE::openpty(&manager.value, &terminal.value, name, term,
                              window))
    return -1;
  // Keep the caller's cancellation state across application atfork callbacks.
  // The owners release descriptors if a callback unwinds before handoff.
  pid_t child = LIBC_NAMESPACE::fork();
  if (child < 0)
    return -1;
  if (child == 0) {
    manager.reset();
    if (LIBC_NAMESPACE::login_tty(terminal.value))
      internal::exit(1);
    terminal
        .release(); // login_tty consumed it or made it a standard descriptor.
    return 0;
  }
  *master = manager.release();
  return child;
}
} // namespace LIBC_NAMESPACE_DECL
