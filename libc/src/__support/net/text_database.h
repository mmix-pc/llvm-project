// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC___SUPPORT_NET_TEXT_DATABASE_H
#define LLVM_LIBC_SRC___SUPPORT_NET_TEXT_DATABASE_H
#include "hdr/errno_macros.h"
#include "hdr/fcntl_macros.h"
#include "hdr/func/free.h"
#include "hdr/func/realloc.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/libc_errno.h"
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
namespace internal_netdb {
inline bool record_space(char c) { return c==' ' || c=='\t' || c=='\r'; }
struct Database {
  const char *path;
  int fd = -1;
  bool stay = false;
  int error = 0;
  char buffer[512] = {};
  size_t at = 0, available = 0;
  char *line = nullptr;
  size_t line_capacity = 0;
  char **tokens = nullptr;
  size_t token_capacity = 0, count = 0;

  void close_file() {
    if (fd >= 0)
      syscall_impl<long>(SYS_close, fd);
    fd = -1;
    at = available = 0;
  }
  void end() {
    close_file();
    ::free(line);
    ::free(tokens);
    line = nullptr;
    tokens = nullptr;
    line_capacity = token_capacity = count = 0;
    stay = false;
  }
  void rewind(bool keep) {
    stay = keep;
    close_file();
  }
  bool open() {
    if (fd >= 0)
      return true;
    long result =
        syscall_impl<long>(SYS_openat, AT_FDCWD, path, O_RDONLY | O_CLOEXEC, 0);
    if (result < 0) {
      libc_errno = static_cast<int>(-result);
      return false;
    }
    fd = static_cast<int>(result);
    return true;
  }
  bool grow_line(size_t need) {
    if (need <= line_capacity)
      return true;
    size_t capacity = line_capacity ? line_capacity : 128;
    while (capacity < need) {
      if (capacity > static_cast<size_t>(-1) / 2) {
        libc_errno = ENOMEM;
        return false;
      }
      capacity *= 2;
    }
    void *p = ::realloc(line, capacity);
    if (!p) {
      libc_errno = ENOMEM;
      return false;
    }
    line = static_cast<char *>(p);
    line_capacity = capacity;
    return true;
  }
  int read_line() {
    if (!open())
      return -1;
    size_t length = 0;
    for (;;) {
      if (at == available) {
        long n;
        do {
          n = syscall_impl<long>(SYS_read, fd, buffer, sizeof(buffer));
        } while (n == -EINTR);
        if (n < 0) {
          libc_errno = static_cast<int>(-n);
          return -1;
        }
        if (n == 0) {
          if (!length)
            return 0;
          break;
        }
        at = 0;
        available = static_cast<size_t>(n);
      }
      char c = buffer[at++];
      if (c == '\n')
        break;
      if (length > static_cast<size_t>(-1) - 2) {
        libc_errno = ENOMEM;
        return -1;
      }
      if (!grow_line(length + 2))
        return -1;
      line[length++] = c;
    }
    if (!grow_line(length + 1))
      return -1;
    line[length] = 0;
    return 1;
  }
  bool split() {
    count = 0;
    char *p = line;
    while (*p && *p != '#') {
      while (record_space(*p))
        ++p;
      if (!*p || *p == '#')
        break;
      if (count + 1 >= token_capacity) {
        size_t capacity = token_capacity ? token_capacity * 2 : 8;
        if (capacity < token_capacity ||
            capacity > static_cast<size_t>(-1) / sizeof(char *)) {
          libc_errno = ENOMEM;
          return false;
        }
        void *q = ::realloc(tokens, capacity * sizeof(char *));
        if (!q) {
          libc_errno = ENOMEM;
          return false;
        }
        tokens = static_cast<char **>(q);
        token_capacity = capacity;
      }
      tokens[count++] = p;
      while (*p && !record_space(*p) && *p != '#')
        ++p;
      bool comment = *p == '#';
      if (*p)
        *p++ = 0;
      if (comment)
        break;
    }
    if (tokens)
      tokens[count] = nullptr;
    return true;
  }
  bool next() {
    error = 0;
    for (;;) {
      int result = read_line();
      if (result < 0) {
        error = libc_errno;
        return false;
      }
      if (!result)
        return false;
      if (!split()) {
        error = libc_errno;
        return false;
      }
      if (count >= 2)
        return true;
    }
  }
};
}
}
#endif
