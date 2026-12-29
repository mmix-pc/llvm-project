//===-- MMIX Linux resource-free cancellation leaf ------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include <asm/rstack.h>
#ifdef MMIX_SYSCALL_GUARD
#include <asm/errno.h>
#endif

.section .text.__llvm_libc_mmix_cancel_leaf,"ax",@progbits
.p2align 2
.global __llvm_libc_mmix_cancel_leaf
.hidden __llvm_libc_mmix_cancel_leaf
.type __llvm_libc_mmix_cancel_leaf,@function
__llvm_libc_mmix_cancel_leaf:
  .cfi_startproc
  // This leaf never changes FP/SP or rJ, including the recoverable interval.
  .cfi_def_cfa 30, 0
  .cfi_same_value 35
  // Arguments: number, six syscall words, private descriptor in r238.
  // Prepare expected leaf identity before the recoverable interval. No call,
  // window growth, SP adjustment or store occurs inside that interval.
  GET r255, rO
  STOU r255, r238, 0
  STOU r254, r238, 8
  LDOU r250, r238, 16
  OR r255, r231, 0
  OR r231, r232, 0
  OR r232, r233, 0
  OR r233, r234, 0
  OR r234, r235, 0
  OR r235, r236, 0
  OR r236, r237, 0
  OR r237, r255, 0
.global __llvm_libc_mmix_cancel_entry
.hidden __llvm_libc_mmix_cancel_entry
__llvm_libc_mmix_cancel_entry:
  // Single-CPU preparation: an aligned atomic octa load observes sticky state.
  // A wake delivered before entry is caught here, closing check-to-block.
  LDOU r255, r250, 0
  AND r255, r255, 7
  CMPU r255, r255, 3
  BZ r255, .Lpending
  TRAP 1, 0, 0
.global __llvm_libc_mmix_cancel_after
.hidden __llvm_libc_mmix_cancel_after
__llvm_libc_mmix_cancel_after:
  POP 0, 0
.Lpending:
  // Private no-operation result, distinct from every Linux errno.
  SETL r231, 4096
  NEGU r231, 0, r231
  POP 0, 0
  .cfi_endproc
.size __llvm_libc_mmix_cancel_leaf, .-__llvm_libc_mmix_cancel_leaf

.section .text.__llvm_libc_mmix_cancel_root_leaf,"ax",@progbits
.p2align 2
.global __llvm_libc_mmix_cancel_root_leaf
.hidden __llvm_libc_mmix_cancel_root_leaf
.type __llvm_libc_mmix_cancel_root_leaf,@function
__llvm_libc_mmix_cancel_root_leaf:
  .cfi_startproc
  .cfi_def_cfa 30, 0
  .cfi_same_value 35
  // No stack-owned publication: a notification recovers the kernel's saved
  // window and returns through its saved rJ. r250 authenticates the owner.
  // Preserve the ninth and tenth arguments in r239 and r240 for TRAP.
  OR r250, r238, 0
  OR r255, r231, 0
  OR r231, r232, 0
  OR r232, r233, 0
  OR r233, r234, 0
  OR r234, r235, 0
  OR r235, r236, 0
  OR r236, r237, 0
  OR r237, r255, 0
.global __llvm_libc_mmix_cancel_root_entry
.hidden __llvm_libc_mmix_cancel_root_entry
__llvm_libc_mmix_cancel_root_entry:
  LDOU r255, r250, 0
  AND r255, r255, 7
  CMPU r255, r255, 3
  BZ r255, .Lroot_pending
  TRAP 1, 0, 0
.global __llvm_libc_mmix_cancel_root_after
.hidden __llvm_libc_mmix_cancel_root_after
__llvm_libc_mmix_cancel_root_after:
#ifdef MMIX_SYSCALL_GUARD
  // An admitted call has a normal number even after restart. A tracer
  // substituting the reserved result alone must not cause a second I/O.
  PBNN r231, .Lroot_done
  SETL r255, MMIX_SYSCALL_GUARD_MISS
  ADDU r255, r231, r255
  BNZ r255, .Lroot_done
  SETML r255, (MMIX_SYSCALL_GUARD >> 16)
  AND r237, r237, r255
  BNZ r237, .Lroot_done
  NEGU r231, 0, EIO
.Lroot_done:
#endif
  POP 0, 0
.Lroot_pending:
#ifdef MMIX_SYSCALL_GUARD
  // Before admission the current chain may still be a signal chain.
  SETML r255, (MMIX_SYSCALL_GUARD >> 16)
  AND r237, r237, r255
  BZ r237, .Lroot_unconditional
  SETL r231, MMIX_SYSCALL_GUARD_MISS
  NEGU r231, 0, r231
  POP 0, 0
.Lroot_unconditional:
#endif
  SETL r231, 4096
  NEGU r231, 0, r231
  POP 0, 0
  .cfi_endproc
.size __llvm_libc_mmix_cancel_root_leaf, .-__llvm_libc_mmix_cancel_root_leaf

.section .text.__llvm_libc_mmix_cancel_root_return,"ax",@progbits
.p2align 2
.global __llvm_libc_mmix_cancel_root_return
.hidden __llvm_libc_mmix_cancel_root_return
.type __llvm_libc_mmix_cancel_root_return,@function
__llvm_libc_mmix_cancel_root_return:
  // Ancestor transfer restored the leaf's locals, FP, SP and rO. All signals
  // remain blocked until the C caller consumes the transfer and claims cleanup.
  LDOU r255, r231, 0
  PUT rJ, r255
  SETL r231, 4096
  NEGU r231, 0, r231
  POP 0, 0
.size __llvm_libc_mmix_cancel_root_return, .-__llvm_libc_mmix_cancel_root_return
.section .note.GNU-stack,"",@progbits
