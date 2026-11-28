// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/fcntl_macros.h"
#include "src/__support/libc_errno.h"
#include "src/stdio/fclose.h"
#include "src/stdio/fdopen.h"
#include "src/stdio/fflush.h"
#include "src/stdio/fwrite.h"
#include "src/stdio/setbuffer.h"
#include "src/stdio/setlinebuf.h"
#include "src/unistd/close.h"
#include "src/unistd/pipe2.h"
#include "src/unistd/read.h"
#include "test/UnitTest/Test.h"
#include <errno.h>
TEST(LlvmLibcBufferingTest, IndependentPipeVisibilityAndOwnership) {
  for (int mode = 0; mode < 4; ++mode) {
    int fds[2];
    ASSERT_EQ(LIBC_NAMESPACE::pipe2(fds, O_NONBLOCK), 0);
    ::FILE *stream = LIBC_NAMESPACE::fdopen(fds[1], "w");
    ASSERT_NE(stream, nullptr);
    struct {
      char before;
      char buffer[64];
      char after;
    } storage{};
    storage.before = 37;
    storage.after = 91;
    if (mode == 0)
      LIBC_NAMESPACE::setlinebuf(stream);
    if (mode == 1)
      LIBC_NAMESPACE::setbuffer(stream, storage.buffer, sizeof(storage.buffer));
    if (mode == 2)
      LIBC_NAMESPACE::setbuffer(stream, nullptr, 64);
    if (mode == 3)
      LIBC_NAMESPACE::setbuffer(stream, storage.buffer, 0);
    char observed[2];
    ASSERT_EQ(LIBC_NAMESPACE::fwrite("a", 1, 1, stream), size_t(1));
    if (mode < 2) {
      EXPECT_EQ(LIBC_NAMESPACE::read(fds[0], observed, 2), ssize_t(-1));
      EXPECT_EQ(int(libc_errno), EAGAIN);
    } else {
      ASSERT_EQ(LIBC_NAMESPACE::read(fds[0], observed, 2), ssize_t(1));
      EXPECT_EQ(observed[0], 'a');
    }
    ASSERT_EQ(LIBC_NAMESPACE::fwrite("\n", 1, 1, stream), size_t(1));
    if (mode == 1) {
      EXPECT_EQ(LIBC_NAMESPACE::read(fds[0], observed, 2), ssize_t(-1));
      EXPECT_EQ(int(libc_errno), EAGAIN);
      ASSERT_EQ(LIBC_NAMESPACE::fflush(stream), 0);
    }
    ASSERT_EQ(LIBC_NAMESPACE::read(fds[0], observed, 2),
              ssize_t(mode < 2 ? 2 : 1));
    EXPECT_EQ(observed[mode < 2 ? 1 : 0], '\n');
    ASSERT_EQ(LIBC_NAMESPACE::fclose(stream), 0);
    EXPECT_EQ(LIBC_NAMESPACE::read(fds[0], observed, 2), ssize_t(0));
    EXPECT_EQ(storage.before, char(37));
    EXPECT_EQ(storage.after, char(91));
    ASSERT_EQ(LIBC_NAMESPACE::close(fds[0]), 0);
  }
}
