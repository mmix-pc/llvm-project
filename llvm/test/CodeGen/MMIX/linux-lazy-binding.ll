; RUN: llc -mtriple=mmix-unknown-linux -relocation-model=pic -verify-machineinstrs %s -o %t.s
; RUN: FileCheck %s < %t.s
; RUN: llvm-mc -triple=mmix-unknown-linux -filetype=obj %t.s | llvm-readobj -r - | FileCheck %s --check-prefix=REL
; RUN: llc -mtriple=mmix-unknown-linux -relocation-model=pic -filetype=obj %s -o - | llvm-readobj -r - | FileCheck %s --check-prefix=REL
declare i64 @f(i64)
declare i64 @g(i64) nonlazybind
declare extern_weak i64 @h(i64)

; CHECK-LABEL: use:
; CHECK: GETA r249,
; CHECK-NEXT: JMP
; CHECK: .mmix_call_pc64 f
; CHECK: LDOU r250, r249, 0
; CHECK-NEXT: LDOU r255, r249, r250
; CHECK-NEXT: PUSHGO r31, r255, 0
; REL-DAG: R_MMIX_CALL_PC64 f 0x0
; REL-DAG: R_MMIX_GOT_PC64 f 0x0
; REL-DAG: R_MMIX_GOT_PC64 g 0x0
; REL-DAG: R_MMIX_GOT_PC64 h 0x0
define i64 @use(ptr %p) {
  store ptr @f, ptr %p
  %a = call i64 @f(i64 12)
  %b = call i64 @g(i64 %a)
  %c = call i64 @h(i64 %b)
  ret i64 %c
}
