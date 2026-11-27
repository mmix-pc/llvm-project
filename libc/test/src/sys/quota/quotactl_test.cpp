// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "include/llvm-libc-types/struct_dqblk.h"
#include "include/llvm-libc-types/struct_dqinfo.h"
#include "src/__support/OSUtil/linux/syscall.h"
#include "src/__support/libc_errno.h"
#include "src/sys/quota/quotactl.h"
#include "test/UnitTest/Test.h"
#include <linux/quota.h>
#include <stddef.h>
#include <sys/syscall.h>

static_assert(sizeof(dqblk) == sizeof(if_dqblk));
static_assert(sizeof(dqinfo) == sizeof(if_dqinfo));
static_assert(offsetof(dqblk, dqb_valid) == offsetof(if_dqblk, dqb_valid));
static_assert(offsetof(dqinfo, dqi_flags) == offsetof(if_dqinfo, dqi_flags));
static int reply, seen_cmd, seen_id;
static const char *seen_special;
static char *seen_addr;
namespace LIBC_NAMESPACE_DECL {
// Inject only syscall transport. Kernel command bits and pointers must pass
// through unchanged, including a high command bit in the signed public int.
template <>
LIBC_INLINE int syscall_impl<int, int, const char *, int, char *>(
    long number, int cmd, const char *special, int id, char *addr) {
  EXPECT_EQ(number, long(SYS_quotactl));
  seen_cmd = cmd;
  seen_special = special;
  seen_id = id;
  seen_addr = addr;
  if (reply == 0 && addr) {
    auto *quota = reinterpret_cast<dqblk *>(addr);
    quota->dqb_curspace = 0x100000002ULL;
    quota->dqb_valid = QIF_SPACE;
  }
  return reply;
}
} // namespace LIBC_NAMESPACE_DECL
#include "src/sys/quota/linux/quotactl.cpp"

TEST(LlvmLibcQuotactlTest, ForwardingCopyoutAndErrors) {
  const char special[] = "/dev/test";
  int cmd = static_cast<int>(QCMD(unsigned(Q_GETQUOTA), PRJQUOTA));
  dqblk quota = {};
  char *addr = reinterpret_cast<char *>(&quota);
  reply = 0;
  libc_errno = EDOM;
  EXPECT_EQ(LIBC_NAMESPACE::quotactl(cmd, special, 123, addr), 0);
  EXPECT_EQ(int(libc_errno), EDOM);
  EXPECT_EQ(seen_cmd, cmd);
  EXPECT_EQ(seen_special, special);
  EXPECT_EQ(seen_id, 123);
  EXPECT_EQ(seen_addr, addr);
  EXPECT_EQ(quota.dqb_curspace, decltype(quota.dqb_curspace)(0x100000002ULL));
  EXPECT_EQ(quota.dqb_valid, unsigned(QIF_SPACE));
  EXPECT_EQ(LIBC_NAMESPACE::quotactl(QCMD(unsigned(Q_SYNC), USRQUOTA), nullptr,
                                     0, nullptr),
            0);
  EXPECT_EQ(seen_special, static_cast<const char *>(nullptr));
  EXPECT_EQ(seen_addr, static_cast<char *>(nullptr));
  const int errors[] = {ENOSYS, EPERM, EINVAL, ESRCH, EFAULT, ENOENT, ENOTBLK};
  for (int error : errors) {
    reply = -error;
    EXPECT_EQ(LIBC_NAMESPACE::quotactl(cmd, special, 123, addr), -1);
    EXPECT_EQ(int(libc_errno), error);
    EXPECT_EQ(quota.dqb_curspace, decltype(quota.dqb_curspace)(0x100000002ULL));
  }
}
