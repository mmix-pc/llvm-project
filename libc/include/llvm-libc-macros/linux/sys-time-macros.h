//===-- Definition of macros from sys/time.h ------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_MACROS_LINUX_SYS_TIME_MACROS_H
#define LLVM_LIBC_MACROS_LINUX_SYS_TIME_MACROS_H

// Timer types for setitimer(2).
#define ITIMER_REAL 0
#define ITIMER_VIRTUAL 1
#define ITIMER_PROF 2

// Arithmetic requires normalized timeval operands. Save both components before
// writing so that the result may alias either operand. As with timercmp,
// callers must not pass expressions with side effects.
#define timeradd(a, b, result)                                                 \
  do {                                                                         \
    __typeof__((result)->tv_sec) __sec = (a)->tv_sec + (b)->tv_sec;            \
    __typeof__((result)->tv_usec) __usec = (a)->tv_usec + (b)->tv_usec;        \
    if (__usec >= 1000000) {                                                   \
      ++__sec;                                                                 \
      __usec -= 1000000;                                                       \
    }                                                                          \
    (result)->tv_sec = __sec;                                                  \
    (result)->tv_usec = __usec;                                                \
  } while (0)

#define timersub(a, b, result)                                                 \
  do {                                                                         \
    __typeof__((result)->tv_sec) __sec = (a)->tv_sec - (b)->tv_sec;            \
    __typeof__((result)->tv_usec) __usec = (a)->tv_usec - (b)->tv_usec;        \
    if (__usec < 0) {                                                          \
      --__sec;                                                                 \
      __usec += 1000000;                                                       \
    }                                                                          \
    (result)->tv_sec = __sec;                                                  \
    (result)->tv_usec = __usec;                                                \
  } while (0)

#define timerclear(value)                                                      \
  do {                                                                         \
    (value)->tv_sec = 0;                                                       \
    (value)->tv_usec = 0;                                                      \
  } while (0)

#define timerisset(value) ((value)->tv_sec != 0 || (value)->tv_usec != 0)

// Compare two timevals using CMP.
#define timercmp(timeval_ptr_a, timeval_ptr_b, CMP)                            \
  (((timeval_ptr_a)->tv_sec == (timeval_ptr_b)->tv_sec)                        \
       ? ((timeval_ptr_a)->tv_usec CMP(timeval_ptr_b)->tv_usec)                \
       : ((timeval_ptr_a)->tv_sec CMP(timeval_ptr_b)->tv_sec))

#endif // LLVM_LIBC_MACROS_LINUX_SYS_TIME_MACROS_H
