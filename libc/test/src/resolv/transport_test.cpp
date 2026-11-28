// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/netdb_macros.h"
#include "hdr/types/ns_opcode.h"
#include "src/resolv/client.h"
#include "src/resolv/dns_utils.h"
#include "src/resolv/transport.h"
#include "test/UnitTest/Test.h"
using namespace LIBC_NAMESPACE;
TEST(LlvmLibcResolverTransport, IndependentQuestionAndTransactionChecks) {
  const unsigned char query[] = {0x12, 0x34, 1, 0,   0, 1, 0, 0, 0, 0,
                                 0,    0,    1, 'x', 0, 0, 1, 0, 1};
  unsigned char reply[] = {0x12, 0x34, 0x81, 0x80, 0, 1, 0, 0, 0, 0,
                           0,    0,    1,    'X',  0, 0, 1, 0, 1};
  EXPECT_TRUE(resolver::matches(query, sizeof(query), reply, sizeof(reply)));
  const unsigned positions[] = {0U, 1U, 4U, 5U, 16U, 18U};
  for (unsigned i : positions) {
    reply[i] ^= 1;
    EXPECT_FALSE(resolver::matches(query, sizeof(query), reply, sizeof(reply)));
    reply[i] ^= 1;
  }
  reply[2] &= 127;
  EXPECT_FALSE(resolver::matches(query, sizeof(query), reply, sizeof(reply)));
  reply[2] = 0x89;
  EXPECT_FALSE(resolver::matches(query, sizeof(query), reply, sizeof(reply)));
  reply[2] = 0x81;
  reply[12] = 0xc0;
  reply[13] = 12;
  libc_errno = EDOM;
  EXPECT_FALSE(resolver::matches(query, sizeof(query), reply, sizeof(reply)));
  EXPECT_EQ(int(libc_errno), EDOM);
  for (size_t size = 0; size < 12; ++size)
    EXPECT_FALSE(resolver::matches(query, sizeof(query), reply, size));
}
TEST(LlvmLibcResolverTransport, StatePacketFlagsAndNoConfigurationIO) {
  resolver::State state{};
  unsigned char packet[512];
  int n = resolver::make_query(state, ns_o_query, "x.test", 1, 1, nullptr, 0,
                               nullptr, packet, sizeof(packet));
  ASSERT_GT(n, 12);
  EXPECT_EQ(packet[2] & 1, 0);
  const auto *id = reinterpret_cast<const unsigned char *>(&state.id);
  EXPECT_EQ(id[0], packet[0]);
  EXPECT_EQ(id[1], packet[1]);
  state.options = RES_RECURSE;
  ASSERT_GT(resolver::make_query(state, ns_o_query, "x.test", 1, 1, nullptr, 0,
                                 nullptr, packet, sizeof(packet)),
            12);
  EXPECT_EQ(packet[2] & 1, 1);
  EXPECT_EQ(state._initialized, 0U);
  EXPECT_EQ(
      resolver::send_query(state, false, packet, 11, packet, sizeof(packet)),
      -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
  EXPECT_EQ(state.res_h_errno, NETDB_INTERNAL);
  EXPECT_EQ(resolver::query(state, false, "x", 1, 1, packet, 11, false), -1);
  EXPECT_EQ(int(libc_errno), EINVAL);
}
