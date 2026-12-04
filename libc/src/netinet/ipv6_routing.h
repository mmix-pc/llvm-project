//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#ifndef LLVM_LIBC_SRC_NETINET_IPV6_ROUTING_H
#define LLVM_LIBC_SRC_NETINET_IPV6_ROUTING_H
#include "src/__support/macros/config.h"
#include <netinet/in.h>
#include <netinet/ip6.h>
namespace LIBC_NAMESPACE_DECL {
namespace netinet_internal {
// These are buffer-format helpers. Constructing an RH0 does not enable sending
// this obsolete routing type through a kernel that rejects it.
inline socklen_t inet6_rth_space(int type, int segments) {
  return type == IPV6_RTHDR_TYPE_0 && segments >= 0 && segments <= 127
             ? 8 + 16 * segments
             : 0;
}
inline void *inet6_rth_init(void *bp, socklen_t bp_len, int type,
                            int segments) {
  socklen_t n = inet6_rth_space(type, segments);
  if (!bp || !n || bp_len < n)
    return nullptr;
  auto *p = static_cast<unsigned char *>(bp);
  for (unsigned i = 0; i < n; ++i)
    p[i] = 0;
  p[1] = static_cast<unsigned char>(segments * 2);
  return bp;
}
inline int inet6_rth_segments(const void *bp) {
  if (!bp)
    return -1;
  auto *p = static_cast<const unsigned char *>(bp);
  if (p[2] != IPV6_RTHDR_TYPE_0 || (p[1] & 1) || p[3] > p[1] / 2)
    return -1;
  return p[1] / 2;
}
inline int inet6_rth_add(void *bp, const in6_addr *addr) {
  int n = inet6_rth_segments(bp);
  if (n < 0 || !addr)
    return -1;
  auto *p = static_cast<unsigned char *>(bp);
  unsigned used = p[3];
  if (used >= static_cast<unsigned>(n))
    return -1;
  auto *s = reinterpret_cast<const unsigned char *>(addr);
  for (unsigned i = 0; i < 16; ++i)
    p[8 + used * 16 + i] = s[i];
  p[3] = static_cast<unsigned char>(used + 1);
  return 0;
}
inline in6_addr *inet6_rth_getaddr(const void *bp, int index) {
  int n = inet6_rth_segments(bp);
  if (index < 0 || index >= n)
    return nullptr;
  auto *p = static_cast<const unsigned char *>(bp);
  return reinterpret_cast<in6_addr *>(
      const_cast<unsigned char *>(p + 8 + index * 16));
}
inline int inet6_rth_reverse(const void *input, void *output) {
  int n = inet6_rth_segments(input);
  if (n < 0 || !output)
    return -1;
  // A bounded snapshot also handles partially overlapping buffers, not just
  // reversal in place. No pointer is retained after returning.
  unsigned char snapshot[8 + 127 * 16];
  auto *s = static_cast<const unsigned char *>(input);
  auto *d = static_cast<unsigned char *>(output);
  for (unsigned i = 0; i < 8 + static_cast<unsigned>(n) * 16; ++i)
    snapshot[i] = s[i];
  for (unsigned i = 0; i < 8; ++i)
    d[i] = snapshot[i];
  for (int i = 0; i < n; ++i)
    for (unsigned j = 0; j < 16; ++j)
      d[8 + i * 16 + j] = snapshot[8 + (n - 1 - i) * 16 + j];
  d[3] = static_cast<unsigned char>(n);
  return 0;
}
} // namespace netinet_internal
} // namespace LIBC_NAMESPACE_DECL
#endif
