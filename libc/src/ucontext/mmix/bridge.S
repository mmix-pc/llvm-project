//===-- MMIX context gateway and argument marshalling ---------------------===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include <asm/unistd.h>
#include <asm/rstack_context.h>
.text
.p2align 2
.globl __llvm_libc_mmix_context_gateway
.hidden __llvm_libc_mmix_context_gateway
.type __llvm_libc_mmix_context_gateway,@function
__llvm_libc_mmix_context_gateway:
  LDOU r250,r231,0
  LDOU r251,r231,8
  SETL r252,56
1:
  LDOU r255,r251,0
  STOU r255,r250,0
  ADDU r251,r251,8
  ADDU r250,r250,8
  SUBU r252,r252,8
  BNZB r252,1b
  LDOU r250,r231,16
  LDOU r251,r231,24
  STOU r251,r250,0
  LDOU r250,r231,32
  LDOU r251,r231,40
  STOU r251,r250,0
  LDOU r250,r231,48
  LDOU r251,r231,56
  STOU r251,r250,0
  LDOU r250,r231,64
  BZ r250,2f
  LDOU r251,r231,72
  STOU r251,r250,0
2:
  LDOU r250,r231,80
  LDOU r251,r231,24
  STOU r251,r250,0
  LDOU r250,r231,88
  LDOU r251,r231,96
  STOU r251,r250,0
  LDOU r250,r231,104
  BZ r250,3f
  LDOU r251,r231,112
  STOU r251,r250,0
3:
  LDOU r250,r231,120
  BZ r250,4f
  LDOU r251,r231,128
  STOU r251,r250,0
4:
  SETL r231,MMIX_RSTACK_CTX_GATE_DONE
  SETL r232,0
  SETL r233,0
  SETL r234,0
  SETL r235,0
  SETL r236,0
  SETL r237,__NR_mmix_rstack_context
  TRAP 1,0,0
  TRAP 255,0,0
.size __llvm_libc_mmix_context_gateway,.-__llvm_libc_mmix_context_gateway

// C ABI: function, normalized eight-byte argument slots, argument count.
// r253 anchors the CFA while the outgoing argument area grows dynamically.
.p2align 2
.globl __llvm_libc_mmix_context_invoke
.hidden __llvm_libc_mmix_context_invoke
.type __llvm_libc_mmix_context_invoke,@function
__llvm_libc_mmix_context_invoke:
  .cfi_startproc
  .cfi_def_cfa 30,0
  GET r2,rJ
  .cfi_register 35,50
  OR r3,r253,0
  .cfi_register 29,51
  OR r253,r254,0
  .cfi_def_cfa 29,0
  OR r0,r231,0
  OR r1,r232,0
  CMPU r250,r233,16
  BNP r250,3f
  SUBU r250,r233,16
  SLU r250,r250,3
  SUBU r254,r254,r250
  SETL r251,0
2:
  ADDU r252,r251,128
  LDOU r255,r1,r252
  STOU r255,r254,r251
  ADDU r251,r251,8
  CMPU r252,r251,r250
  BNB r252,2b
3:
  LDOU r231,r1,0
  LDOU r232,r1,8
  LDOU r233,r1,16
  LDOU r234,r1,24
  LDOU r235,r1,32
  LDOU r236,r1,40
  LDOU r237,r1,48
  LDOU r238,r1,56
  LDOU r239,r1,64
  LDOU r240,r1,72
  LDOU r241,r1,80
  LDOU r242,r1,88
  LDOU r243,r1,96
  LDOU r244,r1,104
  LDOU r245,r1,112
  LDOU r246,r1,120
  PUSHGO r31,r0,0
  OR r254,r253,0
  .cfi_def_cfa 30,0
  OR r253,r3,0
  .cfi_restore 29
  PUT rJ,r2
  .cfi_restore 35
  POP 0,0
  .cfi_endproc
.size __llvm_libc_mmix_context_invoke,.-__llvm_libc_mmix_context_invoke
.section .note.GNU-stack,"",@progbits
