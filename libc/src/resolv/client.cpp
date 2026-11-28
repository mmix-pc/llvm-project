// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/resolv/client.h"
#include "hdr/func/free.h"
#include "hdr/func/malloc.h"
#include "hdr/netdb_macros.h"
#include "src/__support/OSUtil/linux/syscall_wrappers/getrandom.h"
#include "src/__support/net/host_error.h"
#include "src/resolv/query.h"
#include "src/resolv/transport.h"
namespace LIBC_NAMESPACE_DECL {
namespace resolver {
namespace {
int fail(State &state, bool legacy, int host_error, int error) {
  state.res_h_errno = host_error;
  if (legacy)
    internal_netdb::host_error = host_error;
  libc_errno = error;
  return -1;
}
int failure(State &state, bool legacy, int result) {
  if (result == EAI_AGAIN)
    return fail(state, legacy, TRY_AGAIN, libc_errno);
  if (result == EAI_FAIL)
    return fail(state, legacy, NO_RECOVERY, EMSGSIZE);
  if (result == EAI_MEMORY)
    return fail(state, legacy, NETDB_INTERNAL, ENOMEM);
  return fail(state, legacy, NETDB_INTERNAL,
              libc_errno ? int(libc_errno) : EINVAL);
}
void success(State &state, bool legacy) {
  state.res_h_errno = 0;
  if (legacy)
    internal_netdb::host_error = 0;
}
struct Reply {
  unsigned char *data = static_cast<unsigned char *>(::malloc(65535));
  ~Reply() { ::free(data); }
};
int send(const Config &config, unsigned char *packet, size_t packet_size,
         Reply &reply, size_t &size, bool &tcp, int64_t deadline,
         bool retry_answers = false) {
  for (unsigned round = 0; round < config.attempts; ++round) {
    for (unsigned index = 0; index < config.server_count; ++index) {
      int64_t current = now();
      if (current < 0)
        return EAI_SYSTEM;
      if (current >= deadline) {
        libc_errno = ETIMEDOUT;
        return EAI_AGAIN;
      }
      int64_t until = current + int64_t(config.timeout) * 1000000000;
      if (until > deadline)
        until = deadline;
      unsigned server = (config.start_server + index) % config.server_count;
      tcp = (config.options & RES_USEVC) || packet_size > 512;
      int error = exchange(config.servers[server], packet, packet_size,
                           reply.data, size, tcp, until);
      if (!error && !tcp && (reply.data[2] & 2) &&
          !(config.options & RES_IGNTC)) {
        tcp = true;
        error = exchange(config.servers[server], packet, packet_size,
                         reply.data, size, true, until);
      }
      if (error == EAI_AGAIN)
        continue;
      if (!error && retry_answers &&
          ((reply.data[3] & 15) == 2 || (reply.data[3] & 15) == 5) &&
          (index + 1 < config.server_count || round + 1 < config.attempts))
        continue;
      return error;
    }
  }
  return EAI_AGAIN;
}
int copy_reply(const Reply &reply, size_t size, bool tcp, unsigned char *answer,
               int length) {
  size_t count =
      static_cast<size_t>(length) < size ? static_cast<size_t>(length) : size;
  for (size_t i = 0; i < count; ++i)
    answer[i] = reply.data[i];
  if (tcp && count < size)
    answer[2] |= 2;
  return static_cast<int>(tcp ? size : count);
}
int query_one(State &state, bool legacy, const Config &config, const char *name,
              int rr_class, int type, unsigned char *answer, int length,
              Reply &reply, int64_t deadline) {
  unsigned char packet[NS_HFIXEDSZ + NS_MAXCDNAME + NS_QFIXEDSZ + 11];
  int count = make_query(state, ns_o_query, name, rr_class, type, nullptr, 0,
                         nullptr, packet, sizeof(packet));
  if (count < 0)
    return fail(state, legacy, NO_RECOVERY, libc_errno);
  if (config.options & (RES_USE_EDNS0 | RES_USE_DNSSEC)) {
    // RFC 6891 OPT with a 1232-byte UDP payload and optional DO request bit.
    auto *opt = packet + count;
    for (unsigned i = 0; i < 11; ++i)
      opt[i] = 0;
    dns::put16(opt + 1, 41);
    dns::put16(opt + 3, 1232);
    if (config.options & RES_USE_DNSSEC)
      opt[7] = 128;
    dns::put16(packet + 10, 1);
    count += 11;
  }
  size_t size = 0;
  bool tcp = false;
  int error = send(config, packet, static_cast<size_t>(count), reply, size, tcp,
                   deadline, true);
  if (error)
    return failure(state, legacy, error);
  unsigned rcode = reply.data[3] & 15;
  if (rcode == 3)
    return fail(state, legacy, HOST_NOT_FOUND, ENOENT);
  if (rcode == 2)
    return fail(state, legacy, TRY_AGAIN, EAGAIN);
  if (rcode)
    return fail(state, legacy, NO_RECOVERY, EIO);
  if (!dns::get16(reply.data + 6))
    return fail(state, legacy, NO_DATA, ENOENT);
  success(state, legacy);
  return copy_reply(reply, size, tcp, answer, length);
}
} // namespace
int make_query(State &state, int op, const char *name, int rr_class, int type,
               const unsigned char *data, int datalen,
               const unsigned char *newrr, unsigned char *buffer, int length) {
  int result = dns::make_query(op, name, rr_class, type, data, datalen, newrr,
                               buffer, length, linux_syscalls::getrandom);
  if (result >= 0) {
    if (!(state.options & RES_RECURSE))
      buffer[2] &= 254;
    // The legacy id field stores the two wire bytes, independent of endianness.
    auto *id = reinterpret_cast<unsigned char *>(&state.id);
    id[0] = buffer[0];
    id[1] = buffer[1];
  }
  return result;
}
int send_query(State &state, bool legacy, const unsigned char *packet,
               int count, unsigned char *answer, int length) {
  if (!packet || count < 12 || count > 65535 || !answer || length < 12)
    return fail(state, legacy, NETDB_INTERNAL, EINVAL);
  Config config;
  int error = snapshot(state, config, legacy);
  if (error)
    return error == EAI_FAIL ? fail(state, legacy, NETDB_INTERNAL, EINVAL)
                             : failure(state, legacy, error);
  Reply reply;
  if (!reply.data)
    return fail(state, legacy, NETDB_INTERNAL, ENOMEM);
  int64_t current = now();
  if (current < 0)
    return failure(state, legacy, EAI_SYSTEM);
  size_t size = 0;
  bool tcp = false;
  // exchange never modifies the request; its shared transfer helper accepts a
  // mutable pointer for its receive branch.
  error = send(config, const_cast<unsigned char *>(packet),
               static_cast<size_t>(count), reply, size, tcp,
               current + int64_t(30000000000));
  if (error)
    return failure(state, legacy, error);
  success(state, legacy);
  return copy_reply(reply, size, tcp, answer, length);
}
int query(State &state, bool legacy, const char *name, int rr_class, int type,
          unsigned char *answer, int length, bool search) {
  if (!name || !answer || length < 12)
    return fail(state, legacy, NETDB_INTERNAL, EINVAL);
  size_t n = 0;
  unsigned dots = 0;
  bool absolute = false;
  while (name[n]) {
    if (n >= NS_MAXDNAME - 1)
      return fail(state, legacy, NO_RECOVERY, EMSGSIZE);
    if (name[n] == '\\' && name[n + 1]) {
      absolute = false;
      n += 2;
      continue;
    }
    absolute = name[n] == '.';
    if (absolute)
      ++dots;
    ++n;
  }
  Config config;
  int error = snapshot(state, config, legacy);
  if (error)
    return error == EAI_FAIL ? fail(state, legacy, NETDB_INTERNAL, EINVAL)
                             : failure(state, legacy, error);
  Reply reply;
  if (!reply.data)
    return fail(state, legacy, NETDB_INTERNAL, ENOMEM);
  int64_t current = now();
  if (current < 0)
    return failure(state, legacy, EAI_SYSTEM);
  const int64_t deadline = current + int64_t(30000000000);
  bool first = !search || absolute || dots >= config.ndots;
  if (first) {
    int result = query_one(state, legacy, config, name, rr_class, type, answer,
                           length, reply, deadline);
    if (result >= 0 || !search || absolute)
      return result;
    if (state.res_h_errno != HOST_NOT_FOUND && state.res_h_errno != NO_DATA &&
        state.res_h_errno != TRY_AGAIN)
      return -1;
  }
  bool use_search = search && !absolute &&
                    ((!dots && (config.options & RES_DEFNAMES)) ||
                     (dots && (config.options & RES_DNSRCH)));
  if (use_search) {
    unsigned suffixes = config.search_count;
    if (!suffixes && *config.domain)
      suffixes = 1;
    if (!(config.options & RES_DNSRCH) && suffixes)
      suffixes = 1;
    for (unsigned i = 0; i < suffixes; ++i) {
      const char *suffix =
          config.search_count ? config.search[i] : config.domain;
      char joined[NS_MAXDNAME];
      size_t j = 0;
      for (; j < n; ++j)
        joined[j] = name[j];
      if (j + 1 >= sizeof(joined))
        return fail(state, legacy, NO_RECOVERY, EMSGSIZE);
      joined[j++] = '.';
      for (size_t k = 0; suffix[k]; ++k) {
        if (j + 1 >= sizeof(joined))
          return fail(state, legacy, NO_RECOVERY, EMSGSIZE);
        joined[j++] = suffix[k];
      }
      joined[j] = 0;
      int result = query_one(state, legacy, config, joined, rr_class, type,
                             answer, length, reply, deadline);
      if (result >= 0)
        return result;
      if (state.res_h_errno != HOST_NOT_FOUND && state.res_h_errno != NO_DATA &&
          state.res_h_errno != TRY_AGAIN)
        return -1;
    }
  }
  if (!first)
    return query_one(state, legacy, config, name, rr_class, type, answer,
                     length, reply, deadline);
  return -1;
}
int query_domain(State &state, bool legacy, const char *name,
                 const char *domain, int rr_class, int type,
                 unsigned char *answer, int length) {
  if (!name)
    return fail(state, legacy, NETDB_INTERNAL, EINVAL);
  if (!domain)
    return query(state, legacy, name, rr_class, type, answer, length, false);
  char joined[NS_MAXDNAME];
  size_t n = 0;
  while (*name) {
    if (n + 1 >= sizeof(joined))
      return fail(state, legacy, NO_RECOVERY, EMSGSIZE);
    joined[n++] = *name++;
  }
  if (n + 1 >= sizeof(joined))
    return fail(state, legacy, NO_RECOVERY, EMSGSIZE);
  joined[n++] = '.';
  while (*domain) {
    if (n + 1 >= sizeof(joined))
      return fail(state, legacy, NO_RECOVERY, EMSGSIZE);
    joined[n++] = *domain++;
  }
  joined[n] = 0;
  return query(state, legacy, joined, rr_class, type, answer, length, false);
}
} // namespace resolver
} // namespace LIBC_NAMESPACE_DECL
