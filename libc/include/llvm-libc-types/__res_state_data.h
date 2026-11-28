// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_TYPES_RES_STATE_DATA_H
#define LLVM_LIBC_TYPES_RES_STATE_DATA_H
// Include after sockaddr_in and sockaddr_storage declarations. Private snapshot
// fields are reserved to the implementation, not a glibc ABI representation.
struct __res_server { struct sockaddr_storage address; unsigned size; };
struct __res_config_snapshot {
 struct __res_server servers[3]; unsigned server_count;
 char search[6][256]; unsigned search_count;
 unsigned ndots, timeout, attempts;
 unsigned long options; unsigned start_server;
 char domain[256];
};
struct __res_state {
 int retrans, retry; unsigned long options; int nscount;
 struct sockaddr_in nsaddr_list[3]; unsigned short id; unsigned ndots;
 char *dnsrch[7]; char defdname[256]; int res_h_errno;
 unsigned _initialized, _pinned, _rotation;
 char _search[6][256]; struct __res_config_snapshot _snapshot;
};
#endif
