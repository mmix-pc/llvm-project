//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/glob/glob.h"
#include "hdr/errno_macros.h"
#include "hdr/fnmatch_macros.h"
#include "hdr/func/free.h"
#include "hdr/func/realloc.h"
#include "hdr/glob_macros.h"
#include "hdr/sys_stat_macros.h"
#include "src/__support/CPP/limits.h"
#include "src/__support/File/dir.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/fnmatch/fnmatch.h"
#include "src/glob/component.h"
#include "src/pwd/getpwnam_r.h"
#include "src/pwd/getpwuid_r.h"
#include "src/stdlib/getenv.h"
#include "src/stdlib/qsort_util.h"
#include "src/string/memory_utils/inline_memcpy.h"
#include "src/string/string_utils.h"
#include "src/string/strxfrm.h"
#include "src/sys/stat/lstat.h"
#include "src/sys/stat/stat.h"
#include "src/unistd/getuid.h"

namespace LIBC_NAMESPACE_DECL {
namespace {

constexpr size_t MAX_SIZE = cpp::numeric_limits<size_t>::max();

struct Buffer {
  char *data = nullptr;
  size_t capacity = 0;
  Buffer() = default;
  Buffer(const Buffer &) = delete;
  Buffer &operator=(const Buffer &) = delete;
  ~Buffer() { ::free(data); }

  bool join(const char *prefix, const char *suffix, size_t length) {
    size_t before = internal::string_length(prefix);
    if (length >= MAX_SIZE - before)
      return false;
    size_t needed = before + length + 1;
    if (needed > capacity) {
      size_t next_capacity = capacity > MAX_SIZE / 2 ? MAX_SIZE : capacity * 2;
      if (next_capacity < needed)
        next_capacity = needed;
      bool prefix_is_buffer = prefix == data;
      auto *next = static_cast<char *>(::realloc(data, next_capacity));
      if (!next)
        return false;
      if (prefix_is_buffer)
        prefix = next;
      data = next;
      capacity = next_capacity;
    }
    if (prefix != data)
      inline_memcpy(data, prefix, before);
    inline_memcpy(data + before, suffix, length);
    data[before + length] = '\0';
    return true;
  }
};

struct Directory {
  Dir *dir = nullptr;
  void *alternate = nullptr;
  void (*close_alternate)(void *) = nullptr;
  ~Directory() {
    int saved = libc_errno;
    if (dir)
      dir->close(/*consume_on_error=*/true);
    else if (alternate)
      close_alternate(alternate);
    libc_errno = saved;
  }
};

class Expansion {
  glob_t &result;
  int flags;
  int (*errfunc)(const char *, int);
  size_t capacity;

  int status(const char *path, struct stat *out, bool follow) {
    if (flags & GLOB_ALTDIRFUNC)
      return follow ? result.gl_stat(path, out) : result.gl_lstat(path, out);
    return follow ? LIBC_NAMESPACE::stat(path, out)
                  : LIBC_NAMESPACE::lstat(path, out);
  }

  int directory_error(const char *path, int error) {
    libc_errno = error;
    if (error == ENOMEM)
      return GLOB_NOSPACE;
    if ((errfunc && errfunc(path, error)) || (flags & GLOB_ERR))
      return GLOB_ABORTED;
    return 0;
  }

  int path_error(const char *path) {
    int error = libc_errno;
    if (error == ENOENT || error == ENOTDIR)
      return 0;
    return directory_error(path, error);
  }

public:
  Expansion(glob_t &result, int flags, int (*errfunc)(const char *, int))
      : result(result), flags(flags), errfunc(errfunc),
        capacity(result.gl_pathc) {}

