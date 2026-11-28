// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/unistd/get_current_dir_name.h"
#include "hdr/errno_macros.h"
#include "hdr/fcntl_macros.h"
#include "hdr/func/free.h"
#include "hdr/func/malloc.h"
#include "hdr/func/realloc.h"
#include "hdr/types/struct_dirent.h"
#include "src/__support/OSUtil/syscall.h"
#include "src/__support/common.h"
#include "src/__support/libc_errno.h"
#include "src/stdlib/getenv.h"
#include "src/string/memory_utils/inline_memcpy.h"
#include "src/string/memory_utils/inline_memmove.h"
#include "src/sys/stat/fstat.h"
#include "src/sys/stat/fstatat.h"
#include "src/unistd/getcwd.h"
#include <stddef.h>
#include <sys/syscall.h>
namespace LIBC_NAMESPACE_DECL {
namespace {
static_assert(offsetof(struct dirent, d_reclen) == 16 &&
                  offsetof(struct dirent, d_name) == 19,
              "directory traversal requires the Linux getdents64 layout");
bool same(const struct stat &a, const struct stat &b) {
  return a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}
// Private descriptors never escape. Raw open/close/getdents avoid introducing
// cancellation points while they and the partially assembled path are owned.
struct Directory {
  int fd = -1;
  ~Directory() { reset(-1); }
  void reset(int next) {
    if (fd >= 0)
      syscall_impl<long>(SYS_close, fd);
    fd = next;
  }
  bool open(int base, const char *name, int access) {
    long result = syscall_impl<long>(SYS_openat, base, name,
                                     access | O_DIRECTORY | O_CLOEXEC, 0);
    if (result < 0) {
      libc_errno = static_cast<int>(-result);
      return false;
    }
    reset(static_cast<int>(result));
    return true;
  }
};
struct Path {
  char *data = nullptr;
  size_t length = 0;
  ~Path() { ::free(data); }
  bool prepend(const char *name, size_t count) {
    size_t bytes;
    if (__builtin_add_overflow(length, count, &bytes) ||
        __builtin_add_overflow(bytes, size_t(2), &bytes)) {
      libc_errno = ENOMEM;
      return false;
    }
    auto *next = static_cast<char *>(::realloc(data, bytes));
    if (!next) {
      libc_errno = ENOMEM;
      return false;
    }
    data = next;
    if (length)
      inline_memmove(data + count + 1, data, length);
    data[0] = '/';
    inline_memcpy(data + 1, name, count);
    length += count + 1;
    data[length] = '\0';
    return true;
  }
  char *release() {
    char *result = data;
    data = nullptr;
    return result;
  }
};
char *walk_directory() {
  Directory current, parent;
  Path path;
  struct stat child, root;
  if (!current.open(AT_FDCWD, ".", O_PATH) ||
      LIBC_NAMESPACE::fstat(current.fd, &child) ||
      LIBC_NAMESPACE::fstatat(AT_FDCWD, "/", &root, 0))
    return nullptr;
  while (!same(child, root)) {
    if (!parent.open(current.fd, "..", O_RDONLY))
      return nullptr;
    struct stat above;
    if (LIBC_NAMESPACE::fstat(parent.fd, &above))
      return nullptr;
    if (same(child, above)) {
      libc_errno = ENOENT;
      return nullptr;
    }
    alignas(struct dirent) unsigned char records[4096];
    bool found = false;
    while (!found) {
      long bytes = syscall_impl<long>(SYS_getdents64, parent.fd, records,
                                      sizeof(records));
      if (bytes <= 0) {
        libc_errno = bytes < 0 ? static_cast<int>(-bytes) : ENOENT;
        return nullptr;
      }
      for (size_t pos = 0; pos < size_t(bytes);) {
        constexpr size_t prefix = offsetof(struct dirent, d_name);
        if (size_t(bytes) - pos < prefix + 1) {
          libc_errno = EIO;
          return nullptr;
        }
        auto *entry = reinterpret_cast<struct dirent *>(records + pos);
        size_t count = entry->d_reclen;
        if (count < prefix + 1 || count > size_t(bytes) - pos ||
            count % alignof(struct dirent)) {
          libc_errno = EIO;
          return nullptr;
        }
        size_t n = 0;
        while (n < count - prefix && entry->d_name[n])
          ++n;
        if (n == count - prefix) {
          libc_errno = EIO;
          return nullptr;
        }
        const char *name = entry->d_name;
        if (n && !(name[0] == '.' && (n == 1 || (n == 2 && name[1] == '.')))) {
          struct stat candidate;
          // Do not trust d_ino: mount points can name a different filesystem.
          if (!LIBC_NAMESPACE::fstatat(parent.fd, name, &candidate,
                                       AT_SYMLINK_NOFOLLOW) &&
              same(child, candidate)) {
            if (!path.prepend(name, n))
              return nullptr;
            found = true;
            break;
          }
        }
        pos += count;
      }
    }
    int next = parent.fd;
    parent.fd = -1;
    current.reset(next);
    child = above;
  }
  if (!path.data && !path.prepend("", 0))
    return nullptr;
  return path.release();
}
} // namespace
LLVM_LIBC_FUNCTION(char *, get_current_dir_name, ()) {
  const char *pwd = LIBC_NAMESPACE::getenv("PWD");
  struct stat actual, named;
  if (pwd && !LIBC_NAMESPACE::fstatat(AT_FDCWD, ".", &actual, 0) &&
      !LIBC_NAMESPACE::fstatat(AT_FDCWD, pwd, &named, 0) &&
      same(actual, named)) {
    size_t length = 0;
    while (pwd[length])
      ++length;
    auto *copy = static_cast<char *>(::malloc(length + 1));
    if (!copy) {
      libc_errno = ENOMEM;
      return nullptr;
    }
    inline_memcpy(copy, pwd, length + 1);
    return copy;
  }
  char *result = LIBC_NAMESPACE::getcwd(nullptr, 0);
  if (result || (libc_errno != ENAMETOOLONG && libc_errno != ERANGE))
    return result;
  return walk_directory();
}
} // namespace LIBC_NAMESPACE_DECL
