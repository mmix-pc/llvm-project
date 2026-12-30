// REQUIRES: mmix-registered-target, lld
// RUN: split-file %s %t
// RUN: %clang --target=mmix-unknown-elf -flto=thin -flto-jobs=2 -O2 -ffreestanding \
// RUN:   -nostdlib -nostartfiles -nodefaultlibs %t/entry.c %t/add.c \
// RUN:   -Wl,--threads=2,-e,_start -o %t/bare
// RUN: llvm-readobj -h %t/bare | FileCheck %s --check-prefix=EXEC
// EXEC: Type: Executable

//--- entry.c
extern int add(int);
int _start(void) { return add(7); }
//--- add.c
int add(int x) { return x + 7; }
