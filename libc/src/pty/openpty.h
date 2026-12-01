// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC_PTY_OPENPTY_H
#define LLVM_LIBC_SRC_PTY_OPENPTY_H
#include "hdr/types/pid_t.h"
#include "hdr/types/struct_termios.h"
#include "hdr/types/struct_winsize.h"
#include "src/__support/macros/config.h"
namespace LIBC_NAMESPACE_DECL {
int openpty(int *master, int *slave, char *name, const struct termios *term,
            const struct winsize *window);
}
#endif
