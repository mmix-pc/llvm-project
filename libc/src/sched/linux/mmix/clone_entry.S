// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include <sys/syscall.h>

// r231-r235 already contain flags, stack, parent_tid, child_tid and TLS.
// Keep the callback (r236) and argument (r237) in inherited caller-clobbered
// globals. No child-stack store or parent-local access precedes the callback.
.section .text.__llvm_libc_mmix_clone_callback,"ax",@progbits
.p2align 2
.global __llvm_libc_mmix_clone_callback
.hidden __llvm_libc_mmix_clone_callback
.type __llvm_libc_mmix_clone_callback,@function
__llvm_libc_mmix_clone_callback:
  OR r238, r237, 0
  SETL r237, SYS_clone
  TRAP 1, 0, 0
  BZ r231, .Lclone_child
  POP 0, 0
.Lclone_child:
  OR r255, r236, 0
  OR r231, r238, 0
  PUSHGO r31, r255, 0
  // Callback result is already in r231. End this task, never the thread group.
  SETL r237, SYS_exit
  TRAP 1, 0, 0
.Lclone_exit_returned:
  TRAP 255, 0, 0
  JMPB .Lclone_exit_returned
.size __llvm_libc_mmix_clone_callback, .-__llvm_libc_mmix_clone_callback
.section .note.GNU-stack,"",@progbits
