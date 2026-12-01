// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "include/llvm-libc-macros/linux/sys-time-macros.h"
#include "include/llvm-libc-types/struct_timeval.h"

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition))                                                          \
      return __LINE__;                                                         \
  } while (0)
int main(void) {
  struct timeval a = {2, 900000}, b = {1, 200000}, result;
  if (timerisset(&a))
    timeradd(&a, &b, &result);
  else
    return 1;
  CHECK(result.tv_sec == 4 && result.tv_usec == 100000);
  timeradd(&a, &b, &a);
  CHECK(a.tv_sec == 4 && a.tv_usec == 100000);
  timersub(&a, &b, &b);
  CHECK(b.tv_sec == 2 && b.tv_usec == 900000);
  timersub(&a, &b, &a);
  CHECK(a.tv_sec == 1 && a.tv_usec == 200000);
  timeradd(&a, &b, &b);
  CHECK(b.tv_sec == 4 && b.tv_usec == 100000);
  if (timercmp(&a, &b, <))
    timerclear(&a);
  else
    return 2;
  CHECK(!timerisset(&a) && timerisset(&b));
  CHECK(timercmp(&a, &a, ==));
  return 0;
}
