// REQUIRES: mmix-registered-target
// RUN: %clang --target=mmix-unknown-linux -S -emit-llvm %s -o - | FileCheck %s --check-prefix=PIC
// RUN: %clang -static --target=mmix-unknown-linux -### -c %s 2>&1 | FileCheck %s --check-prefix=DEFAULT
// RUN: %clang -static --target=mmix-unknown-linux-unknown -### -c %s 2>&1 | FileCheck %s --check-prefix=DEFAULT
// RUN: %clang --target=mmix-unknown-unknown -### -c %s 2>&1 | FileCheck %s --check-prefix=GENERIC
// RUN: %clang -static --target=mmix-unknown-linux -ftls-model=global-dynamic -ftls-model=local-exec -### -c %s 2>&1 | FileCheck %s --check-prefix=DEFAULT
// RUN: %clang --target=mmix-unknown-linux -ftls-model=local-exec -ftls-model=global-dynamic -### -c %s 2>&1 | FileCheck %s --check-prefix=GD
// RUN: %clang --target=mmix-unknown-linux -ftls-model=initial-exec -### -c %s 2>&1 | FileCheck %s --check-prefix=IE
// RUN: %clang --target=mmix-unknown-linux -ftls-model=local-dynamic -### -c %s 2>&1 | FileCheck %s --check-prefix=LD
// RUN: not %clang --target=mmix-unknown-linux -femulated-tls -### -c %s 2>&1 | FileCheck %s --check-prefix=EMULATED
// RUN: %clang -static --target=mmix-unknown-linux -femulated-tls -fno-emulated-tls -### -c %s 2>&1 | FileCheck %s --check-prefix=DEFAULT
// RUN: not %clang --target=mmix-unknown-linux -fno-emulated-tls -femulated-tls -### -c %s 2>&1 | FileCheck %s --check-prefix=EMULATED
// RUN: %clang --target=mmix-unknown-linux -fPIC -S -emit-llvm %s -o - | FileCheck %s --check-prefix=PIC
// RUN: %clang --target=mmix-unknown-linux -fPIE -S -emit-llvm %s -o - | FileCheck %s --check-prefix=PIC
// RUN: %clang -static --target=mmix-unknown-linux -fPIC -fno-pic -### -c %s 2>&1 | FileCheck %s --check-prefix=DEFAULT
// RUN: not %clang --target=mmix-unknown-linux -shared -### %s 2>&1 | FileCheck %s --check-prefix=SHARED
// RUN: not %clang --target=mmix-unknown-linux -pthread -### -c %s 2>&1 | FileCheck %s --check-prefix=THREAD
// RUN: %clang -static --target=mmix-unknown-linux -ffreestanding -O0 -S -emit-llvm %s -o - | FileCheck %s --check-prefix=IR
// RUN: %clang -static --target=mmix-unknown-linux -ffreestanding -O2 -c %s -o %t.o
// RUN: llvm-readobj -r %t.o | FileCheck %s --check-prefix=OBJ

// Only a final static link can specialize PIC TLS without an explicit model.
// RUN: %clang --target=mmix-unknown-linux -nostdlib -static -fPIC -### %s 2>&1 | FileCheck %s --check-prefix=FINAL
// RUN: %clang --target=mmix-unknown-linux -nostdlib -static -fPIC -ftls-model=global-dynamic -### %s 2>&1 | FileCheck %s --check-prefix=GD
// RUN: %clang --target=mmix-unknown-linux -static -fPIC -c -### %s 2>&1 | FileCheck %s --check-prefix=REUSE
// RUN: %clang --target=mmix-unknown-linux -static -fPIC -S -### %s 2>&1 | FileCheck %s --check-prefix=REUSE
// RUN: %clang --target=mmix-unknown-linux -nostdlib -static -fPIC -r -### %s 2>&1 | FileCheck %s --check-prefix=REUSE
// RUN: %clang --target=mmix-unknown-linux -nostdlib -shared -fPIC -### %s 2>&1 | FileCheck %s --check-prefix=REUSE
// RUN: %clang --target=mmix-unknown-linux -nostdlib -pie -fPIC -### %s 2>&1 | FileCheck %s --check-prefix=REUSE

// FINAL: "-cc1"
// FINAL-SAME: "-mrelocation-model" "pic"
// FINAL-SAME: "-ftls-model=local-exec"
// REUSE: "-cc1"
// REUSE-SAME: "-mrelocation-model" "pic"
// REUSE-NOT: "-ftls-model=local-exec"
// DEFAULT: "-cc1"
// DEFAULT-SAME: "-ftls-model=local-exec"
// DEFAULT-NOT: "-femulated-tls"
// GENERIC: "-cc1"
// GENERIC-NOT: "-ftls-model=local-exec"
// GD-NOT: "-ftls-model=local-exec"
// GD: "-ftls-model=global-dynamic"
// GD-NOT: "-ftls-model=local-exec"
// IE: "-ftls-model=initial-exec"
// LD: "-ftls-model=local-dynamic"
// EMULATED: error: unsupported option '-femulated-tls'
// PIC: @value = external thread_local global i64
// SHARED: error: the clang compiler does not support 'implicit system resources without --sysroot for MMIX Linux'
// THREAD: error: unsupported option '-pthread'
// IR: @value = external thread_local(localexec) global i64
// OBJ: R_MMIX_TPREL_LO16 value
// OBJ-NEXT: R_MMIX_TPREL_ML16 value
// OBJ-NEXT: R_MMIX_TPREL_MH16 value
// OBJ-NEXT: R_MMIX_TPREL_HI16 value

extern _Thread_local long value;
long read_value(void) { return value; }
