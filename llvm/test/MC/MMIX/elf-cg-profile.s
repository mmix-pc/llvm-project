# RUN: split-file %s %t
# RUN: llvm-mc -triple=mmix-unknown-linux -filetype=obj %t/profile.s -o %t/linux.o
# RUN: llvm-readobj -S --sd -r --cg-profile %t/linux.o | FileCheck %s
# RUN: llvm-mc -triple=mmix-unknown-unknown -filetype=obj %t/profile.s -o %t/generic.o
# RUN: llvm-readobj -S --sd -r --cg-profile %t/generic.o | FileCheck %s
# RUN: not llvm-mc -triple=mmix -filetype=obj %t/invalid.s -o %t/bad.o 2>&1 | FileCheck %s --check-prefix=ERR
# RUN: not test -e %t/bad.o

## Explicit no-op relocations preserve the data, symbol and RELA addend.
# CHECK:      Name: .text
# CHECK:      SectionData (
# CHECK-NEXT:   0000: 11223344 55667788
# CHECK:      Name: .llvm.call-graph-profile
# CHECK-NEXT: Type: SHT_LLVM_CALL_GRAPH_PROFILE
# CHECK-NEXT: Flags [ (0x80000000)
# CHECK-NEXT:   SHF_EXCLUDE
# CHECK:      Size: 24
# CHECK:      EntrySize: 8
# CHECK-NEXT: SectionData (
# CHECK-NEXT:   0000: 00000000 0000000A 01020304 05060708
# CHECK-NEXT:   0010: 00000000 00000001
# CHECK:      Name: .rel.llvm.call-graph-profile
# CHECK-NEXT: Type: SHT_REL (
# CHECK:      EntrySize: 16
# CHECK:      Relocations [
# CHECK-NEXT:   Section ({{.*}}) .rela.text {
# CHECK-NEXT:     0x0 R_MMIX_NONE main 0x0
# CHECK-NEXT:     0x4 R_MMIX_NONE local 0x9
# CHECK-NEXT:   }
## Each weight has two ordered symbol references. A temporary label uses
## its section symbol, while the named local keeps its own identity.
# CHECK-NEXT:   Section ({{.*}}) .rel.llvm.call-graph-profile {
# CHECK-NEXT:     0x0 R_MMIX_NONE main
# CHECK-NEXT:     0x0 R_MMIX_NONE local
# CHECK-NEXT:     0x8 R_MMIX_NONE local
# CHECK-NEXT:     0x8 R_MMIX_NONE external
# CHECK-NEXT:     0x10 R_MMIX_NONE .text
# CHECK-NEXT:     0x10 R_MMIX_NONE main
# CHECK-NEXT:   }
# CHECK-NEXT: ]
# CHECK:      From: main
# CHECK-NEXT: To: local
# CHECK-NEXT: Weight: 10
# CHECK:      From: local
# CHECK-NEXT: To: external
# CHECK-NEXT: Weight: 72623859790382856

# ERR: error: unknown relocation name
# ERR: error: unknown relocation name

#--- profile.s
.text
.globl main
main:
.long 0x11223344
local:
.long 0x55667788
.Ltemp:
.reloc 0, BFD_RELOC_NONE, main
.reloc 4, R_MMIX_NONE, local+9
.cg_profile main, local, 10
.cg_profile local, external, 0x0102030405060708
.cg_profile .Ltemp, main, 1

#--- invalid.s
.long 0
.reloc 0, BFD_RELOC_UNKNOWN, main
.reloc 0, R_MMIX_INVALID, main
