// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/resolv/state.h"
#include "hdr/errno_macros.h"
#include "hdr/netdb_macros.h"
#include "hdr/sys_socket_macros.h"
#include "src/__support/CPP/limits.h"
#include "src/__support/libc_errno.h"
namespace LIBC_NAMESPACE_DECL {
namespace resolver {
namespace {
constexpr unsigned MAGIC = 0x52535631;
constexpr unsigned long OPTIONS = RES_DEFAULT | RES_USEVC | RES_IGNTC |
                                  RES_ROTATE | RES_USE_EDNS0 | RES_USE_DNSSEC |
                                  RES_NORELOAD;
thread_local State thread_state = []() constexpr {
  State state{};
  state.retrans = RES_TIMEOUT;
  state.retry = RES_DFLRETRY;
  state.options = RES_DEFAULT;
  state.ndots = 1;
  return state;
}();
int invalid() {
  libc_errno = EINVAL;
  return EAI_FAIL;
}
bool copy_name(char *to, const char *from) {
  if (!from)
    return false;
  unsigned n = 0;
  while (from[n] && n < 255) {
    to[n] = from[n];
    ++n;
  }
  if (from[n])
    return false;
  to[n] = 0;
  return true;
}
bool same_name(const char *a, const char *b) {
  for (unsigned i = 0; i < 256; ++i) {
    if (a[i] != b[i])
      return false;
    if (!a[i])
      return true;
  }
  return false;
}
bool same_address(const Server &a, const Server &b) {
  if (a.size != b.size)
    return false;
  auto *x = reinterpret_cast<const unsigned char *>(&a.address);
  auto *y = reinterpret_cast<const unsigned char *>(&b.address);
  for (unsigned i = 0; i < a.size; ++i)
    if (x[i] != y[i])
      return false;
  return true;
}
bool same_config(const Config &a, const Snapshot &b) {
  if (a.server_count != b.server_count || a.search_count != b.search_count ||
      a.timeout != b.timeout || a.attempts != b.attempts ||
      a.ndots != b.ndots || a.options != b.options ||
      !same_name(a.domain, b.domain))
    return false;
  for (unsigned i = 0; i < a.server_count; ++i)
    if (!same_address(a.servers[i], b.servers[i]))
      return false;
  for (unsigned i = 0; i < a.search_count; ++i)
    if (!same_name(a.search[i], b.search[i]))
      return false;
  return true;
}
int read_fields(const State &state, Config &config, bool initial) {
  if (state.retrans < 1 || state.retrans > 30 || state.retry < 1 ||
      state.retry > 5 || state.ndots > 15 || state.nscount < 0 ||
      state.nscount > MAXNS || (state.options & ~(OPTIONS | RES_INIT)))
    return invalid();
  config.timeout = static_cast<unsigned>(state.retrans);
  config.attempts = static_cast<unsigned>(state.retry);
  config.ndots = state.ndots;
  config.options = state.options & ~RES_INIT;
  config.server_count = static_cast<unsigned>(state.nscount);
  for (unsigned i = 0; i < config.server_count; ++i) {
    const auto &address = state.nsaddr_list[i];
    if (address.sin_family == AF_INET) {
      auto *to = reinterpret_cast<sockaddr_in *>(&config.servers[i].address);
      *to = address;
      config.servers[i].size = sizeof(sockaddr_in);
    } else if (!initial && address.sin_family == AF_UNSPEC &&
               i < state._snapshot.server_count &&
               state._snapshot.servers[i].address.ss_family == AF_INET6)
      config.servers[i] = state._snapshot.servers[i];
    else
      return invalid();
  }
  config.search_count = 0;
  // An explicit search vector takes precedence over the default-domain view.
  for (unsigned i = 0; i < MAXDNSRCH && state.dnsrch[i]; ++i) {
    if (!copy_name(config.search[i], state.dnsrch[i]))
      return invalid();
    config.search_count++;
  }
  if (state.dnsrch[MAXDNSRCH])
    return invalid();
  if (!copy_name(config.domain, state.defdname))
    return invalid();
  return 0;
}
void publish(State &state, const Config &config, bool pinned) {
  State next{};
  next.retrans = static_cast<int>(config.timeout);
  next.retry = static_cast<int>(config.attempts);
  next.options = config.options | RES_INIT;
  next.nscount = static_cast<int>(config.server_count);
  next.ndots = config.ndots;
  next._initialized = MAGIC;
  next._pinned = pinned;
  next._snapshot = static_cast<const Snapshot &>(config);
  for (unsigned i = 0; i < config.server_count; ++i)
    if (config.servers[i].address.ss_family == AF_INET)
      next.nsaddr_list[i] =
          *reinterpret_cast<const sockaddr_in *>(&config.servers[i].address);
  for (unsigned i = 0; i < config.search_count; ++i)
    copy_name(next._search[i], config.search[i]);
  copy_name(next.defdname, config.domain);
  state = next;
  // Rebind only after copying the object; temporary candidate addresses never
  // escape.
  for (unsigned i = 0; i < config.search_count; ++i)
    state.dnsrch[i] = (i == 0 && same_name(config.domain, config.search[0]))
                          ? state.defdname
                          : state._search[i];
}
int initial_snapshot(State &state, Config &config, const char *path) {
  Config edits;
  int error = read_fields(state, edits, true);
  if (error)
    return error;
  bool changed = state.retrans != RES_TIMEOUT || state.retry != RES_DFLRETRY ||
                 (state.options & ~RES_INIT) != RES_DEFAULT ||
                 state.ndots != 1 || state.nscount != 0 ||
                 edits.search_count != 0 || *edits.domain;
  if (edits.server_count) {
    config = edits;
    publish(state, config, true);
    return 0;
  }
  error = read_config(config, path);
  if (error)
    return error;
  if (state.retrans != RES_TIMEOUT)
    config.timeout = edits.timeout;
  if (state.retry != RES_DFLRETRY)
    config.attempts = edits.attempts;
  if ((state.options & ~RES_INIT) != RES_DEFAULT)
    config.options = edits.options;
  if (state.ndots != 1)
    config.ndots = edits.ndots;
  if (edits.search_count) {
    config.search_count = edits.search_count;
    for (unsigned i = 0; i < edits.search_count; ++i)
      copy_name(config.search[i], edits.search[i]);
  }
  if (*edits.domain) {
    copy_name(config.domain, edits.domain);
    if (!edits.search_count) {
      config.search_count = 1;
      copy_name(config.search[0], edits.domain);
    }
  }
  publish(state, config, changed || bool(config.options & RES_NORELOAD));
  return 0;
}
} // namespace
State &default_state() { return thread_state; }
int initialize(State &state, const char *path) {
  Config replacement;
  int error = read_config(replacement, path);
  if (error)
    return error;
  publish(state, replacement, false);
  return 0;
}
int snapshot(State &state, Config &config, bool automatic, const char *path) {
  if (state._initialized != MAGIC) {
    if (!automatic)
      return invalid();
    int error = initial_snapshot(state, config, path);
    if (error)
      return error;
  } else {
    int error = read_fields(state, config, false);
    if (error)
      return error;
    if (!config.server_count)
      return invalid();
    if (automatic) {
      if (!same_config(config, state._snapshot) ||
          (config.options & RES_NORELOAD))
        state._pinned = 1;
      if (!state._pinned) {
        Config replacement;
        error = read_config(replacement, path);
        if (error)
          return error;
        publish(state, replacement, false);
        config = replacement;
      }
    }
  }
  if (config.options & RES_ROTATE)
    config.start_server = state._rotation++ % config.server_count;
  return 0;
}
void close(State &state) {
  // Sockets and reply buffers are invocation-owned, including canceled queries.
  // There is no cached transport to close or caller storage to free here.
  (void)state;
}
} // namespace resolver
} // namespace LIBC_NAMESPACE_DECL
