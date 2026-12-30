# RUN: llvm-mc -triple=mmix-unknown-linux -filetype=obj %s -o %t.o
# RUN: llvm-readobj -r --symbols %t.o | FileCheck %s
# RUN: llvm-mc -triple=mmix-unknown-linux %s | llvm-mc -triple=mmix-unknown-linux -filetype=obj -o %t.round
# RUN: cmp %t.o %t.round
# RUN: not llvm-mc -triple=mmix-unknown-elf -filetype=obj %s -o /dev/null 2>&1 | FileCheck %s --check-prefix=BARE
# RUN: not llvm-mc -triple=mmix-unknown-linux -filetype=obj -defsym=BAD=1 %s -o /dev/null 2>&1 | FileCheck %s --check-prefix=BAD
# CHECK: 0x0 R_MMIX_CALL_PC64 ext 0x0
# CHECK: 0x8 R_MMIX_CALL_PC64 local 0x0
# CHECK: Name: ext
# CHECK: Type: Function
# BARE: call literals require Linux canonical assembly
# BAD-COUNT-2: MMIX call literal requires one function symbol without an addend
.text
.type ext,@function
.type local,@function
.mmix_call_pc64 ext
.mmix_call_pc64 local
local:
.ifdef BAD
.mmix_call_pc64 ext+8
.mmix_call_pc64 untyped
.endif
