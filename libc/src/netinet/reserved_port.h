//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#ifndef LLVM_LIBC_SRC_NETINET_RESERVED_PORT_H
#define LLVM_LIBC_SRC_NETINET_RESERVED_PORT_H
#include "hdr/errno_macros.h"
#include "src/__support/CPP/atomic.h"
#include "src/__support/libc_errno.h"
#include "src/sys/socket/bind.h"
#include "src/unistd/getpid.h"
#include <netinet/in.h>
namespace LIBC_NAMESPACE_DECL {
namespace netinet_internal {
inline uint16_t port_to_network(unsigned n) {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
  return __builtin_bswap16(static_cast<uint16_t>(n));
#else
  return static_cast<uint16_t>(n);
#endif
}
inline int reserved_bind(int fd, void *address, socklen_t length,
                         uint16_t &port) {
  static cpp::Atomic<unsigned> next{0};
  unsigned first = static_cast<unsigned>(LIBC_NAMESPACE::getpid()) +
                   next.fetch_add(1, cpp::MemoryOrder::RELAXED);
  // Try 600..1023 first, then the remaining conventional reserved range.
  // The kernel arbitrates races between threads and processes.
  for (unsigned i = 0; i < 512; ++i) {
    unsigned candidate =
        i < 424 ? 600 + (first + i) % 424 : 512 + (first + i - 424) % 88;
    port = port_to_network(candidate);
    int r = LIBC_NAMESPACE::bind(fd, static_cast<const sockaddr *>(address),
                                 length);
    if (r == 0)
      return 0;
    if (libc_errno != EADDRINUSE)
      return -1;
  }
  libc_errno = EADDRINUSE;
  return -1;
}
inline int bindresvport(int fd, sockaddr_in *result) {
  sockaddr_in address = {};
  if (result)
    address = *result;
  else
    address.sin_family = AF_INET;
  if (address.sin_family != AF_INET) {
    libc_errno = EAFNOSUPPORT;
    return -1;
  }
  int r = reserved_bind(fd, &address, sizeof(address), address.sin_port);
  if (r == 0 && result)
    *result = address;
  return r;
}
inline int bindresvport6(int fd, sockaddr_in6 *result) {
  sockaddr_in6 address = {};
  if (result)
    address = *result;
  else
    address.sin6_family = AF_INET6;
  if (address.sin6_family != AF_INET6) {
    libc_errno = EAFNOSUPPORT;
    return -1;
  }
  int r = reserved_bind(fd, &address, sizeof(address), address.sin6_port);
  if (r == 0 && result)
    *result = address;
  return r;
}
} // namespace netinet_internal
} // namespace LIBC_NAMESPACE_DECL
#endif
