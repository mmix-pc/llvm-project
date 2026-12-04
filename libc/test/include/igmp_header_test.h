//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include <netinet/igmp.h>

#ifdef __cplusplus
#define CHECK static_assert
#define TYPEOF(x) decltype(x)
#define SAME(a, b) __is_same(a, b)
#else
#define CHECK _Static_assert
#define TYPEOF(x) __typeof__(x)
#define SAME(a, b) __builtin_types_compatible_p(a, b)
#endif
CHECK(sizeof(struct igmp) == 8, "IGMP wire header size");
CHECK(__builtin_offsetof(struct igmp, igmp_type) == 0, "type offset");
CHECK(__builtin_offsetof(struct igmp, igmp_code) == 1, "code offset");
CHECK(__builtin_offsetof(struct igmp, igmp_cksum) == 2, "checksum offset");
CHECK(__builtin_offsetof(struct igmp, igmp_group) == 4, "group offset");
CHECK(SAME(TYPEOF(((struct igmp *)0)->igmp_type), uint8_t), "type width");
CHECK(SAME(TYPEOF(((struct igmp *)0)->igmp_code), uint8_t), "code width");
CHECK(SAME(TYPEOF(((struct igmp *)0)->igmp_cksum), uint16_t), "checksum width");
CHECK(SAME(TYPEOF(((struct igmp *)0)->igmp_group), struct in_addr),
      "group type");
CHECK(IGMP_MINLEN == 8 && IGMP_MEMBERSHIP_QUERY == 0x11 &&
          IGMP_V1_MEMBERSHIP_REPORT == 0x12 &&
          IGMP_V2_MEMBERSHIP_REPORT == 0x16 && IGMP_V2_LEAVE_GROUP == 0x17,
      "membership messages");
CHECK(IGMP_DVMRP == 0x13 && IGMP_PIM == 0x14 && IGMP_TRACE == 0x15 &&
          IGMP_MTRACE_RESP == 0x1e && IGMP_MTRACE == 0x1f &&
          IGMP_MRDISC_ADV == 0x30,
      "routing messages");
CHECK(IGMP_MAX_HOST_REPORT_DELAY == 10 && IGMP_TIMER_SCALE == 10, "timers");
CHECK(IGMP_DELAYING_MEMBER == 1 && IGMP_IDLE_MEMBER == 2 &&
          IGMP_LAZY_MEMBER == 3 && IGMP_SLEEPING_MEMBER == 4 &&
          IGMP_AWAKENING_MEMBER == 5 && IGMP_v1_ROUTER == 1 &&
          IGMP_v2_ROUTER == 2,
      "compatibility states");
CHECK(IGMP_HOST_MEMBERSHIP_QUERY == IGMP_MEMBERSHIP_QUERY &&
          IGMP_HOST_MEMBERSHIP_REPORT == IGMP_V1_MEMBERSHIP_REPORT &&
          IGMP_HOST_NEW_MEMBERSHIP_REPORT == IGMP_V2_MEMBERSHIP_REPORT &&
          IGMP_HOST_LEAVE_MESSAGE == IGMP_V2_LEAVE_GROUP,
      "historical aliases");

static int check_igmp_header(void) {
  struct igmp packet;
  packet.igmp_type = IGMP_V2_MEMBERSHIP_REPORT;
  packet.igmp_code = 0;
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
  packet.igmp_cksum = 0x1234;
  packet.igmp_group.s_addr = 0xe0000001;
#else
  packet.igmp_cksum = __builtin_bswap16(0x1234);
  packet.igmp_group.s_addr = __builtin_bswap32(0xe0000001);
#endif
  const unsigned char expected[] = {0x16, 0, 0x12, 0x34, 0xe0, 0, 0, 1};
  const unsigned char *bytes = (const unsigned char *)&packet;
  for (unsigned i = 0; i < sizeof(expected); ++i)
    if (bytes[i] != expected[i])
      return 1;
  return 0;
}
