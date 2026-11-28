// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIBC_SRC___SUPPORT_FILE_ACCOUNT_OUTPUT_H
#define LLVM_LIBC_SRC___SUPPORT_FILE_ACCOUNT_OUTPUT_H
#include "hdr/errno_macros.h"
#include "src/__support/File/file.h"
#include "src/__support/char_vector.h"
#include "src/__support/integer_to_string.h"
#include "src/__support/libc_errno.h"
namespace LIBC_NAMESPACE_DECL {
namespace internal {
inline bool valid_account_field(const char *field) {
  if (!field)
    return true;
  for (; *field; ++field)
    if (*field == ':' || *field == '\n')
      return false;
  return true;
}
class AccountLine {
  CharVector line;

public:
  bool character(char ch) { return line.append(ch); }
  bool text(const char *value, bool rewrite = false) {
    if (!value)
      return true;
    for (; *value; ++value) {
      char ch = *value;
      if (rewrite && (ch == ':' || ch == '\n'))
        ch = ' ';
      if (!line.append(ch))
        return false;
    }
    return true;
  }
  template <typename T> bool number(T value) {
    IntegerToString<T> number(value);
    for (char ch : number.view())
      if (!line.append(ch))
        return false;
    return true;
  }
  int finish(File *file, bool ready) {
    if (!ready || !line.append('\n')) {
      libc_errno = ENOMEM;
      return -1;
    }
    auto written = file->write(line.c_str(), line.length());
    if (written.has_error() || written.value != line.length()) {
      libc_errno = written.has_error() ? written.error : EIO;
      return -1;
    }
    return 0;
  }
};
} // namespace internal
} // namespace LIBC_NAMESPACE_DECL
#endif
