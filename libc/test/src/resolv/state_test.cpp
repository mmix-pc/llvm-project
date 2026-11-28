// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "hdr/errno_macros.h"
#include "hdr/netdb_macros.h"
#include "hdr/sys_socket_macros.h"
#include "src/__support/File/file.h"
#include "src/__support/libc_errno.h"
#include "src/resolv/state.h"
#include "src/stdio/remove.h"
#include "src/string/memory_utils/inline_memcpy.h"
#include "test/UnitTest/Test.h"
using namespace LIBC_NAMESPACE;
namespace {
struct ConfigFile {
  // Retain the owning CString returned by the default test framework.
  decltype(libc_make_test_file_path("resolver-config")) path =
      libc_make_test_file_path("resolver-config");
  ~ConfigFile() { LIBC_NAMESPACE::remove(path); }
  bool write(const char *text) {
    auto f = openfile(path, "w");
    if (!f)
      return false;
    size_t n = 0;
    while (text[n])
      ++n;
    auto result = f.value()->write(text, n);
    bool ok = !result.has_error() && result.value == n;
    return f.value()->close() == 0 && ok;
  }
};
constexpr char FIRST[] =
    "nameserver 127.0.0.1\nnameserver ::1\nsearch First.test "
    "second.test\noptions timeout:1 attempts:2 ndots:3\n";
constexpr char SECOND[] = "nameserver 127.0.0.2\nsearch next.test\noptions "
                          "timeout:2 attempts:1 ndots:1\n";
} // namespace
TEST(LlvmLibcResolverState, ExplicitSnapshotAndTransaction) {
  ConfigFile file;
  ASSERT_TRUE(file.write(FIRST));
  resolver::State state{};
  ASSERT_EQ(resolver::initialize(state, file.path), 0);
  EXPECT_EQ(state.nscount, 2);
  EXPECT_EQ(state.ndots, 3U);
  EXPECT_STREQ(state.defdname, "first.test");
  EXPECT_EQ(state.dnsrch[0], state.defdname);
  EXPECT_STREQ(state.dnsrch[1], "second.test");
  resolver::Config snapshot;
  ASSERT_EQ(resolver::snapshot(state, snapshot, false, file.path), 0);
  EXPECT_EQ(snapshot.server_count, 2U);
  EXPECT_EQ(snapshot.servers[1].address.ss_family, sa_family_t(AF_INET6));
  ASSERT_TRUE(file.write(SECOND));
  ASSERT_EQ(resolver::snapshot(state, snapshot, false, file.path), 0);
  EXPECT_EQ(snapshot.timeout, 1U);
  EXPECT_STREQ(snapshot.search[0], "first.test");
  unsigned char before[sizeof(state)];
  inline_memcpy(before, &state, sizeof(state));
  libc_errno = EDOM;
  EXPECT_EQ(resolver::initialize(state, "/no-such-resolver-input"), EAI_SYSTEM);
  EXPECT_EQ(int(libc_errno), ENOENT);
  auto *after = reinterpret_cast<unsigned char *>(&state);
  for (size_t i = 0; i < sizeof(state); ++i)
    EXPECT_EQ(before[i], after[i]);
  ASSERT_EQ(resolver::initialize(state, file.path), 0);
  EXPECT_EQ(state.nscount, 1);
  EXPECT_EQ(state.retrans, 2);
  EXPECT_STREQ(state.defdname, "next.test");
  resolver::close(state);
  ASSERT_EQ(resolver::snapshot(state, snapshot, false, file.path), 0);
  EXPECT_STREQ(snapshot.search[0], "next.test");
}
TEST(LlvmLibcResolverState, DefaultReloadOverridesAndRecovery) {
  ConfigFile file;
  ASSERT_TRUE(file.write(FIRST));
  resolver::State state{};
  ASSERT_EQ(resolver::initialize(state, file.path), 0);
  resolver::Config snapshot;
  ASSERT_TRUE(file.write(SECOND));
  ASSERT_EQ(resolver::snapshot(state, snapshot, true, file.path), 0);
  EXPECT_EQ(snapshot.timeout, 2U);
  EXPECT_STREQ(state.defdname, "next.test");
  state.retrans = 7;
  ASSERT_TRUE(file.write(FIRST));
  ASSERT_EQ(resolver::snapshot(state, snapshot, true, file.path), 0);
  EXPECT_EQ(snapshot.timeout, 7U);
  EXPECT_STREQ(snapshot.search[0], "next.test");
  state.retrans = 2;
  ASSERT_EQ(resolver::snapshot(state, snapshot, true, file.path), 0);
  EXPECT_STREQ(snapshot.search[0], "next.test");
  ASSERT_EQ(resolver::initialize(state, file.path), 0);
  state.options |= RES_NORELOAD;
  ASSERT_TRUE(file.write(SECOND));
  ASSERT_EQ(resolver::snapshot(state, snapshot, true, file.path), 0);
  EXPECT_STREQ(snapshot.search[0], "first.test");
  ASSERT_EQ(resolver::initialize(state, file.path), 0);
  unsigned char before[sizeof(state)];
  inline_memcpy(before, &state, sizeof(state));
  EXPECT_EQ(
      resolver::snapshot(state, snapshot, true, "/no-such-resolver-input"),
      EAI_SYSTEM);
  auto *after = reinterpret_cast<unsigned char *>(&state);
  for (size_t i = 0; i < sizeof(state); ++i)
    EXPECT_EQ(before[i], after[i]);
  ASSERT_TRUE(file.write(FIRST));
  ASSERT_EQ(resolver::snapshot(state, snapshot, true, file.path), 0);
  EXPECT_STREQ(state.defdname, "first.test");
}
TEST(LlvmLibcResolverState, IndependentStorageAndInvalidOverrides) {
  ConfigFile file;
  ASSERT_TRUE(file.write(FIRST));
  resolver::State a{}, b{};
  ASSERT_EQ(resolver::initialize(a, file.path), 0);
  ASSERT_EQ(resolver::initialize(b, file.path), 0);
  EXPECT_NE(a.dnsrch[0], b.dnsrch[0]);
  a.defdname[0] = 'X';
  resolver::Config one, two;
  ASSERT_EQ(resolver::snapshot(a, one, true, file.path), 0);
  ASSERT_EQ(resolver::snapshot(b, two, true, file.path), 0);
  EXPECT_STREQ(one.search[0], "Xirst.test");
  EXPECT_STREQ(two.search[0], "first.test");
  a.options |= 1UL << 63;
  EXPECT_EQ(resolver::snapshot(a, one, false, file.path), EAI_FAIL);
  EXPECT_EQ(int(libc_errno), EINVAL);
  ASSERT_EQ(resolver::initialize(a, file.path), 0);
  a.nscount = MAXNS + 1;
  EXPECT_EQ(resolver::snapshot(a, one, false, file.path), EAI_FAIL);
}
TEST(LlvmLibcResolverState, InitialDefaultOverridesAreNotLost) {
  ConfigFile file;
  ASSERT_TRUE(file.write(FIRST));
  resolver::State state = resolver::default_state();
  state.retrans = 9;
  resolver::Config config;
  ASSERT_EQ(resolver::snapshot(state, config, true, file.path), 0);
  EXPECT_EQ(config.timeout, 9U);
  ASSERT_TRUE(file.write(SECOND));
  ASSERT_EQ(resolver::snapshot(state, config, true, file.path), 0);
  EXPECT_STREQ(config.search[0], "first.test");
  resolver::State fresh = resolver::default_state();
  ASSERT_TRUE(file.write(SECOND));
  ASSERT_EQ(resolver::snapshot(fresh, config, true, file.path), 0);
  EXPECT_STREQ(config.search[0], "next.test");
  ASSERT_TRUE(file.write(FIRST));
  ASSERT_EQ(resolver::snapshot(fresh, config, true, file.path), 0);
  EXPECT_STREQ(config.search[0], "first.test");
}

TEST(LlvmLibcResolverState, ExplicitRotationHasIndependentCursor) {
  ConfigFile file;
  ASSERT_TRUE(file.write(FIRST));
  resolver::State state{};
  ASSERT_EQ(resolver::initialize(state, file.path), 0);
  state.options |= RES_ROTATE;
  resolver::Config config;
  ASSERT_EQ(resolver::snapshot(state, config, false, file.path), 0);
  EXPECT_EQ(config.start_server, 0U);
  ASSERT_EQ(resolver::snapshot(state, config, false, file.path), 0);
  EXPECT_EQ(config.start_server, 1U);
  ASSERT_EQ(resolver::snapshot(state, config, false, file.path), 0);
  EXPECT_EQ(config.start_server, 0U);
}
