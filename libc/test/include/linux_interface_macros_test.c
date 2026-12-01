// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "include/llvm-libc-macros/linux/sys-time-macros.h"
#include "include/llvm-libc-macros/netinet-in-macros.h"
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
  struct in6_addr x = {0}, y = {0};
  CHECK(IN6_ARE_ADDR_EQUAL(&x, &y));
  CHECK(IN6_IS_ADDR_UNSPECIFIED(&x));
  for (unsigned i = 0; i < 16; ++i) {
    y.s6_addr[i] = 1;
    CHECK(!IN6_ARE_ADDR_EQUAL(&x, &y));
    y.s6_addr[i] = 0;
  }
  struct in6_addr *xp = &x, *yp = &y;
  CHECK(IN6_ARE_ADDR_EQUAL(xp++, yp++));
  CHECK(xp == &x + 1 && yp == &y + 1);
  y.s6_addr[15] = 1;
  CHECK(IN6_IS_ADDR_LOOPBACK(&y));
  y.s6_addr[0] = 0xff;
  y.s6_addr[1] = 2;
  CHECK(IN6_IS_ADDR_MULTICAST(&y) && IN6_IS_ADDR_MC_LINKLOCAL(&y));
  y.s6_addr[0] = 0xfe;
  y.s6_addr[1] = 0x80;
  CHECK(IN6_IS_ADDR_LINKLOCAL(&y) && !IN6_IS_ADDR_SITELOCAL(&y));
  y.s6_addr[1] = 0xc0;
  CHECK(IN6_IS_ADDR_SITELOCAL(&y));
  return 0;
}
