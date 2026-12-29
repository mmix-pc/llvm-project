; REQUIRES: mmix
; RUN: split-file %s %t
; RUN: llvm-mc -triple=mmix-unknown-linux -filetype=obj %t/runtime.s -o %t/rt.o
; RUN: llc -mtriple=mmix-unknown-linux -relocation-model=pic -O2 -filetype=obj %t/access.ll -o %t/pic.o
; RUN: ld.lld -m elf64mmix_linux -static -e gd %t/pic.o %t/rt.o -o %t/exe
; RUN: llvm-objdump -d %t/exe | FileCheck %s --check-prefix=LE
; RUN: ld.lld -m elf64mmix_linux -r %t/pic.o -o %t/partial.o
; RUN: llvm-objdump -d %t/partial.o | FileCheck %s --check-prefix=CALL
; RUN: ld.lld -m elf64mmix_linux -static -e gd %t/partial.o %t/rt.o -o %t/final
; RUN: llvm-objdump -d %t/final | FileCheck %s --check-prefix=LE
; RUN: ld.lld -m elf64mmix_linux -shared %t/pic.o %t/rt.o -o %t/so
; RUN: llvm-objdump -d %t/so | FileCheck %s --check-prefix=CALL
; RUN: ld.lld -m elf64mmix_linux -pie --dynamic-linker=/lib/ld-llvm-mmix.so.1 -e gd %t/pic.o %t/rt.o -o %t/pie
; RUN: llvm-objdump -d %t/pie | FileCheck %s --check-prefix=CALL
; RUN: ld.lld -m elf64mmix_linux -static -e gd --no-relax %t/pic.o %t/rt.o -o %t/no
; RUN: llvm-objdump -d %t/no | FileCheck %s --check-prefix=CALL
; RUN: ld.lld -m elf64mmix_linux -static -e gd --emit-relocs %t/pic.o %t/rt.o -o %t/emit
; RUN: llvm-objdump -d %t/emit | FileCheck %s --check-prefix=CALL
; RUN: ld.lld -m elf64mmix_linux -static -e gd --wrap=__tls_get_addr %t/pic.o %t/rt.o -o %t/wrap
; RUN: llvm-objdump -d %t/wrap | FileCheck %s --check-prefix=CALL
; RUN: not ld.lld -m elf64mmix_linux -static -e gd %t/pic.o -o /dev/null 2>&1 | FileCheck %s --check-prefix=MISSING
; MISSING: undefined symbol: __tls_get_addr
;
; A compiler marker alone is insufficient. Change the call register or the
; descriptor slot addend. Conversely, removing just the labels must leave
; byte-identical code to --no-relax, including the old resolver sequence.
; RUN: llc -mtriple=mmix-unknown-linux -relocation-model=pic -O2 %t/access.ll -o %t/access.s
; RUN: sed 's/PUSHGO r31/PUSHGO r30/' %t/access.s | llvm-mc -triple=mmix-unknown-linux -filetype=obj -o %t/changed.o
; RUN: ld.lld -m elf64mmix_linux -static -e gd %t/changed.o %t/rt.o -o %t/changed
; RUN: llvm-objdump -d %t/changed | FileCheck %s --check-prefix=CHANGED
; RUN: sed '/\.mmix_tls[gl]d_pc64/s/$/+8/' %t/access.s | llvm-mc -triple=mmix-unknown-linux -filetype=obj -o %t/add.o
; RUN: ld.lld -m elf64mmix_linux -static -e gd %t/add.o %t/rt.o -o %t/add
; RUN: llvm-objdump -d %t/add | FileCheck %s --check-prefix=CALL
; RUN: llvm-objcopy -w --strip-symbol='.mmix.tls.call.*' %t/pic.o %t/old.o
; RUN: ld.lld -m elf64mmix_linux -static -e gd %t/old.o %t/rt.o -o %t/old
; RUN: llvm-objcopy --dump-section=.text=%t/old.text %t/old
; RUN: llvm-objcopy --dump-section=.text=%t/no.text %t/no
; RUN: cmp %t/old.text %t/no.text
;
; GD returns the second object's address, LD the base before DTPOFF.
; LE: <.mmix.tls.call.0>:
; LE-NEXT: ADDU r231, r230, 0x48
; LE-NEXT: JMP 0x{{[cd]}}
; LE: <.mmix.tls.call.1>:
; LE-NEXT: ADDU r231, r230, 0x40
; LE-NEXT: JMP 0x{{[cd]}}
; LE: ADDU r231, r231, r250
; CALL: <.mmix.tls.call.0>:
; CALL-NEXT: GETA r250
; CALL: PUSHGO r31, r250
; CALL: <.mmix.tls.call.1>:
; CALL-NEXT: GETA r250
; CALL: PUSHGO r31, r250
; CHANGED: <.mmix.tls.call.0>:
; CHANGED-NEXT: GETA r250
; CHANGED: PUSHGO r30, r250
; CHANGED: <.mmix.tls.call.1>:
; CHANGED-NEXT: GETA r250
; CHANGED: PUSHGO r30, r250

;--- runtime.s
.text
.globl __tls_get_addr, __wrap___tls_get_addr
.type __tls_get_addr,@function
.type __wrap___tls_get_addr,@function
__tls_get_addr: POP 0,0
__wrap___tls_get_addr: POP 0,0

;--- access.ll
@pad = thread_local global i64 1, align 64
@first = thread_local global i64 2, align 8
@second = internal thread_local(localdynamic) global i64 3, align 8
define ptr @gd() nounwind { ret ptr @first }
define ptr @ld() nounwind { ret ptr @second }
