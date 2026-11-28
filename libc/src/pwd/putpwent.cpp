// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/pwd/putpwent.h"
#include "src/__support/File/account_output.h"
#include "src/__support/common.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, putpwent,
                   (const struct passwd *entry, ::FILE *stream)) {
  if (!entry || !stream || !entry->pw_name ||
      !internal::valid_account_field(entry->pw_name) ||
      !internal::valid_account_field(entry->pw_passwd) ||
      !internal::valid_account_field(entry->pw_dir) ||
      !internal::valid_account_field(entry->pw_shell)) {
    libc_errno = EINVAL;
    return -1;
  }
  internal::AccountLine line;
  bool ok = line.text(entry->pw_name) && line.character(':') &&
            line.text(entry->pw_passwd) && line.character(':');
  bool marker = entry->pw_name[0] == '+' || entry->pw_name[0] == '-';
  ok = ok && (marker || line.number(entry->pw_uid)) && line.character(':') &&
       (marker || line.number(entry->pw_gid)) && line.character(':') &&
       line.text(entry->pw_gecos, true) && line.character(':') &&
       line.text(entry->pw_dir) && line.character(':') &&
       line.text(entry->pw_shell);
  return line.finish(reinterpret_cast<File *>(stream), ok);
}
} // namespace LIBC_NAMESPACE_DECL
