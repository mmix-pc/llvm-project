// REQUIRES: mmix-registered-target, lld
// RUN: split-file %s %t
//
// Check that the driver enables ThinLTO for both inputs and forwards the
// job limit to LLD.
// RUN: %clang --target=mmix-unknown-linux -flto=thin -flto-jobs=2 -O2 -shared \
// RUN:   -nostdlib -### %t/entry.c %t/add.c 2>&1 | FileCheck %s --check-prefix=DRIVER \
// RUN:   --implicit-check-not=LLVMgold
// DRIVER: "-cc1" {{.*}}"-flto=thin"
// DRIVER: "-cc1" {{.*}}"-flto=thin"
// DRIVER: "{{.*}}ld.lld" "-m" "elf64mmix_linux" "-shared"
// DRIVER-SAME: "-plugin-opt=O2" "-plugin-opt=thinlto" "-plugin-opt=jobs=2"
// DRIVER-SAME: "-mllvm" "-relocation-model=pic"
//
// RUN: %clang --target=mmix-unknown-elf -flto=thin -flto-jobs=2 -O2 -ffreestanding \
// RUN:   -nostdlib -nostartfiles -nodefaultlibs %t/entry.c %t/add.c \
// RUN:   -Wl,--threads=2,-e,_start -o %t/bare
// RUN: %clang --target=mmix-unknown-linux -nostdlib -flto=thin -O2 -static \
// RUN:   %t/entry.c %t/add.c -Wl,--threads=1 -o %t/static
// RUN: %clang --target=mmix-unknown-linux -nostdlib -flto=thin -O2 -no-pie \
// RUN:   %t/entry.c %t/add.c -Wl,--threads=1 -o %t/dynamic
// RUN: %clang --target=mmix-unknown-linux -nostdlib -flto=thin -O2 -shared -fPIC \
// RUN:   %t/entry.c %t/add.c -Wl,--threads=1 -o %t/lib.so
// RUN: llvm-readobj -h %t/bare %t/static %t/dynamic | FileCheck %s --check-prefix=EXEC
// EXEC-COUNT-3: Type: Executable
// RUN: llvm-readobj -h --dyn-symbols %t/lib.so | FileCheck %s --check-prefix=DSO
// DSO: Type: SharedObject
// DSO: Machine: EM_MMIX
// DSO-DAG: Name: _start
// DSO-DAG: Name: add
//
// Check that the archive definition is imported into the caller before
// optimization. An ordinary bitcode link would also produce a valid ELF.
// RUN: %clang --target=mmix-unknown-linux -O2 -flto=thin -c %t/entry.c -o %t/entry.o
// RUN: %clang --target=mmix-unknown-linux -O2 -flto=thin -c %t/add.c -o %t/add.o
// RUN: %clang --target=mmix-unknown-linux -O2 -c %t/native.c -o %t/native.o
// RUN: llvm-ar rcs %t/libadd.a %t/add.o
// RUN: %clang --target=mmix-unknown-linux -nostdlib -O2 -flto=thin \
// RUN:   %t/entry.o %t/libadd.a %t/native.o -Wl,--threads=1,--save-temps=import -o %t/pie
// RUN: llvm-dis %t/entry.o.3.import.bc -o - | FileCheck %s --check-prefix=IMPORT
// IMPORT: define available_externally {{.*}}@add(
// RUN: llvm-readobj -h --program-headers --symbols %t/pie | FileCheck %s --check-prefix=PIE
// PIE: Type: SharedObject
// PIE: Machine: EM_MMIX
// PIE: Type: PT_INTERP
// PIE-DAG: Name: _start
// PIE-DAG: Name: native_leaf
// RUN: not %clang --target=mmix-unknown-linux -nostdlib -flto=thin %t/entry.o \
// RUN:   -Wl,--threads=1 -o %t/missing 2>&1 | FileCheck %s --check-prefix=MISSING
// MISSING: undefined symbol: add

//--- entry.c
extern int add(int);
int _start(void) { return add(7); }
//--- add.c
int add(int x) { return x + 7; }
//--- native.c
int native_leaf(void) { return 42; }
