//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#ifndef LLVM_LIBC_SRC_NETINET_SOURCE_FILTER_H
#define LLVM_LIBC_SRC_NETINET_SOURCE_FILTER_H
#include "hdr/errno_macros.h"
#include "src/__support/libc_errno.h"
#include "src/stdlib/free.h"
#include "src/stdlib/malloc.h"
#include "src/sys/socket/getsockopt.h"
#include "src/sys/socket/setsockopt.h"
#include <netinet/in.h>
namespace LIBC_NAMESPACE_DECL {
namespace netinet_internal {
inline int filter_error(int e) {
  libc_errno = e;
  return -1;
}
inline void filter_copy(void *d, const void *s, size_t n) {
  auto *dst = static_cast<unsigned char *>(d);
  auto *src = static_cast<const unsigned char *>(s);
  for (size_t i = 0; i < n; ++i)
    dst[i] = src[i];
}
struct FilterBuffer {
  void *data = nullptr;
  socklen_t length = 0;
  bool allocate(size_t header, size_t element, uint32_t count, size_t minimum) {
    if (count > (static_cast<size_t>(__INT_MAX__) - header) / element) {
      libc_errno = EINVAL;
      return false;
    }
    length = static_cast<socklen_t>(header + element * count);
    size_t size = length < minimum ? minimum : length;
    data = LIBC_NAMESPACE::malloc(size);
    if (!data) {
      libc_errno = ENOMEM;
      return false;
    }
    auto *bytes = static_cast<unsigned char *>(data);
    for (size_t i = 0; i < size; ++i)
      bytes[i] = 0;
    return true;
  }
  ~FilterBuffer() {
    int error = libc_errno;
    LIBC_NAMESPACE::free(data);
    libc_errno = error;
  }
};
inline bool filter_mode(uint32_t mode) {
  return mode == MCAST_INCLUDE || mode == MCAST_EXCLUDE;
}
inline int getipv4sourcefilter(int fd, in_addr interface, in_addr group,
                               uint32_t *fmode, uint32_t *numsrc,
                               in_addr *slist) {
  if (!fmode || !numsrc || (*numsrc && !slist))
    return filter_error(EINVAL);
  uint32_t capacity = *numsrc;
  constexpr size_t header = __builtin_offsetof(ip_msfilter, imsf_slist);
  FilterBuffer buffer;
  if (!buffer.allocate(header, sizeof(in_addr), capacity, sizeof(ip_msfilter)))
    return -1;
  auto *request = static_cast<ip_msfilter *>(buffer.data);
  request->imsf_interface = interface;
  request->imsf_multiaddr = group;
  request->imsf_numsrc = capacity;
  socklen_t length = buffer.length;
  if (LIBC_NAMESPACE::getsockopt(fd, IPPROTO_IP, IP_MSFILTER, request,
                                 &length) < 0)
    return -1;
  uint32_t count =
      request->imsf_numsrc < capacity ? request->imsf_numsrc : capacity;
  if (length < header || length - header < count * sizeof(in_addr))
    return filter_error(EIO);
  filter_copy(slist, request->imsf_slist, count * sizeof(in_addr));
  *fmode = request->imsf_fmode;
  *numsrc = request->imsf_numsrc;
  return 0;
}
inline int setipv4sourcefilter(int fd, in_addr interface, in_addr group,
                               uint32_t fmode, uint32_t numsrc,
                               const in_addr *slist) {
  if (!filter_mode(fmode) || (numsrc && !slist))
    return filter_error(EINVAL);
  FilterBuffer buffer;
  if (!buffer.allocate(__builtin_offsetof(ip_msfilter, imsf_slist),
                       sizeof(in_addr), numsrc, sizeof(ip_msfilter)))
    return -1;
  auto *request = static_cast<ip_msfilter *>(buffer.data);
  request->imsf_interface = interface;
  request->imsf_multiaddr = group;
  request->imsf_fmode = fmode;
  request->imsf_numsrc = numsrc;
  filter_copy(request->imsf_slist, slist, numsrc * sizeof(in_addr));
  return LIBC_NAMESPACE::setsockopt(fd, IPPROTO_IP, IP_MSFILTER, request,
                                    buffer.length);
}
inline int filter_level(const sockaddr *group, socklen_t size) {
  if (!group || size < sizeof(sa_family_t))
    return filter_error(EINVAL);
  if (group->sa_family == AF_INET && size == sizeof(sockaddr_in))
    return IPPROTO_IP;
  if (group->sa_family == AF_INET6 && size == sizeof(sockaddr_in6))
    return IPPROTO_IPV6;
  return filter_error(EINVAL);
}
inline bool source_families(const sockaddr_storage *list, uint32_t count,
                            sa_family_t family) {
  for (uint32_t i = 0; i < count; ++i)
    if (list[i].ss_family != family)
      return false;
  return true;
}
inline int getsourcefilter(int fd, uint32_t interface, const sockaddr *group,
                           socklen_t grouplen, uint32_t *fmode,
                           uint32_t *numsrc, sockaddr_storage *slist) {
  int level = filter_level(group, grouplen);
  if (level < 0)
    return -1;
  if (!fmode || !numsrc || (*numsrc && !slist))
    return filter_error(EINVAL);
  uint32_t capacity = *numsrc;
  constexpr size_t header = __builtin_offsetof(group_filter, gf_slist);
  FilterBuffer buffer;
  if (!buffer.allocate(header, sizeof(sockaddr_storage), capacity,
                       sizeof(group_filter)))
    return -1;
  auto *request = static_cast<group_filter *>(buffer.data);
  request->gf_interface = interface;
  request->gf_numsrc = capacity;
  filter_copy(&request->gf_group, group, grouplen);
  socklen_t length = buffer.length;
  if (LIBC_NAMESPACE::getsockopt(fd, level, MCAST_MSFILTER, request, &length) <
      0)
    return -1;
  uint32_t count =
      request->gf_numsrc < capacity ? request->gf_numsrc : capacity;
  if (length < header || length - header < count * sizeof(sockaddr_storage))
    return filter_error(EIO);
  filter_copy(slist, request->gf_slist, count * sizeof(sockaddr_storage));
  *fmode = request->gf_fmode;
  *numsrc = request->gf_numsrc;
  return 0;
}
inline int setsourcefilter(int fd, uint32_t interface, const sockaddr *group,
                           socklen_t grouplen, uint32_t fmode, uint32_t numsrc,
                           const sockaddr_storage *slist) {
  int level = filter_level(group, grouplen);
  if (level < 0)
    return -1;
  if (!filter_mode(fmode) || (numsrc && !slist))
    return filter_error(EINVAL);
  FilterBuffer buffer;
  // Check size arithmetic before walking the caller's source array.
  if (!buffer.allocate(__builtin_offsetof(group_filter, gf_slist),
                       sizeof(sockaddr_storage), numsrc, sizeof(group_filter)))
    return -1;
  if (!source_families(slist, numsrc, group->sa_family))
    return filter_error(EINVAL);
  auto *request = static_cast<group_filter *>(buffer.data);
  request->gf_interface = interface;
  request->gf_fmode = fmode;
  request->gf_numsrc = numsrc;
  filter_copy(&request->gf_group, group, grouplen);
  filter_copy(request->gf_slist, slist, numsrc * sizeof(sockaddr_storage));
  return LIBC_NAMESPACE::setsockopt(fd, level, MCAST_MSFILTER, request,
                                    buffer.length);
}
} // namespace netinet_internal
} // namespace LIBC_NAMESPACE_DECL
#endif