  int append(const char *path, bool mark = false) {
    if (result.gl_pathc == capacity) {
      size_t limit = MAX_SIZE / sizeof(char *);
      if (result.gl_offs >= limit ||
          result.gl_pathc >= limit - result.gl_offs - 1)
        return GLOB_NOSPACE;
      size_t available = limit - result.gl_offs - 1;
      size_t next = capacity > available / 2 ? available : capacity * 2;
      if (next < 8)
        next = available < 8 ? available : 8;
      auto *storage = static_cast<char **>(::realloc(
          result.gl_pathv, (result.gl_offs + next + 1) * sizeof(char *)));
      if (!storage)
        return GLOB_NOSPACE;
      if (!result.gl_pathv)
        for (size_t i = 0; i < result.gl_offs; ++i)
          storage[i] = nullptr;
      result.gl_pathv = storage;
      capacity = next;
      storage[result.gl_offs + result.gl_pathc] = nullptr;
    }
    Buffer copy;
    if (!copy.join(path, mark ? "/" : "", mark ? 1 : 0))
      return GLOB_NOSPACE;
    result.gl_pathv[result.gl_offs + result.gl_pathc++] = copy.data;
    copy.data = nullptr;
    result.gl_pathv[result.gl_offs + result.gl_pathc] = nullptr;
    return 0;
  }

