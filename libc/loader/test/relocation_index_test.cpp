//===-- Relocation index tests ----------------------------------------===//
//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#include "dynamic_fixture.h"
#include "loader/linux/dynamic.h"
#include "loader/linux/syscall.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

using namespace loader_test;
static unsigned maps, unmaps;
static bool fail_mapping;
namespace LIBC_NAMESPACE_DECL {
namespace loader {
long raw_syscall(long n, long a1, long a2, long a3, long a4, long a5, long a6) {
  if (n == SYS_mmap && fail_mapping)
    return -ENOMEM;
  long result = ::syscall(n, a1, a2, a3, a4, a5, a6);
  if (result == -1)
    return -errno;
  maps += n == SYS_mmap;
  unmaps += n == SYS_munmap;
  return result;
}
} // namespace loader
} // namespace LIBC_NAMESPACE_DECL
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "%d: %s\n", __LINE__, #x);                               \
      return 1;                                                                \
    }                                                                          \
  } while (false)

struct Storage {
  void *p = nullptr;
  size_t length = 0;
  long allocate(size_t n, size_t, void *&out) {
    length = n;
    out = p = mmap(nullptr, n, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p != MAP_FAILED ? 0 : -ENOMEM;
  }
  ~Storage() {
    if (p && p != MAP_FAILED)
      munmap(p, length);
  }
};

static int check(unsigned count, unsigned pattern, unsigned malformed,
                 bool stable) {
  DynamicFixture f;
  const size_t size = 0x100000 + count * 512 + page;
  f.put(56, 2, 9);
  f.segment(0, PT_PHDR, PF_R, 64, 64, 9 * 56, 9 * 56, 8);
  f.segment(4, PT_LOAD, PF_R, 0x6000, 0x6000, count * 24,
            (count * 24 + page - 1) & ~(page - 1), page);
  f.segment(8, PT_LOAD, PF_R | PF_W, 0x100000, 0x100000, 0, size - 0x100000,
            page);
  f.set(DT_RELA, 0x6000);
  f.set(DT_RELASZ, count * 24);
  f.set(DT_RELACOUNT, count);
  auto *bytes =
      static_cast<unsigned char *>(mmap(nullptr, size, PROT_READ | PROT_WRITE,
                                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
  auto *offsets = static_cast<Address *>(
      mmap(nullptr, count * sizeof(Address), PROT_READ | PROT_WRITE,
           MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
  CHECK(bytes != MAP_FAILED && offsets != MAP_FAILED);
  memcpy(bytes, f.bytes, sizeof(f.bytes));
  for (unsigned i = 0; i < count; ++i)
    offsets[i] = 0x100000 + i * (pattern == 3 ? 512 : 8) + (pattern == 4);
  // Exercise the last slot of the bitmap and the first slot beyond it
  // in an unsorted table. Keep the outlier when injecting a late duplicate.
  if (pattern == 5 || pattern == 6)
    offsets[1] = 0x100000 + count * 512 - (pattern == 5 ? 8 : 0);
  if (pattern == 1) {
    for (unsigned i = 0; i < count / 2; ++i) {
      Address value = offsets[i];
      offsets[i] = offsets[count - 1 - i];
      offsets[count - 1 - i] = value;
    }
  } else if (pattern == 2) {
    unsigned seed = 123;
    for (unsigned i = count; i > 1; --i) {
      seed = seed * 1664525U + 1013904223U;
      unsigned j = seed % i;
      Address value = offsets[i - 1];
      offsets[i - 1] = offsets[j];
      offsets[j] = value;
    }
  }
  if (malformed == 1 || malformed == 2)
    offsets[count - 1] = offsets[0] + (malformed == 2 ? 7 : 0);
  if (malformed == 3)
    offsets[count - 1] = 0x700; // Protected, nonwritable metadata.
  auto put = [&](size_t at, Address value) {
    for (unsigned i = 0; i < 8; ++i) {
      bytes[at + 7 - i] = value & 255;
      value >>= 8;
    }
  };
  for (unsigned i = 0; i < count; ++i) {
    put(0x6000 + i * 24, offsets[i]);
    put(0x6008 + i * 24, 41);
    put(0x6010 + i * 24, 0x2000);
  }
  ElfImage image;
  MappedRegion region{0, {bytes, size}};
  CHECK((stable
             ? ElfImage::open_mapped({&region, 1}, 0, 64,
                                     ImageRole::SharedObject, bias, page, image)
             : ElfImage::open_file({bytes, size}, ImageRole::SharedObject, bias,
                                   page, image)) == ElfError::None);
  DynamicInfo info;
  Storage storage;
  unsigned before = maps;
  if (stable) {
    long result = DynamicInfo::open_stable(image, storage, info);
    CHECK(result == (fail_mapping && count > 256 ? -ENOMEM
                     : malformed                 ? -ENOEXEC
                                                 : 0));
  } else {
    auto result = DynamicInfo::open(image, info);
    CHECK(result == (fail_mapping && count > 256 ? DynamicError::Resource
                     : malformed                 ? DynamicError::Relocation
                                                 : DynamicError::None));
  }
  CHECK(maps == unmaps);
  CHECK(maps - before == (count > 256 && !fail_mapping ? 1U : 0U));
  if (malformed || (fail_mapping && count > 256)) {
    CHECK(!info.is_valid() && info.relocation_count() == 0);
  } else {
    CHECK(info.relocation_count() == count);
    CHECK(info.owns_metadata() == stable);
    for (unsigned i = 0; i < count; ++i) {
      DynamicRelocation r;
      CHECK(info.relocation(i, r) && r.offset == offsets[i]);
      Address original = 0;
      for (unsigned j = 0; j < 8; ++j)
        original = (original << 8) | bytes[0x6000 + i * 24 + j];
      CHECK(original == offsets[i]);
    }
  }
  munmap(offsets, count * sizeof(Address));
  munmap(bytes, size);
  return 0;
}

extern "C" int main() {
  const bool modes[] = {false, true};
  const unsigned counts[] = {256, 257, 16384};
  for (bool stable : modes) {
    for (unsigned n : counts)
      for (unsigned pattern = 0; pattern < 7; ++pattern)
        for (unsigned malformed = 0; malformed < 4; ++malformed)
          CHECK(check(n, pattern, malformed, stable) == 0);
    fail_mapping = true;
    CHECK(check(256, 2, 0, stable) == 0);
    CHECK(check(257, 2, 0, stable) == 0);
    fail_mapping = false;
    CHECK(check(16384, 2, 0, stable) == 0);
  }
  puts("relocation index: admission, order and mapping lifetime passed");
  return 0;
}
