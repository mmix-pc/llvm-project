// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef LLVM_LIBC_NETINET_IP_H
#define LLVM_LIBC_NETINET_IP_H
#include <linux/ip.h>
#include <netinet/in.h>
#define IPVERSION 4
#define IP_MAXPACKET 65535
#define MAXTTL 255
#define IPDEFTTL 64
#define MAX_IPOPTLEN 40
#define IP_RF 0x8000
#define IP_DF 0x4000
#define IP_MF 0x2000
#define IP_OFFMASK 0x1fff
#define IPTOS_DSCP_MASK 0xfc
#define IPTOS_DSCP(tos) ((tos) & IPTOS_DSCP_MASK)
#define IPTOS_DSCP_AF11 0x28
#define IPTOS_DSCP_AF12 0x30
#define IPTOS_DSCP_AF13 0x38
#define IPTOS_DSCP_AF21 0x48
#define IPTOS_DSCP_AF22 0x50
#define IPTOS_DSCP_AF23 0x58
#define IPTOS_DSCP_AF31 0x68
#define IPTOS_DSCP_AF32 0x70
#define IPTOS_DSCP_AF33 0x78
#define IPTOS_DSCP_AF41 0x88
#define IPTOS_DSCP_AF42 0x90
#define IPTOS_DSCP_AF43 0x98
#define IPTOS_DSCP_EF 0xb8
#define IPTOS_CLASS_CS0 0x00
#define IPTOS_CLASS_CS1 0x20
#define IPTOS_CLASS_CS2 0x40
#define IPTOS_CLASS_CS3 0x60
#define IPTOS_CLASS_CS4 0x80
#define IPTOS_CLASS_CS5 0xa0
#define IPTOS_CLASS_CS6 0xc0
#define IPTOS_CLASS_CS7 0xe0
#define IPTOS_CLASS_MASK 0xe0
#define IPTOS_CLASS(tos) ((tos) & IPTOS_CLASS_MASK)
#define IPTOS_CLASS_DEFAULT IPTOS_CLASS_CS0
#define IPTOS_LOWCOST 0x02
#if !defined(__LIBC_EXPLICIT_NAMESPACE) || defined(__LIBC_USE_DEFAULT)
struct ip {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
  unsigned int ip_hl : 4, ip_v : 4;
#else
  unsigned int ip_v : 4, ip_hl : 4;
#endif
  uint8_t ip_tos;
  uint16_t ip_len, ip_id, ip_off;
  uint8_t ip_ttl, ip_p;
  uint16_t ip_sum;
  struct in_addr ip_src, ip_dst;
};
#endif

#define IPFRAGTTL 60
#define IPOPT_DEBMEAS 0x40
#define IPOPT_SATID 136
#define IPOPT_SECURITY 130
#define IPOPT_SECUR_CONFID 0xf135
#define IPOPT_SECUR_EFTO 0x789a
#define IPOPT_SECUR_MMMM 0xbc4d
#define IPOPT_SECUR_RESTR 0xaf13
#define IPOPT_SECUR_SECRET 0xd788
#define IPOPT_SECUR_TOPSECRET 0x6bc5
#define IPOPT_SECUR_UNCLASS 0x0000
#define IPTOS_DSCP_LE 0x04
#define IPTOS_DSCP_VA 0xb0
#define IPTOS_ECN(x) ((x) & IPTOS_ECN_MASK)
#define IPTOS_ECN_CE 0x03
#define IPTOS_ECN_ECT0 0x02
#define IPTOS_ECN_ECT1 0x01
#define IPTOS_ECN_MASK 0x03
#define IPTOS_ECN_NOT_ECT 0x00
#define IPTTLDEC 1
#define IP_MSS 576

struct timestamp {
  uint8_t len;
  uint8_t ptr;
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
  unsigned int flags : 4;
  unsigned int overflow : 4;
#else
  unsigned int overflow : 4;
  unsigned int flags : 4;
#endif
  uint32_t data[9];
};

struct ip_timestamp {
  uint8_t ipt_code;
  uint8_t ipt_len;
  uint8_t ipt_ptr;
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
  unsigned int ipt_flg : 4;
  unsigned int ipt_oflw : 4;
#else
  unsigned int ipt_oflw : 4;
  unsigned int ipt_flg : 4;
#endif
  uint32_t data[9];
};

#endif
