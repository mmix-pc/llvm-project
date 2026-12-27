; REQUIRES: mmix
; RUN: llc -mtriple=mmix-unknown-linux -verify-machineinstrs -filetype=obj %s -o %t.o
; RUN: llc -mtriple=mmix-unknown-linux -filetype=asm %s -o %t.s
; RUN: llvm-mc -triple=mmix-unknown-linux -filetype=obj %t.s -o %t.asm.o
; RUN: llvm-objdump -dr %t.o | FileCheck %s --check-prefix=OBJ
; RUN: llvm-objdump -dr %t.asm.o | FileCheck %s --check-prefix=OBJ
; RUN: ld.lld -m elf64mmix_linux -e caller %t.o -o %t
; RUN: llvm-objdump -d %t | FileCheck %s --check-prefix=LINK

; No call here can reach a section-end stub except the one in global_target.
; Keep the nearby call short. The global must retain symbol binding.
; OBJ-LABEL: <caller>:
; OBJ: PUSHJB r31,
; OBJ: R_MMIX_GETA global_target
; OBJ: PUSHGO r31, r255,
; OBJ-LABEL: <global_target>:
; OBJ: R_MMIX_GETA .text
; OBJ: PUSHGO r31, r255,

; LINK-LABEL: <caller>:
; LINK: PUSHJB r31,
; LINK: SETL r255,
; LINK: PUSHGO r31, r255,
; LINK-LABEL: <global_target>:
; LINK: SETL r255,
; LINK: PUSHGO r31, r255,

define internal void @near() noinline {
  ret void
}

define void @caller() {
  call void @near()
  call void @global_target()
  call void asm sideeffect ".space 0x50000", ""()
  ret void
}

define dso_local void @global_target() {
  call void @near()
  ret void
}
