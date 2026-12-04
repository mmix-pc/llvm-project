//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#include "src/netinet/inet6_opt_append.h"
#include "src/netinet/inet6_opt_find.h"
#include "src/netinet/inet6_opt_finish.h"
#include "src/netinet/inet6_opt_get_val.h"
#include "src/netinet/inet6_opt_init.h"
#include "src/netinet/inet6_opt_next.h"
#include "src/netinet/inet6_opt_set_val.h"
#include "src/netinet/inet6_option_alloc.h"
#include "src/netinet/inet6_option_init.h"
#include "src/netinet/inet6_option_next.h"
#include "src/netinet/inet6_rth_add.h"
#include "src/netinet/inet6_rth_getaddr.h"
#include "src/netinet/inet6_rth_init.h"
#include "src/netinet/inet6_rth_reverse.h"
#include "test/UnitTest/Test.h"

TEST(LlvmLibcIpv6Extensions, BoundedOptions) {
  unsigned char buffer[16] = {};
  void *data = nullptr;
  EXPECT_EQ(LIBC_NAMESPACE::inet6_opt_init(buffer, sizeof(buffer)), 2);
  EXPECT_EQ(LIBC_NAMESPACE::inet6_opt_append(buffer, sizeof(buffer), 2, 0x22, 4,
                                             4, &data),
            8);
  unsigned char value = 42, result = 0;
  EXPECT_EQ(LIBC_NAMESPACE::inet6_opt_set_val(data, 0, &value, 1), 1);
  uint8_t type = 0;
  socklen_t size = 0;
  EXPECT_EQ(LIBC_NAMESPACE::inet6_opt_next(buffer, 8, 0, &type, &size, &data),
            8);
  EXPECT_EQ(type, uint8_t(0x22));
  EXPECT_EQ(size, socklen_t(4));
  EXPECT_EQ(LIBC_NAMESPACE::inet6_opt_get_val(data, 0, &result, 1), 1);
  EXPECT_EQ(result, value);
  EXPECT_EQ(LIBC_NAMESPACE::inet6_opt_find(buffer, 8, 0, 0x22, &size, &data),
            8);
  EXPECT_EQ(LIBC_NAMESPACE::inet6_opt_append(buffer, 8, 8, 0x23, 1, 1, &data),
            -1);
  EXPECT_EQ(LIBC_NAMESPACE::inet6_opt_finish(buffer, 8, __INT_MAX__), -1);
}

TEST(LlvmLibcIpv6Extensions, TruncatedPadding) {
  unsigned char buffer[8] = {};
  uint8_t type = 77;
  socklen_t size = 99;
  void *data = buffer;
  buffer[7] = 1;
  EXPECT_EQ(LIBC_NAMESPACE::inet6_opt_next(buffer, 8, 7, &type, &size, &data),
            -1);
  EXPECT_EQ(type, uint8_t(77));
  EXPECT_EQ(size, socklen_t(99));
  buffer[6] = 1;
  buffer[7] = 255;
  EXPECT_EQ(LIBC_NAMESPACE::inet6_opt_next(buffer, 8, 6, &type, &size, &data),
            -1);
}

TEST(LlvmLibcIpv6Extensions, LegacyLengthRejectionDoesNotMutate) {
  alignas(cmsghdr) unsigned char buffer[128] = {};
  cmsghdr *message = nullptr;
  EXPECT_EQ(LIBC_NAMESPACE::inet6_option_init(buffer, &message, IPV6_HOPOPTS),
            0);
  auto *option = LIBC_NAMESPACE::inet6_option_alloc(message, 4, 1, 0);
  ASSERT_NE(option, nullptr);
  option[0] = 0x22;
  option[1] = 2;
  option[2] = 1;
  option[3] = 2;
  size_t length = message->cmsg_len;
  EXPECT_EQ(LIBC_NAMESPACE::inet6_option_alloc(message, 2048, 1, 0), nullptr);
  EXPECT_EQ(message->cmsg_len, length);
  uint8_t *current = option + 1;
  EXPECT_EQ(LIBC_NAMESPACE::inet6_option_next(message, &current), -1);
  EXPECT_EQ(current, option + 1);
}

TEST(LlvmLibcIpv6Extensions, OverlappingRouteReversal) {
  alignas(in6_addr) unsigned char buffer[64] = {};
  in6_addr address = {};
  ASSERT_NE(LIBC_NAMESPACE::inet6_rth_init(buffer, 56, IPV6_RTHDR_TYPE_0, 3),
            nullptr);
  for (unsigned i = 0; i < 3; ++i) {
    address.s6_addr[15] = static_cast<unsigned char>(i + 1);
    EXPECT_EQ(LIBC_NAMESPACE::inet6_rth_add(buffer, &address), 0);
  }
  EXPECT_EQ(LIBC_NAMESPACE::inet6_rth_reverse(buffer, buffer + 4), 0);
  auto *first = LIBC_NAMESPACE::inet6_rth_getaddr(buffer + 4, 0);
  ASSERT_NE(first, nullptr);
  EXPECT_EQ(first->s6_addr[15], uint8_t(3));
  EXPECT_EQ(LIBC_NAMESPACE::inet6_rth_getaddr(buffer + 4, -1), nullptr);
}
