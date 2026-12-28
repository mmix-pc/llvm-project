// REQUIRES: mmix-registered-target, lld
// UNSUPPORTED: system-windows, system-cygwin

// RUN: split-file %s %t
// RUN: chmod +x %t/ld.lld
// RUN: ln -sf ld.lld %t/lld-wrapper
// RUN: %clang --target=mmix-unknown-linux -ffreestanding -c %t/input.c -o %t/input.o

/// Select a specific ELF LLD, even when another ld.lld is on the search path.
// RUN: %clang --target=mmix-unknown-linux -nostdlib -static -### %t/input.o \
// RUN:   -B%S/../Inputs/basic_freebsd_tree/usr/bin --ld-path=%t/ld.lld 2>&1 \
// RUN:   | FileCheck %s --check-prefix=LINUX
// RUN: %clang --target=mmix-unknown-unknown -r -### %t/input.o \
// RUN:   -B%t --ld-path=ld.lld 2>&1 | FileCheck %s --check-prefix=GENERIC
// LINUX: "{{.*}}ld-path.c.tmp/ld.lld" "-m" "elf64mmix_linux" "-static"
// GENERIC: "{{.*}}ld-path.c.tmp/ld.lld" "-m" "elf64mmix" "-r"

/// Check actual invocation, including a wrapper with an explicit flavor.
// RUN: %clang --target=mmix-unknown-linux -nostdlib -static %t/input.o \
// RUN:   --ld-path=%t/ld.lld -o %t/linux 2>&1 | FileCheck %s --check-prefix=RUN-LINKER
// RUN: %clang --target=mmix-unknown-unknown -r %t/input.o -fuse-ld=lld \
// RUN:   --ld-path=missing --ld-path=%t/lld-wrapper -o %t/generic.o 2>&1 \
// RUN:   | FileCheck %s --check-prefix=RUN-LINKER
// RUN: llvm-readobj -h %t/linux %t/generic.o | FileCheck %s --check-prefix=ELF
// RUN-LINKER: invoking test LLD
// ELF: Type: Executable
// ELF: Machine: EM_MMIX
// ELF: Type: Relocatable
// ELF: Machine: EM_MMIX

// RUN: not %clang --target=mmix-unknown-linux -nostdlib -### %t/input.o \
// RUN:   --ld-path=%t/lld-wrapper 2>&1 | FileCheck %s --check-prefix=FLAVOR
// RUN: not %clang --target=mmix-unknown-linux -nostdlib -### %t/input.o \
// RUN:   --ld-path=%t/ld.lld -fuse-ld=bfd 2>&1 | FileCheck %s --check-prefix=BFD
// RUN: not %clang --target=mmix-unknown-unknown -r -### %t/input.o \
// RUN:   --ld-path=%t/ld.lld -fuse-ld=gold 2>&1 | FileCheck %s --check-prefix=GOLD
// RUN: not %clang --target=mmix-unknown-unknown -r -### %t/input.o \
// RUN:   --ld-path= 2>&1 | FileCheck %s --check-prefix=EMPTY
// FLAVOR: error: {{.*}}without -fuse-ld=lld
// BFD: error: unsupported option '-fuse-ld=bfd'
// GOLD: error: {{.*}}non-lld linker selection for MMIX
// EMPTY: error: invalid linker name in argument '--ld-path='
// EMPTY-NOT: "-m" "elf64mmix"

//--- input.c
void _start(void) {}

//--- ld.lld
#!/bin/sh
echo invoking test LLD >&2
exec ld.lld "$@"
