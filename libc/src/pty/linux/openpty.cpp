// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/pty/openpty.h"
#include "hdr/fcntl_macros.h"
#include "hdr/limits_macros.h"
#include "hdr/termios_macros.h"
#include "owned_fd.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/stdlib/grantpt.h"
#include "src/stdlib/ptsname_r.h"
#include "src/stdlib/unlockpt.h"
#include "src/string/strcpy.h"
#include "src/termios/tcsetattr.h"
#include <asm/ioctls.h>
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, openpty,
                   (int *master, int *slave, char *name,
                    const struct termios *term, const struct winsize *window)) {
  pty::OwnedFD manager, terminal;
  long result = syscall_impl<long>(SYS_openat, AT_FDCWD, "/dev/ptmx",
                                   O_RDWR | O_NOCTTY, 0);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  manager.value = static_cast<int>(result);
  if (LIBC_NAMESPACE::grantpt(manager.value) ||
      LIBC_NAMESPACE::unlockpt(manager.value))
    return -1;
  result = syscall_impl<long>(SYS_ioctl, manager.value, TIOCGPTPEER,
                              O_RDWR | O_NOCTTY);
  if (result < 0) {
    libc_errno = static_cast<int>(-result);
    return -1;
  }
  terminal.value = static_cast<int>(result);
  if (term && LIBC_NAMESPACE::tcsetattr(terminal.value, TCSAFLUSH, term))
    return -1;
  if (window) {
    result = syscall_impl<long>(SYS_ioctl, terminal.value, TIOCSWINSZ, window);
    if (result < 0) {
      libc_errno = static_cast<int>(-result);
      return -1;
    }
  }
  char path[PATH_MAX];
  if (name) {
    int error = LIBC_NAMESPACE::ptsname_r(manager.value, path, sizeof(path));
    if (error) {
      libc_errno = error;
      return -1;
    }
    LIBC_NAMESPACE::strcpy(name, path);
  }
  *master = manager.release();
  *slave = terminal.release();
  return 0;
}
} // namespace LIBC_NAMESPACE_DECL
