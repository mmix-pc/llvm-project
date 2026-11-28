; RUN: llc -mtriple=mmix-unknown-unknown -verify-machineinstrs %s -o - | FileCheck %s
; RUN: llc -mtriple=mmix-unknown-linux -verify-machineinstrs %s -o - | FileCheck %s
; RUN: llc -mtriple=mmix-unknown-linux -verify-machineinstrs -filetype=obj %s -o %t.o
; RUN: llvm-readobj --relocations --expand-relocs %t.o | FileCheck %s --check-prefix=RELOC

; Transcendental nodes require actual mathematical providers. Binary32 stays
; binary32 at the call boundary; binary64 (including C long double) uses double.

; CHECK-LABEL: pow32:
; CHECK: GETA {{r[0-9]+}}, %geta(powf)
; CHECK: PUSHGO
; RELOC: Type: R_MMIX_GETA (13)
; RELOC-NEXT: Symbol: powf
define float @pow32(float %x0, float %x1) {
 %r = call float @llvm.pow.f32(float %x0, float %x1)
 ret float %r
}
declare float @llvm.pow.f32(float, float)

; CHECK-LABEL: pow64:
; CHECK: GETA {{r[0-9]+}}, %geta(pow)
; CHECK: PUSHGO
; RELOC: Type: R_MMIX_GETA (13)
; RELOC-NEXT: Symbol: pow
define double @pow64(double %x0, double %x1) {
 %r = call double @llvm.pow.f64(double %x0, double %x1)
 ret double %r
}
declare double @llvm.pow.f64(double, double)

; CHECK-LABEL: sin32:
; CHECK: GETA {{r[0-9]+}}, %geta(sinf)
; CHECK: PUSHGO
; RELOC: Type: R_MMIX_GETA (13)
; RELOC-NEXT: Symbol: sinf
define float @sin32(float %x0) {
 %r = call float @llvm.sin.f32(float %x0)
 ret float %r
}
declare float @llvm.sin.f32(float)

; CHECK-LABEL: sin64:
; CHECK: GETA {{r[0-9]+}}, %geta(sin)
; CHECK: PUSHGO
; RELOC: Type: R_MMIX_GETA (13)
; RELOC-NEXT: Symbol: sin
define double @sin64(double %x0) {
 %r = call double @llvm.sin.f64(double %x0)
 ret double %r
}
declare double @llvm.sin.f64(double)

; CHECK-LABEL: cos32:
; CHECK: GETA {{r[0-9]+}}, %geta(cosf)
; CHECK: PUSHGO
; RELOC: Type: R_MMIX_GETA (13)
; RELOC-NEXT: Symbol: cosf
define float @cos32(float %x0) {
 %r = call float @llvm.cos.f32(float %x0)
 ret float %r
}
declare float @llvm.cos.f32(float)

; CHECK-LABEL: cos64:
; CHECK: GETA {{r[0-9]+}}, %geta(cos)
; CHECK: PUSHGO
; RELOC: Type: R_MMIX_GETA (13)
; RELOC-NEXT: Symbol: cos
define double @cos64(double %x0) {
 %r = call double @llvm.cos.f64(double %x0)
 ret double %r
}
declare double @llvm.cos.f64(double)
