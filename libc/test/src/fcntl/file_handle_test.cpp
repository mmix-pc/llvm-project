// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/__support/OSUtil/linux/syscall.h"
#include "src/__support/libc_errno.h"
#include "src/fcntl/name_to_handle_at.h"
#include "src/fcntl/open_by_handle_at.h"
#include "test/UnitTest/Test.h"
#include <sys/syscall.h>

static int reply;
static int seen_fd, seen_flags;
static const char *seen_path;
static struct file_handle *seen_handle;
static int *seen_mount;

// Replace only syscall transport; exercise the production wrappers and their
// error handling, including kernel copy-out on EOVERFLOW.
namespace LIBC_NAMESPACE_DECL {
template <>
LIBC_INLINE int
syscall_impl<int, int, const char *, struct file_handle *, int *, int>(
    long number, int fd, const char *path, struct file_handle *handle,
    int *mount_id, int flags) {
  EXPECT_EQ(number, long(SYS_name_to_handle_at));
  seen_fd = fd;
  seen_path = path;
  seen_handle = handle;
  seen_mount = mount_id;
  seen_flags = flags;
  if (reply == -EOVERFLOW)
    handle->handle_bytes = 24;
  if (reply == 0) {
    handle->handle_type = 7;
    *mount_id = 42;
  }
  return reply;
}
template <>
LIBC_INLINE int syscall_impl<int, int, struct file_handle *, int>(
    long number, int fd, struct file_handle *handle, int flags) {
  EXPECT_EQ(number, long(SYS_open_by_handle_at));
  seen_fd = fd;
  seen_handle = handle;
  seen_flags = flags;
  return reply;
}
} // namespace LIBC_NAMESPACE_DECL

#include "src/fcntl/linux/name_to_handle_at.cpp"
#include "src/fcntl/linux/open_by_handle_at.cpp"

TEST(LlvmLibcFileHandleTest, ForwardingAndCopyout) {
  struct file_handle handle = {};
  int mount_id = -1;
  const char path[] = "object";
  reply = -EOVERFLOW;
  EXPECT_EQ(
      LIBC_NAMESPACE::name_to_handle_at(9, path, &handle, &mount_id, 0x400),
      -1);
  EXPECT_EQ(int(libc_errno), EOVERFLOW);
  EXPECT_EQ(handle.handle_bytes, 24u);
  EXPECT_EQ(seen_fd, 9);
  EXPECT_EQ(seen_flags, 0x400);
  EXPECT_EQ(seen_path, path);
  EXPECT_EQ(seen_handle, &handle);
  EXPECT_EQ(seen_mount, &mount_id);
  reply = 0;
  libc_errno = EDOM;
  EXPECT_EQ(LIBC_NAMESPACE::name_to_handle_at(9, path, &handle, &mount_id, 0),
            0);
  EXPECT_EQ(int(libc_errno), EDOM);
  EXPECT_EQ(handle.handle_type, 7);
  EXPECT_EQ(mount_id, 42);
  reply = 17;
  EXPECT_EQ(LIBC_NAMESPACE::open_by_handle_at(9, &handle, 0x80000), 17);
  EXPECT_EQ(int(libc_errno), EDOM);
  EXPECT_EQ(seen_fd, 9);
  EXPECT_EQ(seen_handle, &handle);
  EXPECT_EQ(seen_flags, 0x80000);
  const int errors[] = {ENOSYS, EPERM, ESTALE, EINVAL, EBADF, EFAULT};
  for (int error : errors) {
    reply = -error;
    EXPECT_EQ(LIBC_NAMESPACE::name_to_handle_at(9, path, &handle, &mount_id, 0),
              -1);
    EXPECT_EQ(int(libc_errno), error);
    EXPECT_EQ(LIBC_NAMESPACE::open_by_handle_at(9, &handle, 0), -1);
    EXPECT_EQ(int(libc_errno), error);
  }
}
