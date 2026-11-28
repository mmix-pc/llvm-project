//===-- MMIX Linux bounded DNS transport ----------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#include "src/resolv/state.h"
#include "src/resolv/transport.h"
#include "hdr/poll_macros.h"
#include "hdr/time_macros.h"
#include "hdr/types/struct_pollfd.h"
#include "hdr/types/struct_timespec.h"
#include "src/netdb/linux/mmix/resolver.h"
namespace LIBC_NAMESPACE_DECL {
namespace mmix::resolver {
using ::LIBC_NAMESPACE::resolver::now;
using ::LIBC_NAMESPACE::resolver::exchange;
static int system_error(long result) {
  libc_errno = static_cast<int>(-result);
  return result == -ENOMEM ? EAI_MEMORY : EAI_SYSTEM;
}
struct Session {
  Config config;
  unsigned char *reply = nullptr;
  int64_t deadline = 0;
  ~Session() { ::free(reply); }
  int init() {
    int error = ::LIBC_NAMESPACE::resolver::snapshot(
        ::LIBC_NAMESPACE::resolver::default_state(), config, true);
    if (error)
      return error;
    reply = static_cast<unsigned char *>(::malloc(65535));
    if (!reply)
      return EAI_MEMORY;
    int64_t current = now();
    if (current < 0)
      return EAI_SYSTEM;
    deadline = current + int64_t(30000000000);
    return 0;
  }
  int query(const char *name, unsigned type, Answers &answer) {
    uint16_t id = 0;
    long r;
    do {
      int64_t current = now();
      if (current < 0)
        return EAI_SYSTEM;
      if (current >= deadline)
        return EAI_AGAIN;
      r = syscall_impl<long>(SYS_getrandom, &id, sizeof(id), 1);
    } while (r == -EINTR);
    if (r < 0)
      return r == -EAGAIN ? EAI_AGAIN : system_error(r);
    if (r != sizeof(id))
      return EAI_AGAIN;
    unsigned char packet[512];
    size_t query_size = make_query(name, type, id, packet);
    if (!query_size)
      return EAI_NONAME;
    if (!(config.options & RES_RECURSE)) packet[2] &= 254;
    if (config.options & (RES_USE_EDNS0 | RES_USE_DNSSEC)) {
      unsigned char opt[11] = {0, 0, 41, 4, 208, 0, 0, 0, 0, 0, 0};
      if (config.options & RES_USE_DNSSEC) opt[7] = 128;
      for (unsigned i = 0; i < sizeof(opt); ++i) packet[query_size++] = opt[i];
      packet[11] = 1;
    }
    for (unsigned round = 0; round < config.attempts; round++)
      for (unsigned i = 0; i < config.server_count; i++) {
        int64_t current = now();
        if (current < 0)
          return EAI_SYSTEM;
        if (current >= deadline)
          return EAI_AGAIN;
        int64_t until = current + int64_t(config.timeout) * 1000000000;
        if (until > deadline)
          until = deadline;
        size_t size = 0;
        unsigned server = (i + config.start_server) % config.server_count;
        bool tcp = config.options & RES_USEVC;
        int error = exchange(config.servers[server], packet, query_size, reply, size,
                             tcp, until);
        if (!error && !tcp && (reply[2] & 2) && !(config.options & RES_IGNTC))
          error = exchange(config.servers[server], packet, query_size, reply, size,
                           true, until);
        if (error == EAI_AGAIN)
          continue;
        if (error)
          return error;
        bool alias = false;
        error = parse_answer(reply, size, name, type, id, answer, alias,
                             config.options & RES_IGNTC);
        if (error == EAI_AGAIN)
          continue;
        if (error == EAI_NONAME && alias) {
          // A following query keeps the invocation deadline. Detect
          // cross-packet aliases with the caller's visited chain rather than
          // recursive calls.
          return 1;
        }
        return error;
      }
    return EAI_AGAIN;
  }
  int resolve(const char *name, unsigned type, Answers &answer) {
    struct Visited {
      Visited *next;
      char name[256];
    };
    struct History {
      Visited *head = nullptr;
      ~History() {
        while (head) {
          Visited *p = head;
          head = p->next;
          ::free(p);
        }
      }
    } history;
    char current[256];
    if (!copy(current, sizeof(current), name))
      return EAI_NONAME;
    for (;;) {
      for (Visited *p = history.head; p; p = p->next)
        if (same(p->name, current))
          return EAI_FAIL;
      auto *entry = static_cast<Visited *>(::malloc(sizeof(Visited)));
      if (!entry)
        return EAI_MEMORY;
      copy(entry->name, sizeof(entry->name), current);
      entry->next = history.head;
      history.head = entry;
      int result = query(current, type, answer);
      if (result != 1)
        return result;
      copy(current, sizeof(current), answer.canonical);
    }
  }
};
int dns_lookup(const char *name, bool ipv4, bool ipv6, Answers &answers,
               bool v4_fallback) {
  Session session;
  int error = session.init();
  if (error)
    return error;
  size_t n = length(name);
  if (!n || n >= 256)
    return EAI_NONAME;
  bool absolute = name[n - 1] == '.';
  unsigned dots = 0;
  for (size_t i = 0; i < n; i++)
    if (name[i] == '.')
      dots++;
  bool saw_no_data = false;
  bool original_first = absolute || dots >= session.config.ndots;
  bool search = !absolute && ((!dots && (session.config.options & RES_DEFNAMES)) ||
                              (dots && (session.config.options & RES_DNSRCH)));
  if (!session.config.search_count && *session.config.domain) {
    copy(session.config.search[0], sizeof(session.config.search[0]), session.config.domain);
    session.config.search_count = 1;
  }
  unsigned suffixes = search ? session.config.search_count : 0;
  if (!(session.config.options & RES_DNSRCH) && suffixes) suffixes = 1;
  for (unsigned candidate = 0; candidate <= suffixes; candidate++) {
    char query[512];
    if ((original_first && candidate == 0) ||
        (!original_first && candidate == suffixes))
      copy(query, sizeof(query), name);
    else {
      unsigned index = original_first ? candidate - 1 : candidate;
      copy(query, sizeof(query), name);
      query[n] = '.';
      copy(query + n + 1, sizeof(query) - n - 1, session.config.search[index]);
    }
    bool success = false;
    if (ipv6) {
      error = session.resolve(query, 28, answers);
      if (error && error != EAI_NONAME)
        return error;
      success = !error;
    }
    char first_canonical[256] = {};
    if (success)
      copy(first_canonical, sizeof(first_canonical), answers.canonical);
    if (ipv4 && !(v4_fallback && success)) {
      error = session.resolve(query, 1, answers);
      if (error && error != EAI_NONAME)
        return error;
      success = success || !error;
    }
    if (success) {
      if (*first_canonical)
        copy(answers.canonical, sizeof(answers.canonical), first_canonical);
      return 0;
    }
    saw_no_data = saw_no_data || answers.no_data;
    answers.clear();
  }
  answers.no_data = saw_no_data;
  return EAI_NONAME;
}
int dns_reverse(const char *name, char output[256], bool *no_data) {
  if (no_data) *no_data = false;
  Session session;
  int error = session.init();
  if (error)
    return error;
  Answers answers;
  error = session.resolve(name, 12, answers);
  if (no_data) *no_data = answers.no_data;
  if (!error)
    copy(output, 256, answers.canonical);
  return error;
}
} // namespace mmix::resolver
} // namespace LIBC_NAMESPACE_DECL
