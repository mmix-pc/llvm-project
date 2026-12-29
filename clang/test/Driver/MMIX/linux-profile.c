// REQUIRES: mmix-registered-target
// RUN: rm -rf %t
// RUN: mkdir -p %t/root/usr/lib %t/res/lib/mmix-unknown-linux
// RUN: touch %t/input.o %t/root/usr/lib/crt1.o %t/root/usr/lib/libc.a
// RUN: touch %t/res/lib/mmix-unknown-linux/libclang_rt.builtins.a
// RUN: touch %t/res/lib/mmix-unknown-linux/clang_rt.crtbegin.o %t/res/lib/mmix-unknown-linux/clang_rt.crtend.o
// RUN: not %clang --target=mmix-unknown-linux --sysroot=%t/root -resource-dir %t/res -static -### -fprofile-generate %t/input.o 2>&1 | FileCheck %s --check-prefix=MISSING
// RUN: touch %t/res/lib/mmix-unknown-linux/libclang_rt.profile.a
// RUN: %clang --target=mmix-unknown-linux --sysroot=%t/root -resource-dir %t/res -static -### -fprofile-instr-generate %t/input.o 2>&1 | FileCheck %s
// RUN: %clang --target=mmix-unknown-linux-unknown --sysroot=%t/root -resource-dir %t/res -static -### -fprofile-generate=dir %t/input.o 2>&1 | FileCheck %s
// RUN: %clang --target=mmix-unknown-linux --sysroot=%t/root -resource-dir %t/res -static -### -fprofile-generate -fno-profile-generate %t/input.o 2>&1 | FileCheck %s --check-prefix=OFF
// RUN: %clang --target=mmix-unknown-linux --sysroot=%t/root -resource-dir %t/res -static -### -fprofile-instr-generate=x -fno-profile-instr-generate %t/input.o 2>&1 | FileCheck %s --check-prefix=OFF
// RUN: %clang --target=mmix-unknown-linux --sysroot=%t/root -resource-dir %t/res -static -### -fprofile-generate -noprofilelib %t/input.o 2>&1 | FileCheck %s --check-prefix=OFF
// RUN: %clang --target=mmix-unknown-linux -### -r -fprofile-generate %t/input.o 2>&1 | FileCheck %s --check-prefix=OFF
// RUN: %clang --target=mmix-unknown-linux -### -nostdlib -fprofile-instr-generate %t/input.o 2>&1 | FileCheck %s --check-prefix=OFF
// RUN: %clang --target=mmix-unknown-linux -### -nostartfiles -nodefaultlibs -fprofile-generate %t/input.o 2>&1 | FileCheck %s --check-prefix=OFF

// MISSING: error: no such file or directory: '{{.*}}/lib/mmix-unknown-linux/libclang_rt.profile.a'
// CHECK: "--start-group" "-u__llvm_profile_runtime" "{{.*}}/res/lib/mmix-unknown-linux/libclang_rt.profile.a"
// CHECK-SAME: libclang_rt.builtins.a"
// CHECK-NOT: libclang_rt.profile.a
// OFF: ld.lld
// OFF-NOT: __llvm_profile_runtime
// OFF-NOT: libclang_rt.profile
