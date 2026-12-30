//===-- MMIX Linux interpreter entry --------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

  .section .text._start,"ax",@progbits
  .p2align 2
  .globl _start
  .hidden _start
  .type _start,@function
  .hidden __llvm_libc_loader_bootstrap
  .hidden __llvm_libc_loader_main_tp
  .hidden __llvm_libc_loader_after_tls
_start:
.Lentry:
  // r0 survives the bootstrap call in the root register window. Never return
  // through the incoming rJ; the kernel entered with no caller.
  OR r0,r254,0
  OR r231,r254,0
  GETAB r232,.Lentry
  PUSHJ r31,__llvm_libc_loader_bootstrap
  OR r1,r231,0
  PUSHJ r31,__llvm_libc_loader_main_tp
  // All pre-TP compiled activations have returned. Preserve the no-TLS path
  // and enter libc/constructors only through a fresh post-TP activation.
  BZ r231,.Lno_tls
  OR r230,r231,0
.Lno_tls:
  PUSHJ r31,__llvm_libc_loader_after_tls
  OR r231,r1,0
  OR r254,r0,0
  PUT rL,0
  GO r255,r231,0
  TRAP 255,0,0
  .size _start,.-_start

  // The caller left the literal address and delta in r249 and r250.
  // Save the argument bank in this window. Transfer to the target with
  // the original return address and an empty local window.
  .text
  .p2align 3
  .globl __llvm_libc_loader_bridge
  .hidden __llvm_libc_loader_bridge
  .hidden __llvm_libc_loader_resolve
  .type __llvm_libc_loader_bridge,@function
__llvm_libc_loader_bridge:
  .cfi_startproc
  .cfi_def_cfa 30,0
  .cfi_same_value 35
  GET r0,rJ
  .cfi_register 35,48
  OR r1,r231,0
  OR r2,r232,0
  OR r3,r233,0
  OR r4,r234,0
  OR r5,r235,0
  OR r6,r236,0
  OR r7,r237,0
  OR r8,r238,0
  OR r9,r239,0
  OR r10,r240,0
  OR r11,r241,0
  OR r12,r242,0
  OR r13,r243,0
  OR r14,r244,0
  OR r15,r245,0
  OR r16,r246,0
  OR r17,r251,0
  OR r18,r252,0
  GET r19,rA
  // Pass the slot address and the saved arithmetic status to the resolver.
  ADDU r231,r249,r250
  OR r232,r19,0
  GETA r255,.Lhelper
  LDOU r20,r255,0
  ADDU r255,r255,r20
  PUSHGO r31,r255,0
  OR r250,r231,0
  OR r231,r1,0
  OR r232,r2,0
  OR r233,r3,0
  OR r234,r4,0
  OR r235,r5,0
  OR r236,r6,0
  OR r237,r7,0
  OR r238,r8,0
  OR r239,r9,0
  OR r240,r10,0
  OR r241,r11,0
  OR r242,r12,0
  OR r243,r13,0
  OR r244,r14,0
  OR r245,r15,0
  OR r246,r16,0
  OR r251,r17,0
  OR r252,r18,0
  PUT rA,r19
  PUT rJ,r0
  .cfi_same_value 35
  PUT rL,0
  GO r255,r250,0
  .cfi_endproc
  .size __llvm_libc_loader_bridge,.-__llvm_libc_loader_bridge
  .p2align 3
.Lhelper:
  .8byte __llvm_libc_loader_resolve - .Lhelper

  .p2align 2
  .globl __llvm_libc_loader_restore_arithmetic
  .hidden __llvm_libc_loader_restore_arithmetic
  .type __llvm_libc_loader_restore_arithmetic,@function
__llvm_libc_loader_restore_arithmetic:
  PUT rA,r231
  POP 0,0
  .size __llvm_libc_loader_restore_arithmetic,.-__llvm_libc_loader_restore_arithmetic
  .section .note.GNU-stack,"",@progbits
