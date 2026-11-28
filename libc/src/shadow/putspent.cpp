// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "src/shadow/putspent.h"
#include "src/__support/File/account_output.h"
#include "src/__support/common.h"
namespace LIBC_NAMESPACE_DECL {
LLVM_LIBC_FUNCTION(int, putspent, (const struct spwd *entry, ::FILE *stream)) {
  if (!entry || !stream || !entry->sp_namp ||
      !internal::valid_account_field(entry->sp_namp) ||
      !internal::valid_account_field(entry->sp_pwdp)) {
    libc_errno = EINVAL;
    return -1;
  }
  internal::AccountLine line;
  bool ok = line.text(entry->sp_namp) && line.character(':') &&
            line.text(entry->sp_pwdp) && line.character(':');
  const long numbers[] = {entry->sp_lstchg, entry->sp_min,   entry->sp_max,
                          entry->sp_warn,   entry->sp_inact, entry->sp_expire};
  for (long value : numbers)
    ok = ok && (value == -1 || line.number(value)) && line.character(':');
  ok = ok && (entry->sp_flag == ~0UL || line.number(entry->sp_flag));
  return line.finish(reinterpret_cast<File *>(stream), ok);
}
} // namespace LIBC_NAMESPACE_DECL
