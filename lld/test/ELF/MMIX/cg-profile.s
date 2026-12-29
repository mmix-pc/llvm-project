# REQUIRES: mmix
# RUN: split-file %s %t
# RUN: llvm-mc -triple=mmix-unknown-linux -filetype=obj %t/order.s -o %t/red.o
# RUN: llvm-mc -triple=mmix-unknown-linux -filetype=obj --defsym=REVERSE=1 %t/order.s -o %t/blue.o
# RUN: llvm-mc -triple=mmix-unknown-linux -filetype=obj --defsym=PLAIN=1 %t/order.s -o %t/plain.o
# RUN: ld.lld -m elf64mmix_linux -e start %t/red.o -o %t/red
# RUN: llvm-nm -n %t/red | FileCheck %s --check-prefix=RED
# RUN: llvm-readelf -Sr %t/red | FileCheck %s --check-prefix=FINAL
# RUN: ld.lld -m elf64mmix_linux -e start %t/blue.o -o %t/blue
# RUN: llvm-nm -n %t/blue | FileCheck %s --check-prefix=BLUE
# RUN: ld.lld -m elf64mmix_linux -e start --call-graph-profile-sort=none %t/red.o -o %t/disabled
# RUN: llvm-nm -n %t/disabled | FileCheck %s --check-prefix=PLAIN
# RUN: ld.lld -m elf64mmix_linux -e start %t/plain.o -o %t/plain
# RUN: llvm-nm -n %t/plain | FileCheck %s --check-prefix=PLAIN
# RUN: yaml2obj %t/bad.yaml -o %t/bad.o
# RUN: not ld.lld -m elf64mmix_linux -e start %t/bad.o -o %t/bad 2>&1 | FileCheck %s --check-prefix=ERR

## Keep the endpoint order fixed. Swapping the weights 256 and 1 also
## distinguishes big-endian decoding from a byte-swapped comparison.
# RED:       T start
# RED-NEXT:  T red
# RED-NEXT:  T blue
# BLUE:      T start
# BLUE-NEXT: T blue
# BLUE-NEXT: T red
# PLAIN:      T blue
# PLAIN-NEXT: T red
# PLAIN-NEXT: T start
# FINAL-NOT: .llvm.call-graph-profile
# FINAL: There are no relocations in this file.
# ERR: error: number of relocations doesn't match Weights

#--- order.s
.section .text.blue,"ax",@progbits
.globl blue
blue:
  SETL r231, 11
  POP 0, 0
.section .text.red,"ax",@progbits
.globl red
red:
  SETL r231, 22
  POP 0, 0
.section .text.start,"ax",@progbits
.globl start
start:
  SETL r231, 33
  POP 0, 0

.ifndef PLAIN
.ifdef REVERSE
.cg_profile start, red, 1
.cg_profile start, blue, 256
.else
.cg_profile start, red, 256
.cg_profile start, blue, 1
.endif
.endif

#--- bad.yaml
--- !ELF
FileHeader:
  Class: ELFCLASS64
  Data: ELFDATA2MSB
  Type: ET_REL
  Machine: EM_MMIX
Sections:
  - Name: .text
    Type: SHT_PROGBITS
    Flags: [ SHF_ALLOC, SHF_EXECINSTR ]
    Size: 4
  - Name: .llvm.call-graph-profile
    Type: SHT_LLVM_CALL_GRAPH_PROFILE
    Flags: [ SHF_EXCLUDE ]
    Link: .symtab
    Entries:
      - Weight: 10
  - Name: .rel.llvm.call-graph-profile
    Type: SHT_REL
    Info: .llvm.call-graph-profile
    Relocations:
      - Offset: 0
        Symbol: start
        Type: R_MMIX_NONE
Symbols:
  - Name: start
    Binding: STB_GLOBAL
    Section: .text