  int expand(const char *pattern, const char *prefix) {
    Buffer base;
    // Literal components do not need recursive frames or directory reads.
    for (;;) {
      // Preserve separators, including an absolute path's leading slash.
      const char *part = pattern;
      while (*part == '/')
        ++part;
      if (!base.join(prefix, pattern, part - pattern))
        return GLOB_NOSPACE;
      if (!*part) {
        struct stat status;
        if (!*base.data)
          return 0;
        if (this->status(base.data, &status, false) < 0)
          return path_error(base.data);
        bool mark = false;
        if (flags & (GLOB_MARK | GLOB_ONLYDIR)) {
          bool directory = this->status(base.data, &status, true) == 0 &&
                           S_ISDIR(status.st_mode);
          if ((flags & GLOB_ONLYDIR) && !directory)
            return 0;
          mark = (flags & GLOB_MARK) && directory &&
                 base.data[internal::string_length(base.data) - 1] != '/';
        }
        return append(base.data, mark);
      }

      bool noescape = flags & GLOB_NOESCAPE;
      const char *end = part;
      while (*end && *end != '/')
        ++end;
      Buffer component;
      if (!component.join("", part, end - part))
        return GLOB_NOSPACE;
      auto parsed = internal::prepare_glob_component(
          component.data, size_t(end - part), noescape, *end == '/',
          internal::RestartableConverter::current());
      if (!parsed) {
        libc_errno = parsed.error();
        return parsed.error() == ENOMEM ? GLOB_NOSPACE : GLOB_ABORTED;
      }
      if (!parsed->magic) {
        if (!base.join(base.data, component.data, parsed->length))
          return GLOB_NOSPACE;
        prefix = base.data;
        pattern = end;
        continue;
      }

      result.gl_flags |= GLOB_MAGCHAR;
      const char *directory = *base.data ? base.data : ".";
      Directory owner;
      if (flags & GLOB_ALTDIRFUNC) {
        owner.close_alternate = result.gl_closedir;
        owner.alternate = result.gl_opendir(directory);
        if (!owner.alternate)
          return directory_error(directory, libc_errno);
      } else {
        auto opened = Dir::open(directory);
        if (!opened)
          return directory_error(directory, opened.error());
        owner.dir = opened.value();
      }
      for (;;) {
        struct dirent *entry;
        if (flags & GLOB_ALTDIRFUNC) {
          libc_errno = 0;
          entry = result.gl_readdir(owner.alternate);
          if (!entry && libc_errno)
            return directory_error(directory, libc_errno);
        } else {
          auto read = owner.dir->read();
          if (!read)
            return directory_error(directory, read.error());
          entry = read.value();
        }
        if (!entry)
          return 0;
        const char *name = entry->d_name;
        int match_flags = ((flags & GLOB_PERIOD) ? 0 : FNM_PERIOD) |
                          (noescape ? FNM_NOESCAPE : 0);
        int matched =
            LIBC_NAMESPACE::fnmatch(component.data, name, match_flags);
        if (matched == FNM_NOMATCH)
          continue;
        // Resource/encoding errors are not evidence that a name did not match.
        if (matched)
          return libc_errno == ENOMEM ? GLOB_NOSPACE : GLOB_ABORTED;
        Buffer next;
        if (!next.join(base.data, name, internal::string_length(name)))
          return GLOB_NOSPACE;
        // Non-directories are not errors when expanding an intermediate '*'.
        if (*end == '/') {
          struct stat status;
          if (this->status(next.data, &status, true) < 0) {
            int error = path_error(next.data);
            if (error)
              return error;
            continue;
          }
          if (!S_ISDIR(status.st_mode))
            continue;
        }
        int error = expand(end, next.data);
        if (error)
          return error;
      }
    }
  }
};

int sort_paths(char **paths, size_t count) {
  struct Entry {
    char *path;
    char *key;
  };
  if (count > MAX_SIZE / sizeof(Entry))
    return EOVERFLOW;
  auto *entries =
      static_cast<Entry *>(::realloc(nullptr, count * sizeof(Entry)));
  if (!entries)
    return ENOMEM;
  struct Keys {
    Entry *entries;
    size_t count = 0;
    ~Keys() {
      for (size_t i = 0; i != count; ++i)
        ::free(entries[i].key);
      ::free(entries);
    }
  } owner{entries};
  int saved_errno = libc_errno;
  for (size_t i = 0; i != count; ++i) {
    libc_errno = 0;
    size_t length = LIBC_NAMESPACE::strxfrm(nullptr, paths[i], 0);
    if (libc_errno)
      return libc_errno;
    if (length == MAX_SIZE)
      return EOVERFLOW;
    auto *key = static_cast<char *>(::realloc(nullptr, length + 1));
    if (!key)
      return ENOMEM;
    entries[i] = {paths[i], key};
    ++owner.count;
    libc_errno = 0;
    size_t written = LIBC_NAMESPACE::strxfrm(key, paths[i], length + 1);
    if (libc_errno)
      return libc_errno;
    if (written != length)
      return EINVAL;
  }
  // Comparisons cannot fail or allocate once all keys have been prepared.
  internal::unstable_sort(
      entries, count, sizeof(Entry), [](const void *a, const void *b) {
        const char *x = static_cast<const Entry *>(a)->key;
        const char *y = static_cast<const Entry *>(b)->key;
        while (*x && *x == *y) {
          ++x;
          ++y;
        }
        if (*x == *y) {
          // Equal collation keys are ordered by the original pathname bytes.
          x = static_cast<const Entry *>(a)->path;
          y = static_cast<const Entry *>(b)->path;
          while (*x && *x == *y) {
            ++x;
            ++y;
          }
        }
        unsigned char left = static_cast<unsigned char>(*x);
        unsigned char right = static_cast<unsigned char>(*y);
        return (left > right) - (left < right);
      });
  for (size_t i = 0; i != count; ++i)
    paths[i] = entries[i].path;
  libc_errno = saved_errno;
  return 0;
}

// Roll back only this call's additions if a callback throws or unwinds.
// Home directories are literal prefixes, not patterns. In particular, wildcard
// bytes in HOME must not cause another filesystem expansion.
int home_prefix(const char *pattern, int flags, Buffer &home, const char *&rest,
                bool &resolved) {
  resolved = false;
  rest = pattern;
  if (!(flags & (GLOB_TILDE | GLOB_TILDE_CHECK)) || *pattern != '~')
    return 0;
  const char *end = pattern + 1;
  while (*end && *end != '/')
    ++end;
  Buffer user;
  if (!user.join("", pattern + 1, end - pattern - 1))
    return GLOB_NOSPACE;
  if (!(flags & GLOB_NOESCAPE)) {
    char *out = user.data;
    for (const char *in = user.data; *in; ++in) {
      if (*in == '\\' && in[1])
        ++in;
      *out++ = *in;
    }
    *out = '\0';
  }
  const char *directory = *user.data ? nullptr : LIBC_NAMESPACE::getenv("HOME");
  Buffer storage;
  if (!directory || !*directory) {
    struct passwd entry, *found = nullptr;
    size_t size = 1024;
    for (;;) {
      auto *next = static_cast<char *>(::realloc(storage.data, size));
      if (!next)
        return GLOB_NOSPACE;
      storage.data = next;
      int error = *user.data
                      ? LIBC_NAMESPACE::getpwnam_r(user.data, &entry, next,
                                                   size, &found)
                      : LIBC_NAMESPACE::getpwuid_r(LIBC_NAMESPACE::getuid(),
                                                   &entry, next, size, &found);
      if (error == ERANGE) {
        if (size > MAX_SIZE / 2)
          return GLOB_NOSPACE;
        size *= 2;
        continue;
      }
      if (error == ENOMEM)
        return GLOB_NOSPACE;
      directory = !error && found ? found->pw_dir : nullptr;
      break;
    }
  }
  if (!directory || !*directory)
    return flags & GLOB_TILDE_CHECK ? GLOB_NOMATCH : 0;
  if (!home.join("", directory, internal::string_length(directory)))
    return GLOB_NOSPACE;
  rest = end;
  resolved = true;
  return 0;
}

int expand_pattern(Expansion &expansion, glob_t &result, const char *pattern,
                   int flags, bool fallback) {
  size_t previous = result.gl_pathc;
  Buffer home;
  const char *rest;
  bool resolved;
  int error = home_prefix(pattern, flags, home, rest, resolved);
  if (error)
    return error;
  // NOMAGIC applies only to plain patterns. Quoting and an unmatched opening
  // bracket still require pattern interpretation, even without an active '*'.
  bool plain = true;
  for (const char *p = rest; *p; ++p)
    if (*p == '*' || *p == '?' || *p == '[' ||
        (*p == '\\' && !(flags & GLOB_NOESCAPE)))
      plain = false;
  error = expansion.expand(rest, resolved ? home.data : "");
  if (!error && result.gl_pathc == previous) {
    // A bare tilde designates a home even if it does not currently exist.
    const char *slash = pattern;
    while (*slash && *slash != '/')
      ++slash;
    bool bare_tilde =
        (flags & (GLOB_TILDE | GLOB_TILDE_CHECK)) && *pattern == '~' && !*slash;
    if (bare_tilde || (fallback && ((flags & GLOB_NOCHECK) ||
                                    ((flags & GLOB_NOMAGIC) && plain)))) {
      Buffer literal;
      if (resolved &&
          !literal.join(home.data, rest, internal::string_length(rest)))
        return GLOB_NOSPACE;
      error = expansion.append(resolved ? literal.data : pattern);
    } else {
      error = GLOB_NOMATCH;
    }
  }
  // Preserve each brace alternative's order; sort only within one expansion.
  // An aborted search still exposes partial results for globfree.
  if (!(flags & GLOB_NOSORT) && result.gl_pathc - previous > 1) {
    int saved_errno = libc_errno;
    int sort_error = sort_paths(result.gl_pathv + result.gl_offs + previous,
                                result.gl_pathc - previous);
    if (sort_error && !error) {
      libc_errno = sort_error;
      error = sort_error == ENOMEM ? GLOB_NOSPACE : GLOB_ABORTED;
    } else {
      libc_errno = saved_errno;
    }
  }
  return error;
}

// An explicit work list avoids using the C stack for nested brace expressions.
// Every queued string is shorter than its parent. Ownership also covers errors
// and exceptions from application-supplied filesystem callbacks.
struct Patterns {
  struct Node {
    Node *next;
    char *text;
  };
  Node *head = nullptr;
  ~Patterns() {
    while (head) {
      Node *node = head;
      head = node->next;
      ::free(node->text);
      ::free(node);
    }
  }
  bool push(char *text) {
    auto *node = static_cast<Node *>(::realloc(nullptr, sizeof(Node)));
    if (!node)
      return false;
    *node = {head, text};
    head = node;
    return true;
  }
};

int expand_braces(Expansion &expansion, glob_t &result, const char *pattern,
                  int flags) {
  Patterns pending;
  Buffer initial;
  if (!initial.join("", pattern, internal::string_length(pattern)) ||
      !pending.push(initial.data))
    return GLOB_NOSPACE;
  initial.data = nullptr;
  const size_t previous = result.gl_pathc;
  bool expanded = false;
  while (pending.head) {
    Buffer current;
    auto *node = pending.head;
    current.data = node->text;
    pending.head = node->next;
    ::free(node);
    const char *begin = current.data;
    while (*begin) {
      if (*begin == '\\' && !(flags & GLOB_NOESCAPE) && begin[1])
        ++begin;
      else if (*begin == '{')
        break;
      ++begin;
    }
    const char *end = begin;
    size_t depth = 0;
    if (*begin) {
      for (end = begin; *end; ++end) {
        if (*end == '\\' && !(flags & GLOB_NOESCAPE) && end[1])
          ++end;
        else if (*end == '{')
          ++depth;
        else if (*end == '}' && --depth == 0)
          break;
      }
    }
    if (!*begin || !*end) {
      int error =
          expand_pattern(expansion, result, current.data, flags, !expanded);
      if (error && error != GLOB_NOMATCH)
        return error;
      continue;
    }
    expanded = true;
    Patterns alternatives;
    const char *arm = begin + 1;
    depth = 0;
    for (const char *p = arm; p <= end; ++p) {
      if (*p == '\\' && !(flags & GLOB_NOESCAPE) && p[1]) {
        ++p;
        continue;
      }
      if (*p == '{')
        ++depth;
      if (p != end && *p == '}')
        --depth;
      if (p != end && (*p != ',' || depth))
        continue;
      Buffer next;
      if (!next.join("", current.data, begin - current.data) ||
          !next.join(next.data, arm, p - arm) ||
          !next.join(next.data, end + 1, internal::string_length(end + 1)) ||
          !alternatives.push(next.data))
        return GLOB_NOSPACE;
      next.data = nullptr;
      arm = p + 1;
    }
    // Reverse the alternatives onto the depth-first pending list.
    while (alternatives.head) {
      auto *next = alternatives.head;
      alternatives.head = next->next;
      next->next = pending.head;
      pending.head = next;
    }
  }
  if (result.gl_pathc != previous)
    return 0;
  if (expanded && (flags & (GLOB_NOCHECK | GLOB_NOMAGIC)))
    return expand_pattern(expansion, result, pattern, flags, true);
  return GLOB_NOMATCH;
}

struct ResultTransaction {
  glob_t &result;
  size_t previous;
  bool complete = false;
  ~ResultTransaction() {
    if (complete)
      return;
    while (result.gl_pathc > previous)
      ::free(result.gl_pathv[result.gl_offs + --result.gl_pathc]);
    if (!previous) {
      ::free(result.gl_pathv);
      result.gl_pathv = nullptr;
    } else {
      result.gl_pathv[result.gl_offs + previous] = nullptr;
    }
  }
};

} // namespace

LLVM_LIBC_FUNCTION(int, glob,
                   (const char *__restrict pattern, int flags,
                    int (*errfunc)(const char *, int),
                    glob_t *__restrict result)) {
  if (!(flags & GLOB_APPEND)) {
    result->gl_pathc = 0;
    result->gl_pathv = nullptr;
    if (!(flags & GLOB_DOOFFS))
      result->gl_offs = 0;
  }
  size_t previous = result->gl_pathc;
  ResultTransaction transaction{*result, previous};
  Expansion expansion(*result, flags, errfunc);
  result->gl_flags = flags & ~GLOB_MAGCHAR;
  int error = flags & GLOB_BRACE
                  ? expand_braces(expansion, *result, pattern, flags)
                  : expand_pattern(expansion, *result, pattern, flags, true);
  transaction.complete = true;
  return error;
}

} // namespace LIBC_NAMESPACE_DECL
