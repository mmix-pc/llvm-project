// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/resolv/transport.h"
#include "hdr/netdb_macros.h"
#include "hdr/poll_macros.h"
#include "hdr/sys_socket_macros.h"
#include "hdr/time_macros.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/resolv/dns_utils.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
namespace resolver {
namespace {
bool same_name(const char *a, const char *b) {
  for (;;) {
    unsigned char x = static_cast<unsigned char>(*a++);
    unsigned char y = static_cast<unsigned char>(*b++);
    if (x >= 'A' && x <= 'Z')
      x += 'a' - 'A';
    if (y >= 'A' && y <= 'Z')
      y += 'a' - 'A';
    if (x != y)
      return false;
    if (!x)
      return true;
  }
}
} // namespace
bool matches(const unsigned char *query, size_t query_size,
             const unsigned char *reply, size_t size) {
  if (query_size < 12 || size < 12 || query[0] != reply[0] ||
      query[1] != reply[1] || !(reply[2] & 128) ||
      (query[2] & 120) != (reply[2] & 120) || query[4] != reply[4] ||
      query[5] != reply[5])
    return false;
  size_t qo = 12, ao = 12;
  const int saved_errno = libc_errno;
  bool valid = true;
  for (unsigned i = 0; i < dns::get16(query + 4); ++i) {
    char q[NS_MAXDNAME], a[NS_MAXDNAME];
    int qn =
        dns::expand_name(query, query + query_size, query + qo, q, sizeof(q));
    int an = dns::expand_name(reply, reply + size, reply + ao, a, sizeof(a));
    if (qn < 0 || an < 0) {
      valid = false;
      break;
    }
    qo += static_cast<size_t>(qn);
    ao += static_cast<size_t>(an);
    if (query_size - qo < 4 || size - ao < 4 || !same_name(q, a)) {
      valid = false;
      break;
    }
    for (unsigned j = 0; j < 4; ++j)
      if (query[qo + j] != reply[ao + j])
        valid = false;
    qo += 4;
    ao += 4;
    if (!valid)
      break;
  }
  libc_errno = saved_errno;
  return valid;
}
struct Socket {
  int fd = -1;
  ~Socket() {
    if (fd >= 0)
      syscall_impl<long>(SYS_close, fd);
  }
};
static int system_error(long result) {
  libc_errno = static_cast<int>(-result);
  return result == -ENOMEM ? EAI_MEMORY : EAI_SYSTEM;
}
int64_t now() {
  timespec t{};
  long r = syscall_impl<long>(SYS_clock_gettime, CLOCK_MONOTONIC, &t);
  if (r < 0) {
    system_error(r);
    return -1;
  }
  return t.tv_sec * int64_t(1000000000) + t.tv_nsec;
}
static int wait(int fd, short events, int64_t deadline) {
  for (;;) {
    int64_t current = now();
    if (current < 0)
      return EAI_SYSTEM;
    if (current >= deadline) {
      libc_errno = ETIMEDOUT;
      return EAI_AGAIN;
    }
    int64_t left = deadline - current;
    timespec timeout{left / 1000000000, left % 1000000000};
    pollfd p{fd, events, 0};
    long r = kernel_wait(&p, &timeout);
    if (r == -EINTR)
      continue;
    if (r < 0)
      return system_error(r);
    if (!r) {
      libc_errno = ETIMEDOUT;
      return EAI_AGAIN;
    }
    if (p.revents & POLLNVAL)
      return system_error(-EBADF);
    return 0;
  }
}
static int network_error(long result) {
  if (result == -ECONNREFUSED || result == -ECONNRESET ||
      result == -EHOSTUNREACH || result == -ENETUNREACH ||
      result == -ETIMEDOUT || result == -EPIPE) {
    libc_errno = static_cast<int>(-result);
    return EAI_AGAIN;
  }
  return system_error(result);
}
static int transfer(int fd, unsigned char *data, size_t size, bool writing,
                    int64_t deadline) {
  size_t done = 0;
  while (done < size) {
    int ready = wait(fd, writing ? POLLOUT : POLLIN, deadline);
    if (ready)
      return ready;
    long r = writing ? syscall_impl<long>(SYS_sendto, fd, data + done,
                                          size - done, MSG_NOSIGNAL, nullptr, 0)
                     : syscall_impl<long>(SYS_recvfrom, fd, data + done,
                                          size - done, 0, nullptr, nullptr);
    if (r == -EINTR || r == -EAGAIN)
      continue;
    if (r < 0)
      return network_error(r);
    if (!r) {
      libc_errno = ECONNRESET;
      return EAI_AGAIN;
    }
    done += static_cast<size_t>(r);
  }
  return 0;
}
int exchange(const Server &server, unsigned char *query, size_t query_size,
             unsigned char *reply, size_t &size, bool tcp, int64_t deadline) {
  Socket socket;
  long r = syscall_impl<long>(
      SYS_socket, server.address.ss_family,
      (tcp ? SOCK_STREAM : SOCK_DGRAM) | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
  if (r < 0)
    return system_error(r);
  socket.fd = static_cast<int>(r);
  r = syscall_impl<long>(SYS_connect, socket.fd, &server.address, server.size);
  if (r == -EINPROGRESS || r == -EINTR) {
    int error = wait(socket.fd, POLLOUT, deadline);
    if (error)
      return error;
    int status = 0;
    unsigned length = sizeof(status);
    r = syscall_impl<long>(SYS_getsockopt, socket.fd, SOL_SOCKET, SO_ERROR,
                           &status, &length);
    if (r < 0)
      return system_error(r);
    if (status)
      return network_error(-status);
  } else if (r < 0)
    return network_error(r);
  if (tcp) {
    unsigned char prefix[2] = {static_cast<unsigned char>(query_size >> 8),
                               static_cast<unsigned char>(query_size)};
    int error = transfer(socket.fd, prefix, 2, true, deadline);
    if (error)
      return error;
    error = transfer(socket.fd, query, query_size, true, deadline);
    if (error)
      return error;
    for (;;) {
      error = transfer(socket.fd, prefix, 2, false, deadline);
      if (error)
        return error;
      size = (size_t(prefix[0]) << 8) | prefix[1];
      if (size < 12)
        return EAI_FAIL;
      error = transfer(socket.fd, reply, size, false, deadline);
      if (error || matches(query, query_size, reply, size))
        return error;
    }
  }
  for (;;) {
    int error = wait(socket.fd, POLLOUT, deadline);
    if (error)
      return error;
    r = syscall_impl<long>(SYS_sendto, socket.fd, query, query_size, 0, nullptr,
                           0);
    if (r == -EINTR || r == -EAGAIN)
      continue;
    if (r < 0)
      return network_error(r);
    if (static_cast<size_t>(r) != query_size)
      return EAI_FAIL;
    break;
  }
  for (;;) {
    int error = wait(socket.fd, POLLIN, deadline);
    if (error)
      return error;
    r = syscall_impl<long>(SYS_recvfrom, socket.fd, reply, 65535, MSG_TRUNC,
                           nullptr, nullptr);
    if (r == -EINTR || r == -EAGAIN)
      continue;
    if (r < 0)
      return network_error(r);
    if (r < 12 || r > 65535)
      continue;
    size = static_cast<size_t>(r);
    // Connected UDP validates the peer; question matching validates the
    // transaction without renewing its deadline.
    if (!matches(query, query_size, reply, size))
      continue;
    return 0;
  }
}
} // namespace resolver
} // namespace LIBC_NAMESPACE_DECL
