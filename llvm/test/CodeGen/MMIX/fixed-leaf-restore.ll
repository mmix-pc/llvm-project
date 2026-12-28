; RUN: llc -mtriple=mmix-unknown-linux -verify-machineinstrs < %s | FileCheck %s

; CHECK-LABEL: fixed_leaf:
; CHECK: SUBU r254, r254, 8
; CHECK: STOU r253, r254, 0
; CHECK: ADDU r253, r254, 8
; CHECK: .cfi_def_cfa r254, 8
; CHECK-NEXT: LDOU r253, r254, 0
; CHECK-NEXT: .cfi_same_value r253
; CHECK-NEXT: ADDU r254, r254, 8
; CHECK: POP 0, 0
define i64 @fixed_leaf(i64 %x) uwtable "frame-pointer"="all" {
  %r = add i64 %x, 7
  ret i64 %r
}

; CHECK-LABEL: omit:
; CHECK-NOT: r253
; CHECK: POP 0, 0
define i64 @omit(i64 %x) "frame-pointer"="none" {
  ret i64 %x
}

; CHECK-LABEL: opaque:
; CHECK: NEGU r255, 0, 8
; CHECK-NEXT: LDOU r253, r253, r255
define void @opaque() "frame-pointer"="all" {
  call void asm sideeffect "", ""()
  ret void
}
