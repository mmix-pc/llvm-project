# RUN: llvm-mc -triple=mmix -filetype=obj %s -o %t
# RUN: llvm-objdump -dr --no-print-imm-hex %t | FileCheck %s

# Both inclusive limits fit a single instruction.
.text
.type start,@function
start:
  PUSHJ r31, limit
  .space 262136
.type limit,@function
limit:
  SWYM 0, 0, 0
  PUSHJB r31, start

# CHECK-LABEL: <start>:
# CHECK-NEXT: 0: f2 1f ff ff
# CHECK-LABEL: <limit>:
# CHECK-NEXT: 3fffc: fd 00 00 00
# CHECK-NEXT: 40000: f3 1f 00 00

# Expanding the second call pushes the first one past the forward limit.
# The backward call also crosses the negative limit. Keep the external
# reference available for linker stubs.
.section .text.cascade,"ax"
.type caller,@function
caller:
  PUSHJ r31, edge
  PUSHJ r31, far
  .space 262132
.type edge,@function
edge:
  POP 0, 0
  POP 0, 0
.globl far
.type far,@function
far:
  PUSHJB r31, caller
  PUSHJ r31, external

# CHECK-LABEL: <caller>:
# CHECK-NEXT: 0: {{.*}} GETA r255, 0
# CHECK-NEXT: {{.*}} R_MMIX_GETA .text.cascade+0x4001c
# CHECK: 10: {{.*}} PUSHGO r31, r255, 0
# CHECK-NEXT: 14: {{.*}} GETA r255, 0
# CHECK-NEXT: {{.*}} R_MMIX_GETA far
# CHECK: 24: {{.*}} PUSHGO r31, r255, 0
# CHECK-LABEL: <far>:
# CHECK-NEXT: 40024: {{.*}} GETA r255, 0
# CHECK-NEXT: {{.*}} R_MMIX_GETA .text.cascade
# CHECK: 40034: {{.*}} PUSHGO r31, r255, 0
# CHECK-NEXT: 40038: {{.*}} PUSHJ r31, 0
# CHECK-NEXT: {{.*}} R_MMIX_PUSHJ_STUBBABLE external

# First aligned displacement outside each limit.
.section .text.forward,"ax"
forward:
  PUSHJ r31, next
  .space 262140
.type next,@function
next:
  POP 0, 0

.section .text.backward,"ax"
.type previous,@function
previous:
  .space 262148
backward:
  PUSHJB r31, previous

# CHECK-LABEL: <forward>:
# CHECK: R_MMIX_GETA .text.forward+0x40010
# CHECK: PUSHGO r31, r255, 0
# CHECK-LABEL: <backward>:
# CHECK: R_MMIX_GETA .text.backward
# CHECK: PUSHGO r31, r255, 0
