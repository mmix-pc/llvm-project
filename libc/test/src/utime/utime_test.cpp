// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "src/utime/utime.h"
#include "src/__support/libc_errno.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "utime test failed at line %d\n", __LINE__);               \
      return 1;                                                                \
    }                                                                          \
  } while (0)

int main() {
  char path[] = "utime-test-XXXXXX";
  int fd = mkstemp(path);
  CHECK(fd >= 0);
  CHECK(write(fd, "data", 4) == 4);
  struct utimbuf times = {123456789, 987654321};
  libc_errno = EDOM;
  CHECK(LIBC_NAMESPACE::utime(path, &times) == 0 && libc_errno == EDOM);
  struct stat st;
  CHECK(fstat(fd, &st) == 0);
  CHECK(st.st_atim.tv_sec == times.actime && st.st_atim.tv_nsec == 0);
  CHECK(st.st_mtim.tv_sec == times.modtime && st.st_mtim.tv_nsec == 0);
  CHECK(lseek(fd, 0, SEEK_CUR) == 4);
  char data[4];
  CHECK(pread(fd, data, 4, 0) == 4 && data[0] == 'd' && data[3] == 'a');
  char linkpath[64];
  snprintf(linkpath, sizeof(linkpath), "%s-link", path);
  CHECK(symlink(path, linkpath) == 0);
  times = {-123, 5000000000LL};
  CHECK(LIBC_NAMESPACE::utime(linkpath, &times) == 0);
  CHECK(fstat(fd, &st) == 0 && st.st_atim.tv_sec == times.actime &&
        st.st_mtim.tv_sec == times.modtime);
  timespec before, after;
  CHECK(clock_gettime(CLOCK_REALTIME_COARSE, &before) == 0);
  CHECK(LIBC_NAMESPACE::utime(path, nullptr) == 0);
  CHECK(clock_gettime(CLOCK_REALTIME, &after) == 0);
  CHECK(fstat(fd, &st) == 0 && st.st_atim.tv_sec >= before.tv_sec &&
        st.st_atim.tv_sec <= after.tv_sec &&
        st.st_mtim.tv_sec >= before.tv_sec && st.st_mtim.tv_sec <= after.tv_sec);
  CHECK(close(fd) == 0 && unlink(path) == 0);
  CHECK(LIBC_NAMESPACE::utime(linkpath, &times) == -1 && libc_errno == ENOENT);
  CHECK(unlink(linkpath) == 0);
  CHECK(LIBC_NAMESPACE::utime(path, &times) == -1 && libc_errno == ENOENT);
  CHECK(access(path, F_OK) == -1);
  return 0;
}
