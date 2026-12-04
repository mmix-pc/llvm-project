//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#ifndef LLVM_LIBC_SRC_NETINET_IPV6_OPTIONS_H
#define LLVM_LIBC_SRC_NETINET_IPV6_OPTIONS_H
#include "src/__support/macros/config.h"
#include <netinet/in.h>
#include <netinet/ip6.h>
#include <sys/socket.h>
namespace LIBC_NAMESPACE_DECL {
namespace netinet_internal {
inline void copy_bytes(void *dest, const void *source, size_t size) {
  auto *d = static_cast<unsigned char *>(dest);
  auto *s = static_cast<const unsigned char *>(source);
  for (size_t i = 0; i < size; ++i)
    d[i] = s[i];
}
inline bool option_extent(socklen_t n) { return n && n <= 2048 && !(n & 7); }
inline void pad_option(unsigned char *p, unsigned n) {
  if (!n)
    return;
  p[0] = n == 1 ? IP6OPT_PAD1 : IP6OPT_PADN;
  if (n > 1)
    p[1] = static_cast<unsigned char>(n - 2);
  for (unsigned i = 2; i < n; ++i)
    p[i] = 0;
}
inline int inet6_opt_init(void *extbuf, socklen_t extlen) {
  if (extbuf) {
    if (!option_extent(extlen))
      return -1;
    static_cast<unsigned char *>(extbuf)[1] =
        static_cast<unsigned char>(extlen / 8 - 1);
  }
  return 2;
}
inline int inet6_opt_append(void *extbuf, socklen_t extlen, int offset,
                            uint8_t type, socklen_t len, uint8_t align,
                            void **databufp) {
  if (offset < 2 || type < 2 || len > 255 || !align || align > 8 ||
      (align & (align - 1)) || align > len)
    return -1;
  unsigned start = static_cast<unsigned>(offset) + 2;
  unsigned pad = (0U - start) & (align - 1);
  unsigned total = start + pad + len;
  if (total > __INT_MAX__)
    return -1;
  if (extbuf) {
    if (!option_extent(extlen) || total > extlen || !databufp)
      return -1;
    auto *p = static_cast<unsigned char *>(extbuf);
    pad_option(p + offset, pad);
    p[start + pad - 2] = type;
    p[start + pad - 1] = static_cast<unsigned char>(len);
    *databufp = p + start + pad;
  }
  return static_cast<int>(total);
}
inline int inet6_opt_finish(void *extbuf, socklen_t extlen, int offset) {
  if (offset < 2 || offset > __INT_MAX__ - 7)
    return -1;
  unsigned pad = (0U - static_cast<unsigned>(offset)) & 7;
  if (extbuf) {
    if (!option_extent(extlen) || static_cast<unsigned>(offset) + pad > extlen)
      return -1;
    pad_option(static_cast<unsigned char *>(extbuf) + offset, pad);
  }
  return offset + pad;
}
inline int inet6_opt_set_val(void *databuf, int offset, void *val,
                             socklen_t vallen) {
  if (offset < 0 || vallen > static_cast<unsigned>(__INT_MAX__ - offset) ||
      (vallen && (!databuf || !val)))
    return -1;
  if (vallen)
    copy_bytes(static_cast<unsigned char *>(databuf) + offset, val, vallen);
  return offset + vallen;
}
inline int inet6_opt_get_val(void *databuf, int offset, void *val,
                             socklen_t vallen) {
  if (offset < 0 || vallen > static_cast<unsigned>(__INT_MAX__ - offset) ||
      (vallen && (!databuf || !val)))
    return -1;
  if (vallen)
    copy_bytes(val, static_cast<unsigned char *>(databuf) + offset, vallen);
  return offset + vallen;
}
// Bounds are checked before reading the option length, including PadN.
inline int option_end(const unsigned char *p, unsigned size, unsigned at) {
  if (at >= size)
    return -1;
  if (p[at] == IP6OPT_PAD1)
    return at + 1;
  if (size - at < 2 || p[at + 1] > size - at - 2)
    return -1;
  return at + 2 + p[at + 1];
}
inline int scan_option(void *extbuf, socklen_t extlen, int offset, int wanted,
                       uint8_t *typep, socklen_t *lenp, void **databufp) {
  if (!extbuf || !option_extent(extlen) || offset < 0 || offset == 1 || !lenp ||
      !databufp)
    return -1;
  auto *p = static_cast<unsigned char *>(extbuf);
  unsigned at = offset ? static_cast<unsigned>(offset) : 2;
  while (at < extlen) {
    int end = option_end(p, extlen, at);
    if (end < 0)
      return -1;
    if (p[at] > IP6OPT_PADN && (wanted < 0 || p[at] == wanted)) {
      if (typep)
        *typep = p[at];
      *lenp = p[at + 1];
      *databufp = p + at + 2;
      return end;
    }
    at = end;
  }
  return -1;
}
inline int inet6_opt_next(void *extbuf, socklen_t extlen, int offset,
                          uint8_t *typep, socklen_t *lenp, void **databufp) {
  if (!typep)
    return -1;
  return scan_option(extbuf, extlen, offset, -1, typep, lenp, databufp);
}
inline int inet6_opt_find(void *extbuf, socklen_t extlen, int offset,
                          uint8_t type, socklen_t *lenp, void **databufp) {
  return scan_option(extbuf, extlen, offset, type, nullptr, lenp, databufp);
}
inline int inet6_option_space(int nbytes) {
  if (nbytes < 0 || nbytes > 2046)
    return -1;
  return static_cast<int>(
      CMSG_SPACE((static_cast<unsigned>(nbytes) + 9) & ~7U));
}
inline bool legacy_type(const cmsghdr *cmsg) {
  return cmsg && cmsg->cmsg_level == IPPROTO_IPV6 &&
         (cmsg->cmsg_type == IPV6_HOPOPTS || cmsg->cmsg_type == IPV6_DSTOPTS);
}
inline int inet6_option_init(void *bp, cmsghdr **cmsgp, int type) {
  if (!bp || !cmsgp || (type != IPV6_HOPOPTS && type != IPV6_DSTOPTS))
    return -1;
  auto *c = static_cast<cmsghdr *>(bp);
  c->cmsg_len = CMSG_LEN(0);
  c->cmsg_level = IPPROTO_IPV6;
  c->cmsg_type = type;
  *cmsgp = c;
  return 0;
}
// RFC 2292 supplies no allocation size. The caller must reserve enough space.
// Validate the representable extension length before modifying the message.
inline uint8_t *inet6_option_alloc(cmsghdr *cmsg, int datalen, int multx,
                                   int plusy) {
  if (!legacy_type(cmsg) || datalen < 0 || datalen > 2048 ||
      (multx != 1 && multx != 2 && multx != 4 && multx != 8) || plusy < 0 ||
      plusy > 7 || cmsg->cmsg_len < CMSG_LEN(0) ||
      cmsg->cmsg_len > CMSG_LEN(2048))
    return nullptr;
  unsigned used = static_cast<unsigned>(cmsg->cmsg_len - CMSG_LEN(0));
  if (!used)
    used = 2;
  if (used < 2)
    return nullptr;
  unsigned pad = ((0U - used) & (multx - 1)) + plusy;
  unsigned end = used + pad + datalen;
  unsigned total = (end + 7) & ~7U;
  if (total > 2048)
    return nullptr;
  auto *p = CMSG_DATA(cmsg);
  if (cmsg->cmsg_len == CMSG_LEN(0))
    p[0] = 0;
  pad_option(p + used, pad);
  pad_option(p + end, total - end);
  p[1] = static_cast<unsigned char>(total / 8 - 1);
  cmsg->cmsg_len = CMSG_LEN(total);
  return p + used + pad;
}
inline int inet6_option_append(cmsghdr *cmsg, const uint8_t *typep, int multx,
                               int plusy) {
  if (!typep)
    return -1;
  unsigned length = typep[0] == IP6OPT_PAD1 ? 1 : typep[1] + 2;
  auto *p = netinet_internal::inet6_option_alloc(cmsg, length, multx, plusy);
  if (!p)
    return -1;
  copy_bytes(p, typep, length);
  return 0;
}
inline int legacy_scan(const cmsghdr *cmsg, uint8_t **tptrp, int wanted) {
  if (!legacy_type(cmsg) || !tptrp || cmsg->cmsg_len < CMSG_LEN(8) ||
      cmsg->cmsg_len > CMSG_LEN(2048))
    return -1;
  const auto *p = reinterpret_cast<const uint8_t *>(cmsg) + CMSG_LEN(0);
  unsigned size = (static_cast<unsigned>(p[1]) + 1) * 8;
  if (cmsg->cmsg_len < CMSG_LEN(size))
    return -1;
  unsigned at = 2;
  if (*tptrp) {
    // Scan from the start to reject pointers into the middle of an option.
    while (at < size && p + at != *tptrp) {
      int end = option_end(p, size, at);
      if (end < 0)
        return -1;
      at = end;
    }
    if (at == size)
      return -1;
    int end = option_end(p, size, at);
    if (end < 0)
      return -1;
    at = end;
  }
  while (at < size) {
    int end = option_end(p, size, at);
    if (end < 0)
      return -1;
    if (wanted < 0 || p[at] == wanted) {
      *tptrp = const_cast<uint8_t *>(p + at);
      return 0;
    }
    at = end;
  }
  *tptrp = nullptr;
  return -1;
}
inline int inet6_option_next(const cmsghdr *cmsg, uint8_t **tptrp) {
  return legacy_scan(cmsg, tptrp, -1);
}
inline int inet6_option_find(const cmsghdr *cmsg, uint8_t **tptrp, int type) {
  if (type < 0 || type > 255)
    return -1;
  return legacy_scan(cmsg, tptrp, type);
}
} // namespace netinet_internal
} // namespace LIBC_NAMESPACE_DECL
#endif
