//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#ifndef LLVM_LIBC_SRC_NETINET_ETHER_DATABASE_H
#define LLVM_LIBC_SRC_NETINET_ETHER_DATABASE_H
#include "hdr/errno_macros.h"
#include "src/__support/libc_errno.h"
#include "src/__support/net/text_database.h"
#include "src/netinet/ether_aton_r.h"
#include <netinet/ether.h>
namespace LIBC_NAMESPACE_DECL {
namespace netinet_internal {
inline bool ether_space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
inline int ether_line(const char *line, ether_addr *addr, char *hostname) {
  if (!line || !addr || !hostname) {
    libc_errno = EINVAL;
    return -1;
  }
  ether_addr parsed;
  if (!LIBC_NAMESPACE::ether_aton_r(line, &parsed))
    return -1;
  while (*line && !ether_space(*line))
    ++line;
  while (ether_space(*line))
    ++line;
  if (!*line || *line == '#')
    return -1;
  // The historical interface has no hostname capacity. It is the caller's
  // responsibility to provide storage for the complete token and terminator.
  char *out = hostname;
  while (*line && *line != '#' && !ether_space(*line))
    *out++ = *line++;
  *out = 0;
  *addr = parsed;
  return 0;
}
inline int ether_ntohost(char *hostname, const ether_addr *addr) {
  if (!hostname || !addr) {
    libc_errno = EINVAL;
    return -1;
  }
  internal_netdb::Database db{"/etc/ethers"};
  int result = -1, error = ENOENT;
  while (db.next()) {
    ether_addr parsed;
    if (!LIBC_NAMESPACE::ether_aton_r(db.tokens[0], &parsed))
      continue;
    bool equal = true;
    for (unsigned i = 0; i < 6; ++i)
      equal &= parsed.ether_addr_octet[i] == addr->ether_addr_octet[i];
    if (!equal)
      continue;
    char *out = hostname;
    for (const char *s = db.tokens[1]; *s; ++s)
      *out++ = *s;
    *out = 0;
    result = 0;
    break;
  }
  if (db.error)
    error = db.error;
  int saved = libc_errno;
  db.end();
  libc_errno = result == 0 ? saved : error;
  return result;
}
} // namespace netinet_internal
} // namespace LIBC_NAMESPACE_DECL
#endif
