// RUN: %clang_cc1 -emit-llvm -disable-llvm-passes -o - %s | FileCheck %s --implicit-check-not="= call "
// RUN: %clang_cc1 -O2 -emit-llvm -disable-llvm-passes -o - %s | FileCheck %s --implicit-check-not="= call "

// GNU void pointer subscripting evaluates both operands but has no value
// to load, just like dereferencing the result of void pointer arithmetic.
extern void *base(void);
extern int offset(void);

// CHECK-LABEL: define{{.*}} void @subscript(
// CHECK-DAG: = call{{.*}} @base()
// CHECK-DAG: = call{{.*}} @offset()
// CHECK-NOT: load
// CHECK: ret void
void subscript(void) { return base()[offset()]; }

// CHECK-LABEL: define{{.*}} void @reversed(
// CHECK-DAG: = call{{.*}} @offset()
// CHECK-DAG: = call{{.*}} @base()
// CHECK-NOT: load
// CHECK: ret void
void reversed(void) { return offset()[base()]; }

// CHECK-LABEL: define{{.*}} i8 @typed(
// CHECK: load i8,
// CHECK: ret i8
char typed(char *p, int i) { return p[i]; }
