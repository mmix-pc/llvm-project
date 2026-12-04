//===-- Implementation of fopencookie -------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "src/stdio/fopencookie.h"
#include "hdr/errno_macros.h"
#include "hdr/stdio_macros.h"
#include "hdr/types/FILE.h"
#include "hdr/types/cookie_io_functions_t.h"
#include "hdr/types/off_t.h"
#include "src/__support/CPP/new.h"
#include "src/__support/File/file.h"
#include "src/__support/alloc-checker.h"

#include "src/__support/libc_errno.h"
#include "src/__support/macros/config.h"

namespace LIBC_NAMESPACE_DECL {

namespace {

class CookieFile : public LIBC_NAMESPACE::File {
  uint8_t staging[DEFAULT_BUFFER_SIZE];
  void *cookie;
  cookie_io_functions_t ops;
  bool append;

  static FileIOResult cookie_write(File *f, const void *data, size_t size);
  static FileIOResult cookie_read(File *f, void *data, size_t size);
  static ErrorOr<off_t> cookie_seek(File *f, off_t offset, int whence);
  static int cookie_close(File *f);
  static void destroy(File *f) { delete static_cast<CookieFile *>(f); }

public:
  CookieFile(void *c, cookie_io_functions_t cops, File::ModeFlags mode)
      : File(cookie_write, cookie_read, cookie_seek, cookie_close, staging,
             sizeof(staging), _IOFBF, false, mode, nullptr,
             /*descriptor=*/false, nullptr, destroy),
        cookie(c), ops(cops), append(mode & ModeFlags(OpenMode::APPEND)) {
    try_set_orientation_unlocked(Orientation::BYTE);
  }
};

FileIOResult CookieFile::cookie_write(File *f, const void *data, size_t size) {
  auto cookie_file = reinterpret_cast<CookieFile *>(f);
  if (cookie_file->ops.write == nullptr)
    return {0, EBADF};
  if (cookie_file->append && cookie_file->ops.seek) {
    auto end = cookie_seek(f, 0, SEEK_END);
    if (!end)
      return {0, end.error()};
  }
  ssize_t result = cookie_file->ops.write(
      cookie_file->cookie, reinterpret_cast<const char *>(data), size);
  if (result < 0 || static_cast<size_t>(result) > size)
    return {0, libc_errno ? int(libc_errno) : EIO};
  // A short cookie write is an error, not a request to retry the callback.
  return {static_cast<size_t>(result),
          static_cast<size_t>(result) == size
              ? 0
              : (libc_errno ? int(libc_errno) : EIO)};
}

FileIOResult CookieFile::cookie_read(File *f, void *data, size_t size) {
  auto cookie_file = reinterpret_cast<CookieFile *>(f);
  if (cookie_file->ops.read == nullptr)
    return {0, EBADF};
  ssize_t result = cookie_file->ops.read(cookie_file->cookie,
                                         reinterpret_cast<char *>(data), size);
  if (result < 0 || static_cast<size_t>(result) > size)
    return {0, libc_errno ? int(libc_errno) : EIO};
  return static_cast<size_t>(result);
}

ErrorOr<off_t> CookieFile::cookie_seek(File *f, off_t offset, int whence) {
  auto cookie_file = reinterpret_cast<CookieFile *>(f);
  if (cookie_file->ops.seek == nullptr) {
    return Error(ESPIPE);
  }
  off64_t offset64 = offset;
  int result = cookie_file->ops.seek(cookie_file->cookie, &offset64, whence);
  if (result == 0)
    return offset64;
  return Error(libc_errno ? int(libc_errno) : EIO);
}

int CookieFile::cookie_close(File *f) {
  auto cookie_file = reinterpret_cast<CookieFile *>(f);
  if (cookie_file->ops.close == nullptr)
    return 0;
  int result = cookie_file->ops.close(cookie_file->cookie);
  return result == 0 ? 0 : (libc_errno ? int(libc_errno) : EIO);
}

} // anonymous namespace

LLVM_LIBC_FUNCTION(::FILE *, fopencookie,
                   (void *cookie, const char *mode,
                    cookie_io_functions_t ops)) {
  auto flags = mode && (*mode == 'r' || *mode == 'w' || *mode == 'a')
                   ? File::mode_flags(mode)
                   : 0;
  if (!flags) {
    libc_errno = EINVAL;
    return nullptr;
  }
  AllocChecker ac;
  auto *file = new (ac) CookieFile(cookie, ops, flags);
  if (!ac) {
    libc_errno = ENOMEM;
    return nullptr;
  }
  File::add_file(file);
  return reinterpret_cast<::FILE *>(file);
}

} // namespace LIBC_NAMESPACE_DECL
