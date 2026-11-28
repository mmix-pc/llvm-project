// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/resolv/config.h"
#include "hdr/netdb_macros.h"
#include "hdr/sys_socket_macros.h"
#include "hdr/types/struct_sockaddr_in6.h"
#include "src/__support/endian_internal.h"
#include "src/__support/net/text_database.h"
#include "src/arpa/inet/inet_pton.h"
namespace LIBC_NAMESPACE_DECL {
namespace resolver {
namespace {
struct File : internal_netdb::Database {
  explicit File(const char *p) : Database{p} {}
  ~File() { end(); }
};
bool equal(const char *a, const char *b) {
  while (*a && *a == *b) {
    ++a;
    ++b;
  }
  return *a == *b;
}
unsigned char lower(unsigned char c) {
  return c >= 'A' && c <= 'Z' ? static_cast<unsigned char>(c + 32) : c;
}
bool same(const char *a, const char *b) {
  while (*a && lower(*a) == lower(*b)) {
    ++a;
    ++b;
  }
  return *a == *b;
}
bool bytes_equal(const void *a, const void *b, size_t n) {
  auto *x = static_cast<const unsigned char *>(a),
       *y = static_cast<const unsigned char *>(b);
  for (size_t i = 0; i < n; ++i)
    if (x[i] != y[i])
      return false;
  return true;
}
bool copy(char *out, size_t size, const char *text) {
  size_t n = 0;
  while (text[n])
    ++n;
  if (n >= size)
    return false;
  for (size_t i = 0; i <= n; ++i)
    out[i] = text[i];
  return true;
}
bool domain(char out[256], const char *text) {
  const char *p = text;
  size_t total = 1;
  if (!*p)
    return false;
  while (*p) {
    const char *start = p;
    while (*p && *p != '.')
      ++p;
    size_t n = static_cast<size_t>(p - start);
    if (!n || n > 63 || total + n + 1 > 255)
      return false;
    total += n + 1;
    if (*p)
      ++p;
  }
  size_t n = static_cast<size_t>(p - text);
  if (n && text[n - 1] == '.')
    --n;
  if (n >= 256)
    return false;
  for (size_t i = 0; i < n; ++i)
    out[i] = static_cast<char>(lower(text[i]));
  out[n] = 0;
  return true;
}
} // namespace
static bool setting(const char *s, const char *key, unsigned low, unsigned high,
                    unsigned &result) {
  while (*key && *key == *s) {
    ++key;
    ++s;
  }
  if (*key || *s++ != ':')
    return false;
  if (!*s)
    return false;
  unsigned value = 0;
  for (; *s; s++) {
    if (*s < '0' || *s > '9')
      return false;
    unsigned d = static_cast<unsigned>(*s - '0');
    if (value <= high)
      value = value * 10 + d;
  }
  result = value < low ? low : value > high ? high : value;
  return true;
}
int read_config(Config &config, const char *path) {
  File file(path);
  while (file.next()) {
    char **t = file.tokens;
    if (equal(t[0], "nameserver")) {
      Server candidate{};
      auto *v4 = reinterpret_cast<sockaddr_in *>(&candidate.address);
      auto *v6 = reinterpret_cast<sockaddr_in6 *>(&candidate.address);
      if (LIBC_NAMESPACE::inet_pton(AF_INET, t[1], &v4->sin_addr) == 1) {
        v4->sin_family = AF_INET;
        v4->sin_port = Endian::to_big_endian(uint16_t(53));
        candidate.size = sizeof(*v4);
      } else if (LIBC_NAMESPACE::inet_pton(AF_INET6, t[1], &v6->sin6_addr) ==
                 1) {
        v6->sin6_family = AF_INET6;
        v6->sin6_port = Endian::to_big_endian(uint16_t(53));
        candidate.size = sizeof(*v6);
      } else
        continue;
      bool duplicate = false;
      for (unsigned i = 0; i < config.server_count; i++)
        if (candidate.size == config.servers[i].size &&
            bytes_equal(&candidate.address, &config.servers[i].address,
                        candidate.size))
          duplicate = true;
      if (!duplicate && config.server_count < 3)
        config.servers[config.server_count++] = candidate;
    } else if (equal(t[0], "search") || equal(t[0], "domain")) {
      char selected[6][256] = {};
      unsigned count = 0;
      size_t end = equal(t[0], "domain") ? 2 : file.count;
      for (size_t i = 1; i < end && count < 6; i++) {
        char name[256];
        if (!domain(name, t[i]))
          continue;
        bool duplicate = false;
        for (unsigned j = 0; j < count; j++)
          if (same(selected[j], name))
            duplicate = true;
        if (!duplicate)
          copy(selected[count++], 256, name);
      }
      if (count) {
        config.search_count = count;
        for (unsigned i = 0; i < count; i++)
          copy(config.search[i], 256, selected[i]);
      }
    } else if (equal(t[0], "options")) {
      for (size_t i = 1; i < file.count; i++) {
        setting(t[i], "ndots", 0, 15, config.ndots);
        setting(t[i], "timeout", 1, 30, config.timeout);
        setting(t[i], "attempts", 1, 5, config.attempts);
      }
    }
  }
  if (file.error)
    return file.error == ENOMEM ? EAI_MEMORY : EAI_SYSTEM;
  if (config.search_count)
    copy(config.domain, 256, config.search[0]);
  return config.server_count ? 0 : EAI_FAIL;
}
} // namespace resolver
} // namespace LIBC_NAMESPACE_DECL
