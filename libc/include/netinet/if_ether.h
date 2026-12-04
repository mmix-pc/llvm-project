// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef LLVM_LIBC_NETINET_IF_ETHER_H
#define LLVM_LIBC_NETINET_IF_ETHER_H
#include "../llvm-libc-types/struct_ether_addr.h"
#include <linux/if_ether.h>
#include <net/if_arp.h>
struct ether_header {
  unsigned char ether_dhost[ETH_ALEN];
  unsigned char ether_shost[ETH_ALEN];
  __UINT16_TYPE__ ether_type;
} __attribute__((packed));
struct ether_arp {
  struct arphdr ea_hdr;
  unsigned char arp_sha[ETH_ALEN];
  unsigned char arp_spa[4];
  unsigned char arp_tha[ETH_ALEN];
  unsigned char arp_tpa[4];
};
#define arp_hrd ea_hdr.ar_hrd
#define arp_pro ea_hdr.ar_pro
#define arp_hln ea_hdr.ar_hln
#define arp_pln ea_hdr.ar_pln
#define arp_op ea_hdr.ar_op
#define ETHERTYPE_IP ETH_P_IP
#define ETHERTYPE_ARP ETH_P_ARP
#define ETHER_ADDR_LEN ETH_ALEN
#define ETHER_TYPE_LEN 2
#define ETHER_CRC_LEN ETH_FCS_LEN
#define ETHER_HDR_LEN ETH_HLEN
#define ETHER_MIN_LEN (ETH_ZLEN + ETH_FCS_LEN)
#define ETHER_MAX_LEN (ETH_FRAME_LEN + ETH_FCS_LEN)
#define ETHERMTU ETH_DATA_LEN
#define ETHERTYPE_IP ETH_P_IP
#define ETHERTYPE_ARP ETH_P_ARP
#define ETHERTYPE_REVARP ETH_P_RARP
#define ETHERTYPE_IPV6 ETH_P_IPV6
#define ETHERTYPE_VLAN ETH_P_8021Q

#define ETHERMIN (ETHER_MIN_LEN - ETHER_HDR_LEN - ETHER_CRC_LEN)
#define ETHERTYPE_AARP 0x80F3
#define ETHERTYPE_AT 0x809B
#define ETHERTYPE_IPX 0x8137
#define ETHERTYPE_LOOPBACK 0x9000
#define ETHERTYPE_NTRAILER 16
#define ETHERTYPE_PUP 0x0200
#define ETHERTYPE_SPRITE 0x0500
#define ETHERTYPE_TRAIL 0x1000
#define ETHER_IS_VALID_LEN(foo)                                                \
  ((foo) >= ETHER_MIN_LEN && (foo) <= ETHER_MAX_LEN)
#define ETHER_MAP_IP_MULTICAST(ipaddr, enaddr)                                 \
  do {                                                                         \
    const unsigned char *__llvm_ip = (const unsigned char *)(ipaddr);          \
    unsigned char *__llvm_mac = (unsigned char *)(enaddr);                     \
    __llvm_mac[0] = 1;                                                         \
    __llvm_mac[1] = 0;                                                         \
    __llvm_mac[2] = 0x5e;                                                      \
    __llvm_mac[3] = __llvm_ip[1] & 0x7f;                                       \
    __llvm_mac[4] = __llvm_ip[2];                                              \
    __llvm_mac[5] = __llvm_ip[3];                                              \
  } while (0)

#endif
