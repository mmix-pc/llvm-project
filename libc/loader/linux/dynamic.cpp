//===-- Checked dynamic metadata -----------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "loader/linux/dynamic.h"
#include "hdr/errno_macros.h"
#include "hdr/sys_mman_macros.h"
#include "loader/linux/syscall.h"
#include "loader/linux/target.h"
#include <sys/syscall.h>

namespace LIBC_NAMESPACE_DECL {
namespace loader {

// Keep small tables on the stack. Large indexes are private temporary mappings,
// never libc allocations or persistent image metadata. The open wrappers
// release them on every admission path, including malformed input and
// allocation failure.
class RelocationScratch {
  Address local[256];
  Address *mapped = nullptr;
  size_t bytes = 0;

public:
  long error = 0;
  Address *reserve(size_t count) {
    if (count <= 256)
      return local;
    if (count > static_cast<size_t>(__LONG_MAX__) / sizeof(Address)) {
      error = -EOVERFLOW;
      return nullptr;
    }
    bytes = count * sizeof(Address);
    long result =
        raw_syscall(SYS_mmap, 0, static_cast<long>(bytes),
                    PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (result < 0) {
      error = result;
      return nullptr;
    }
    mapped = reinterpret_cast<Address *>(result);
    return mapped;
  }
  long release() {
    if (!mapped)
      return 0;
    long result = raw_syscall(SYS_munmap, reinterpret_cast<long>(mapped),
                              static_cast<long>(bytes));
    mapped = nullptr;
    return result;
  }
};

// Only the scratch index may change. Preserve relocation execution order.
static bool disjoint_destinations(Address *offsets, size_t count, bool sorted,
                                  Bytes relas, bool big) {
  // Dense, aligned eight-byte destinations overlap exactly when their
  // slot numbers coincide. Reuse the offset scratch as a bitmap and
  // replay the immutable RELA offsets without touching the execution order.
  if (!sorted) {
    Address low = offsets[0], high = low, combined = low;
    for (size_t i = 1; i < count; ++i) {
      Address offset = offsets[i];
      combined |= offset;
      if (offset < low)
        low = offset;
      if (offset > high)
        high = offset;
    }
    Address last_word = (high - low) / (8 * 64);
    if (!relas.empty() && !(combined & 7) && last_word < count) {
      for (Address i = 0; i <= last_word; ++i)
        offsets[i] = 0;
      for (size_t i = 0; i < count; ++i) {
        Address offset = read_elf_integer<Address>(relas.data() + i * 24, big);
        Address slot = (offset - low) / 8;
        if (slot / 64 > last_word || (offset & 7))
          return false;
        Address &word = offsets[slot / 64];
        Address mask = Address(1) << (slot % 64);
        if (word & mask)
          return false;
        word |= mask;
      }
      return true;
    }
  }

  // For sparse or unaligned tables, iterative heapsort bounds worst-case
  // work at O(n log n) without recursion or dependencies on libc.
  auto sift = [&](size_t root, size_t end) {
    while (root < end / 2) {
      size_t child = root * 2 + 1;
      if (child + 1 < end && offsets[child] < offsets[child + 1])
        ++child;
      if (offsets[root] >= offsets[child])
        break;
      Address value = offsets[root];
      offsets[root] = offsets[child];
      offsets[child] = value;
      root = child;
    }
  };
  if (!sorted) {
    for (size_t i = count / 2; i; --i)
      sift(i - 1, count);
    for (size_t end = count; end > 1; --end) {
      Address value = offsets[0];
      offsets[0] = offsets[end - 1];
      offsets[end - 1] = value;
      sift(0, end - 1);
    }
  }
  for (size_t i = 1; i < count; ++i)
    if (offsets[i] - offsets[i - 1] < 8)
      return false;
  return true;
}

// Structural extent discovery only. The full parser is the admission step.
namespace snapshot_ranges {
struct Range {
  Address start, size;
  DynamicTag tag;
};
struct Plan {
  Range ranges[24];
  unsigned count = 0;

  bool add(const ElfImage &image, Address start, Address size,
           DynamicTag tag = DynamicTag::Count) {
    if (!size)
      return true;
    if (count == 24 || size > Address(-1) - start ||
        image.file_backed_bytes(start, size).size() != size)
      return false;
    ranges[count++] = {start, size, tag};
    return true;
  }
};

static bool version_extent(Bytes b, bool big, bool def, Address count,
                           Address &extent) {
  const Address header = def ? 20 : 16, auxiliary = def ? 8 : 16;
  if (!count || count > 32767 || count > b.size() / header)
    return false;
  Address at = 0;
  extent = 0;
  for (Address i = 0; i < count; ++i) {
    if (at > b.size() || header > b.size() - at)
      return false;
    const auto *p = b.data() + at;
    Address n = read_elf_integer<Elf64_Half>(p + (def ? 6 : 2), big);
    Address offset = read_elf_integer<Elf64_Word>(p + (def ? 12 : 8), big);
    Address next = read_elf_integer<Elf64_Word>(p + (def ? 16 : 12), big);
    if (!n || offset < header || offset > b.size() - at ||
        n > (b.size() - at - offset) / auxiliary)
      return false;
    Address aux = at + offset;
    if (at + header > extent)
      extent = at + header;
    for (Address j = 0; j < n; ++j) {
      if (aux > b.size() || auxiliary > b.size() - aux)
        return false;
      if (aux + auxiliary > extent)
        extent = aux + auxiliary;
      Address step =
          read_elf_integer<Elf64_Word>(b.data() + aux + (def ? 4 : 12), big);
      if (j + 1 < n && (step < auxiliary || step > b.size() - aux))
        return false;
      aux += step;
    }
    if (i + 1 < count && (next < header || next > b.size() - at))
      return false;
    at += next;
  }
  return true;
}

// When DT_HASH is present it already supplies the symbol count. GNU-only
// images need a structural chain walk bounded by both tables.
static bool hash_extents(const ElfImage &image, bool big, Address symbols,
                         Address sysv, Address gnu, Plan &out, Address &count) {
  const Address limit = image.file_backed_tail(symbols).size() / 24;
  auto word = [big](Bytes b, Address i) {
    return Address(read_elf_integer<Elf64_Word>(b.data() + i * 4, big));
  };
  count = 0;
  if (sysv) {
    Bytes b = image.file_backed_tail(sysv);
    if (b.size() < 8)
      return false;
    Address buckets = word(b, 0);
    count = word(b, 1);
    if (!buckets || !count || count > limit ||
        !out.add(image, sysv, (2 + buckets + count) * 4, DynamicTag::Hash))
      return false;
  }
  if (gnu) {
    Bytes b = image.file_backed_tail(gnu);
    if (b.size() < 16)
      return false;
    const Address buckets = word(b, 0), start = word(b, 1), blooms = word(b, 2);
    const Address chain = 4 + 2 * blooms + buckets;
    if (!buckets || !blooms || !start || start > limit ||
        chain > b.size() / 4 || (count && start > count))
      return false;
    if (!count) {
      const Address span = b.size() / 4 - chain;
      count = start;
      Address visits = 0;
      for (Address i = 0; i < buckets; ++i) {
        Address index = word(b, chain - buckets + i);
        if (!index)
          continue;
        if (index < start)
          return false;
        for (;;) {
          if (index >= limit || index - start >= span || ++visits > span)
            return false;
          Address entry = word(b, chain + index - start);
          if (++index > count)
            count = index;
          if (entry & 1)
            break;
        }
      }
    }
    if (!out.add(image, gnu, (chain + count - start) * 4, DynamicTag::GnuHash))
      return false;
  }
  return count && out.add(image, symbols, count * 24, DynamicTag::Symtab);
}

static bool discover(const ElfImage &image, Plan &out) {
  const auto *header = image.header();
  const bool big = header->e_ident[EI_DATA] == ELFDATA2MSB;
  Bytes dynamic;
  for (unsigned i = 0; i < header->e_phnum; ++i) {
    Elf64_Phdr ph;
    if (!image.program_header(i, ph))
      return false;
    if (ph.p_type == PT_DYNAMIC && !out.add(image, ph.p_vaddr, ph.p_filesz))
      return false;
    if (ph.p_type == PT_DYNAMIC)
      dynamic = image.file_backed_bytes(ph.p_vaddr, ph.p_filesz);
  }
  struct Tags {
    Address address, size;
  };
  static constexpr Tags tags[] = {
      {DT_STRTAB, DT_STRSZ},       {DT_RELA, DT_RELASZ},
      {DT_JMPREL, DT_PLTRELSZ},    {DT_VERDEF, DT_VERDEFNUM},
      {DT_VERNEED, DT_VERNEEDNUM},
  };
  struct Table {
    Address address, size;
  };
  Table tables[sizeof(tags) / sizeof(tags[0])];
  __builtin_memset_inline(tables, 0, sizeof(tables));
  Address symbols = 0, sysv = 0, gnu = 0, versym = 0;
  bool terminated = false;
  for (size_t i = 0; i + 16 <= dynamic.size(); i += 16) {
    auto tag = read_elf_integer<Address>(dynamic.data() + i, big);
    auto value = read_elf_integer<Address>(dynamic.data() + i + 8, big);
    if (tag == DT_NULL) {
      terminated = true;
      break;
    }
    switch (tag) {
    case DT_SYMTAB:
      symbols = value;
      break;
    case DT_HASH:
      sysv = value;
      break;
    case DT_GNU_HASH:
      gnu = value;
      break;
    case DT_VERSYM:
      versym = value;
      break;
    default:
      for (unsigned j = 0; j < sizeof(tags) / sizeof(tags[0]); ++j) {
        if (tag == tags[j].address)
          tables[j].address = value;
        if (tag == tags[j].size)
          tables[j].size = value;
      }
    }
  }
  Address count;
  if (!terminated ||
      !hash_extents(image, big, symbols, sysv, gnu, out, count) ||
      (versym && !out.add(image, versym, count * 2)))
    return false;
  for (unsigned j = 0; j < sizeof(tags) / sizeof(tags[0]); ++j) {
    const auto &t = tables[j];
    Address tag = tags[j].address;
    if (!t.size)
      continue;
    Address size = t.size;
    if ((tag == DT_VERDEF || tag == DT_VERNEED) &&
        !version_extent(image.file_backed_tail(t.address), big,
                        tag == DT_VERDEF, t.size, size))
      return false;
    if (!out.add(image, t.address, size,
                 tag == DT_VERDEF    ? DynamicTag::Verdef
                 : tag == DT_VERNEED ? DynamicTag::Verneed
                                     : DynamicTag::Count))
      return false;
  }
  return true;
}
} // namespace snapshot_ranges

// The arena aligns each destination to an octa. The alias type allows
// reading the object representation without assuming a source object type.
template <class Word>
static void copy_snapshot_words(unsigned char *&destination,
                                const unsigned char *&source,
                                size_t &remaining) {
  using Block __attribute__((may_alias)) = Word;
  if (reinterpret_cast<uintptr_t>(source) % alignof(Block))
    return;
  while (remaining >= sizeof(Block)) {
    *reinterpret_cast<Block *>(destination) =
        *reinterpret_cast<const volatile Block *>(source);
    destination += sizeof(Block);
    source += sizeof(Block);
    remaining -= sizeof(Block);
  }
}

static void copy_snapshot_bytes(unsigned char *destination, Bytes source) {
  auto *input = source.data();
  size_t remaining = source.size();
  copy_snapshot_words<uint64_t>(destination, input, remaining);
  copy_snapshot_words<uint32_t>(destination, input, remaining);
  auto *bytes = static_cast<const volatile unsigned char *>(input);
  for (size_t i = 0; i < remaining; ++i)
    destination[i] = bytes[i];
}

class OwnedMetadataInput {
  struct Range {
    Address start;
    Bytes data;
    DynamicTag tag;
  };
  Range saved[24];
  unsigned count = 0;
  const ElfImage &image;
  bool owned;

public:
  explicit OwnedMetadataInput(const ElfImage &image, bool owned = false)
      : image(image), owned(owned) {}

  long capture(const snapshot_ranges::Plan &plan, void *owner,
               long (*allocate)(void *, size_t, void *&)) {
    size_t bytes = 0;
    for (unsigned i = 0; i < plan.count; ++i) {
      const auto &r = plan.ranges[i];
      if (r.size > __SIZE_MAX__ - 7 ||
          ((r.size + 7) & ~Address(7)) > __SIZE_MAX__ - bytes)
        return -EOVERFLOW;
      bytes += (r.size + 7) & ~Address(7);
    }
    void *buffer;
    long error = allocate(owner, bytes, buffer);
    if (error)
      return error;
    auto *dst = static_cast<unsigned char *>(buffer);
    for (unsigned i = 0; i < plan.count; ++i) {
      const auto &r = plan.ranges[i];
      Bytes source = image.file_backed_bytes(r.start, r.size);
      if (source.size() != r.size)
        return -ENOEXEC;
      copy_snapshot_bytes(dst, source);
      saved[count].start = r.start;
      saved[count].tag = r.tag;
      Bytes span(dst, r.size);
      __builtin_memcpy_inline(&saved[count].data, &span, sizeof(span));
      ++count;
      dst += (r.size + 7) & ~Address(7);
    }
    return 0;
  }

  Bytes tail(Address start, DynamicTag tag) const {
    if (!owned)
      return image.file_backed_tail(start);
    for (unsigned i = 0; i < count; ++i)
      if (saved[i].start == start && saved[i].tag == tag)
        return saved[i].data;
    return {};
  }

  Bytes bytes(Address start, Address size) const {
    if (!owned)
      return image.file_backed_bytes(start, size);
    if (!size)
      return {};
    for (unsigned i = 0; i < count; ++i)
      if (saved[i].start == start && saved[i].data.size() == size)
        return saved[i].data;
    return {};
  }
};

// Keep construction beside clear so redundant member initialization cannot
// become an external memset when this view is embedded in an allocated node.
DynamicInfo::DynamicInfo() { clear(); }

static Address integer(const unsigned char *p, unsigned width, bool big) {
  if (width == 2)
    return read_elf_integer<Elf64_Half>(p, big);
  if (width == 4)
    return read_elf_integer<Elf64_Word>(p, big);
  return read_elf_integer<Address>(p, big);
}

// Keep the byte decoder out of the aligned native probe. Combining the
// two paths can turn the single word load into eight separate byte loads.
static Address bloom_word(const unsigned char *p, bool big) {
  Address word;
  if (copy_native_record(p, big, word))
    return word;
  [[clang::noinline]] return read_elf_integer<Address>(p, big);
}

static unsigned slot(DynamicTag tag) { return static_cast<unsigned>(tag); }

static bool overlaps(Address destination, Address start, Address size) {
  return size && (destination <= start ? start - destination < 8
                                       : destination - start < size);
}

static bool tag_field(Address tag, DynamicTag &out) {
  switch (tag) {
#define FIELD(ELF, Field)                                                      \
  case ELF:                                                                    \
    out = DynamicTag::Field;                                                   \
    return true
    FIELD(DT_STRTAB, Strtab);
    FIELD(DT_STRSZ, Strsz);
    FIELD(DT_SYMTAB, Symtab);
    FIELD(DT_SYMENT, Syment);
    FIELD(DT_HASH, Hash);
    FIELD(DT_GNU_HASH, GnuHash);
    FIELD(DT_SONAME, Soname);
    FIELD(DT_RPATH, Rpath);
    FIELD(DT_RUNPATH, Runpath);
    FIELD(DT_JMPREL, Jmprel);
    FIELD(DT_PLTRELSZ, Pltrelsz);
    FIELD(DT_PLTREL, Pltrel);
    FIELD(DT_PLTGOT, Pltgot);
    FIELD(DT_RELA, Rela);
    FIELD(DT_RELASZ, Relasz);
    FIELD(DT_RELAENT, Relaent);
    FIELD(DT_RELACOUNT, Relacount);
    FIELD(DT_INIT, Init);
    FIELD(DT_FINI, Fini);
    FIELD(DT_INIT_ARRAY, InitArray);
    FIELD(DT_INIT_ARRAYSZ, InitArraySize);
    FIELD(DT_FINI_ARRAY, FiniArray);
    FIELD(DT_FINI_ARRAYSZ, FiniArraySize);
    FIELD(DT_PREINIT_ARRAY, PreinitArray);
    FIELD(DT_PREINIT_ARRAYSZ, PreinitArraySize);
    FIELD(DT_FLAGS, Flags);
    FIELD(DT_FLAGS_1, Flags1);
    FIELD(DT_BIND_NOW, BindNow);
    FIELD(DT_SYMBOLIC, Symbolic);
    FIELD(DT_DEBUG, Debug);
    FIELD(DT_CHECKSUM, Checksum);
    FIELD(DT_VERSYM, Versym);
    FIELD(DT_VERDEF, Verdef);
    FIELD(DT_VERDEFNUM, Verdefnum);
    FIELD(DT_VERNEED, Verneed);
    FIELD(DT_VERNEEDNUM, Verneednum);
#undef FIELD
  default:
    return false;
  }
}

void DynamicInfo::clear() {
  // All supported targets use all-zero null pointers. Keep the complete reset
  // inline: adjacent span resets otherwise combine into a libc memset call.
  static_assert(__is_trivially_copyable(DynamicInfo));
  __builtin_memset_inline(this, 0, sizeof(*this));
  big = true;
}

bool DynamicInfo::read_string(Address offset, Bytes &out) const {
  out = {};
  if (offset >= strings.size())
    return false;
  Address end = offset;
  while (end < strings.size() && strings[end])
    ++end;
  if (end == strings.size())
    return false;
  out = strings.subspan(offset, end - offset);
  return true;
}

bool DynamicInfo::read_symbol(Address index, Elf64_Sym &out) const {
  if (index >= symbols.size() / 24)
    return false;
  const auto *p = symbols.data() + index * 24;
  static_assert(sizeof(out) == 24);
  if (copy_native_record(p, big, out))
    return true;
  out.st_name = static_cast<Elf64_Word>(integer(p, 4, big));
  out.st_info = p[4];
  out.st_other = p[5];
  out.st_shndx = static_cast<Elf64_Half>(integer(p + 6, 2, big));
  out.st_value = integer(p + 8, 8, big);
  out.st_size = integer(p + 16, 8, big);
  return true;
}

static bool read_record(Bytes relas, bool big, Address index,
                        DynamicRelocation &out) {
  if (index >= relas.size() / 24)
    return false;
  const auto *p = relas.data() + index * 24;
  static_assert(sizeof(out) == 24);
  if (copy_native_record(p, big, out))
    return true;
  out.offset = integer(p, 8, big);
  out.info = integer(p + 8, 8, big);
  out.addend = integer(p + 16, 8, big);
  return true;
}

bool DynamicInfo::read_relocation(Address index, DynamicRelocation &out) const {
  return read_record(relas, big, index, out);
}

bool DynamicInfo::jump(Address i, DynamicRelocation &out) const {
  return valid && read_record(jumps, big, i, out);
}

bool DynamicInfo::debug_entry_offset(Address &offset) const {
  if (!has(DynamicTag::Debug))
    return false;
  for (Address i = 0; i < dynamic.size(); i += 16) {
    if (integer(dynamic.data() + i, 8, big) == DT_DEBUG) {
      offset = i;
      return true;
    }
  }
  return false;
}

bool DynamicInfo::needed(Address index, Bytes &out) const {
  out = {};
  if (!valid || index >= needed_size)
    return false;
  for (Address i = 0; i < dynamic.size(); i += 16)
    if (integer(dynamic.data() + i, 8, big) == DT_NEEDED && index-- == 0)
      return read_string(integer(dynamic.data() + i + 8, 8, big), out);
  return false;
}

Bytes DynamicInfo::lifecycle_array(DynamicTag tag) const {
  if (!valid)
    return {};
  switch (tag) {
  case DynamicTag::InitArray:
    return arrays[0];
  case DynamicTag::FiniArray:
    return arrays[1];
  case DynamicTag::PreinitArray:
    return arrays[2];
  default:
    return {};
  }
}

static Elf64_Word hash_byte(Elf64_Word hash, unsigned char c, bool gnu) {
  if (gnu)
    return hash * 33 + c;
  hash = (hash << 4) + c;
  Elf64_Word high = hash & 0xf0000000;
  return (hash ^ (high >> 24)) & ~high;
}

static Elf64_Word name_hash(Bytes name, bool gnu) {
  Elf64_Word hash = gnu ? 5381 : 0;
  for (unsigned char c : name)
    hash = hash_byte(hash, c, gnu);
  return hash;
}

// Validation needs the hash and the string bound, but not a view of the name.
template <bool Gnu>
static bool hash_table_name(Bytes strings, Address offset, Elf64_Word &out) {
  if (offset >= strings.size())
    return false;
  Elf64_Word hash = Gnu ? 5381 : 0;
  for (const unsigned char *p = strings.data() + offset; p != strings.end();
       ++p) {
    unsigned char c = *p;
    if (!c) {
      out = hash;
      return true;
    }
    hash = hash_byte(hash, c, Gnu);
  }
  return false;
}

Elf64_Word DynamicInfo::SymbolName::hash(bool use_gnu) {
  Address &value = hashes[use_gnu];
  if (value == ~Address(0))
    value = name_hash(bytes, use_gnu);
  return static_cast<Elf64_Word>(value);
}

static bool lookup_definition(unsigned char info, unsigned char visibility,
                              bool defined) {
  return (info >> 4) != STB_LOCAL && defined &&
         (visibility == STV_DEFAULT || visibility == STV_PROTECTED);
}

static bool lookup_definition(const Elf64_Sym &symbol) {
  return lookup_definition(symbol.st_info, symbol.st_other,
                           symbol.st_shndx != SHN_UNDEF);
}

static bool equal(Bytes a, Bytes b) {
  if (a.size() != b.size())
    return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (a[i] != b[i])
      return false;
  return true;
}

bool DynamicInfo::find_definition(Bytes name, Address &out,
                                  Bytes version) const {
  SymbolName lookup{name};
  return find_definition(lookup, out, version);
}

bool DynamicInfo::find_definition(SymbolName &name, Address &out,
                                  Bytes version) const {
  out = 0;
  return valid && find_definition_impl(name, out, version);
}

bool DynamicInfo::find_definition_impl(SymbolName &lookup, Address &out,
                                       Bytes version,
                                       Address local_version) const {
  Bytes name = lookup.bytes;
  if (name.empty())
    return false;
  auto matches = [&](Address index) {
    Elf64_Sym symbol;
    Bytes candidate;
    if (!read_symbol(index, symbol) || !lookup_definition(symbol) ||
        !read_string(symbol.st_name, candidate) ||
        candidate.size() != name.size())
      return false;
    for (size_t i = 0; i < name.size(); ++i)
      if (candidate[i] != name[i])
        return false;
    Address vi = versym.empty() ? VER_NDX_GLOBAL
                                : integer(versym.data() + index * 2, 2, big);
    Address version_index = vi & 0x7fff;
    if (version_index == VER_NDX_LOCAL)
      return false;
    if (local_version) {
      if (version_index != local_version)
        return false;
    } else if (version.empty()) {
      if (vi & 0x8000)
        return false;
    } else {
      Bytes offered;
      if (version_index <= VER_NDX_GLOBAL ||
          !version_name(version_index, true, offered) ||
          !equal(version, offered))
        return false;
    }
    out = index;
    return true;
  };
  if (!gnu.empty()) {
    Address buckets = gnu_layout.buckets;
    Address start = gnu_layout.first_symbol;
    Address bloom_mask = gnu_layout.bloom_mask;
    Address shift = gnu_layout.bloom_shift;
    Elf64_Word hash = lookup.hash(true);
    Address bloom =
        bloom_word(gnu.data() + 16 + ((hash / 64) & bloom_mask) * 8, big);
    Address mask =
        (Address(1) << (hash % 64)) | (Address(1) << ((hash >> shift) % 64));
    if ((bloom & mask) != mask)
      return false;
    Address table = 16 + (bloom_mask + 1) * 8;
    Address index = integer(gnu.data() + table + (hash % buckets) * 4, 4, big);
    if (index < start)
      return false;
    for (; index < symbols.size() / 24; ++index) {
      Address chain = integer(
          gnu.data() + table + buckets * 4 + (index - start) * 4, 4, big);
      if ((chain | 1) == (Address(hash) | 1) && matches(index))
        return true;
      if (chain & 1)
        break;
    }
    return false;
  }
  Address buckets = integer(sysv.data(), 4, big);
  Address index =
      integer(sysv.data() + 8 + (lookup.hash(false) % buckets) * 4, 4, big);
  for (Address steps = 0; index && steps < symbols.size() / 24; ++steps) {
    if (matches(index))
      return true;
    index = integer(sysv.data() + 8 + (buckets + index) * 4, 4, big);
  }
  return false;
}

DynamicError DynamicInfo::validate_hashes(const OwnedMetadataInput &input) {
  auto has = [this](DynamicTag t) { return seen & (Address(1) << slot(t)); };
  auto word = [this](Bytes b, Address index) {
    return integer(b.data() + index * 4, 4, big);
  };
  Address symbol_limit = symbols.size() / 24, count = 0;
  auto symbol_at = [this](Address index) { return symbols.data() + index * 24; };
  auto defined = [](const unsigned char *symbol) {
    // SHN_UNDEF is zero in either byte order.
    return lookup_definition(symbol[4], symbol[5], symbol[6] || symbol[7]);
  };
  if (has(DynamicTag::Hash)) {
    sysv = input.tail(values[slot(DynamicTag::Hash)], DynamicTag::Hash);
    if (sysv.size() < 8)
      return DynamicError::Hash;
    Address buckets = word(sysv, 0);
    count = word(sysv, 1);
    if (!buckets || !count || count > symbol_limit ||
        2 + buckets + count > sysv.size() / 4)
      return DynamicError::Hash;
    sysv = sysv.first((2 + buckets + count) * 4);
    Address links = 0, reachable_links = 0;
    for (Address i = 0; i < buckets + count; ++i) {
      Address next = word(sysv, i + 2);
      if (next >= count)
        return DynamicError::Hash;
      if (i >= buckets && next)
        ++links;
    }
    if (word(sysv, 2 + buckets) != 0)
      return DynamicError::Hash;
    Address definitions = 0, reachable = 0;
    for (Address i = 1; i < count; ++i)
      definitions += defined(symbol_at(i));
    for (Address b = 0; b < buckets; ++b) {
      Address index = word(sysv, 2 + b), steps = 0;
      while (index) {
        if (++steps >= count || index >= count)
          return DynamicError::Hash;
        const auto *symbol = symbol_at(index);
        Elf64_Word hash;
        if (!hash_table_name<false>(
                strings, read_elf_integer<Elf64_Word>(symbol, big), hash) ||
            hash % buckets != b)
          return DynamicError::Hash;
        reachable += defined(symbol);
        index = word(sysv, 2 + buckets + index);
        if (index)
          ++reachable_links;
      }
    }
    // A symbol has exactly one hash bucket. Cycles were rejected above, so
    // matching the count also proves no externally visible definition is lost.
    if (reachable != definitions || reachable_links != links)
      return DynamicError::Hash;
  }
  if (has(DynamicTag::GnuHash)) {
    gnu = input.tail(values[slot(DynamicTag::GnuHash)], DynamicTag::GnuHash);
    if (gnu.size() < 16)
      return DynamicError::Hash;
    Address buckets = word(gnu, 0), start = word(gnu, 1);
    Address blooms = word(gnu, 2), shift = word(gnu, 3);
    Address bucket_at = 4 + blooms * 2, chain_at = bucket_at + buckets;
    if (!buckets || !blooms || (blooms & (blooms - 1)) || shift >= 32 ||
        !start || start > symbol_limit || (count && start > count) ||
        chain_at > gnu.size() / 4)
      return DynamicError::Hash;
    Address end = start, visited = 0;
    for (Address i = 1; i < start; ++i)
      if (defined(symbol_at(i)))
        return DynamicError::Hash;
    // GNU chains are contiguous per bucket. Bound every step by both mapped
    // chain bytes and symbol storage; never infer a count from section headers.
    for (Address b = 0; b < buckets; ++b) {
      Address index = word(gnu, bucket_at + b);
      if (!index)
        continue;
      if (index < start)
        return DynamicError::Hash;
      for (;;) {
        if (index >= symbol_limit || (count && index >= count) ||
            index - start >= gnu.size() / 4 - chain_at)
          return DynamicError::Hash;
        Elf64_Word hash;
        if (!hash_table_name<true>(
                strings, read_elf_integer<Elf64_Word>(symbol_at(index), big),
                hash))
          return DynamicError::Hash;
        Address chain = word(gnu, chain_at + index - start);
        Address bloom =
            bloom_word(gnu.data() + 16 + ((hash / 64) & (blooms - 1)) * 8, big);
        Address mask = (Address(1) << (hash % 64)) |
                       (Address(1) << ((hash >> shift) % 64));
        if ((chain | 1) != (Address(hash) | 1) || hash % buckets != b ||
            (bloom & mask) != mask)
          return DynamicError::Hash;
        ++visited;
        if (++index > end)
          end = index;
        if (chain & 1)
          break;
      }
    }
    if ((count && end != count) || visited != end - start)
      return DynamicError::Hash;
    count = end;
    gnu = gnu.first((chain_at + count - start) * 4);
    gnu_layout = {static_cast<Elf64_Word>(buckets),
                  static_cast<Elf64_Word>(start),
                  static_cast<Elf64_Word>(blooms - 1),
                  static_cast<Elf64_Word>(shift)};
  }
  if (!count)
    return DynamicError::Hash;
  symbols = symbols.first(count * 24);
  return DynamicError::None;
}

bool DynamicInfo::version_name(Address index, bool definition,
                               Bytes &out) const {
  out = {};
  Bytes table = definition ? verdef : verneed;
  Address count =
      values[slot(definition ? DynamicTag::Verdefnum : DynamicTag::Verneednum)];
  Address at = 0;
  for (Address i = 0; i < count; ++i) {
    const auto *p = table.data() + at;
    if (definition) {
      if (integer(p + 4, 2, big) == index) {
        Address aux = at + integer(p + 12, 4, big);
        return read_string(integer(table.data() + aux, 4, big), out);
      }
      at += integer(p + 16, 4, big);
    } else {
      Address aux = at + integer(p + 8, 4, big);
      for (Address j = 0; j < integer(p + 2, 2, big); ++j) {
        const auto *a = table.data() + aux;
        if ((integer(a + 6, 2, big) & 0x7fff) == index)
          return read_string(integer(a + 8, 4, big), out);
        aux += integer(a + 12, 4, big);
      }
      at += integer(p + 12, 4, big);
    }
  }
  return false;
}

bool DynamicInfo::symbol_version(Address index, Bytes &name) const {
  Elf64_Sym symbol;
  if (!valid || !read_symbol(index, symbol)) {
    name = {};
    return false;
  }
  return symbol_version(index, symbol, name);
}

bool DynamicInfo::symbol_version(Address index, const Elf64_Sym &symbol,
                                Bytes &name) const {
  name = {};
  if (versym.empty())
    return true;
  Address vi = integer(versym.data() + index * 2, 2, big) & 0x7fff;
  return vi <= VER_NDX_GLOBAL ||
         version_name(vi, symbol.st_shndx != SHN_UNDEF, name);
}

bool DynamicInfo::symbol_is_local(Address index) const {
  return valid && index < symbol_count() && !versym.empty() &&
         (integer(versym.data() + index * 2, 2, big) & 0x7fff) == VER_NDX_LOCAL;
}

bool DynamicInfo::defines_version(Bytes name) const {
  if (!valid)
    return false;
  Address at = 0;
  for (Address i = 0; i < value(DynamicTag::Verdefnum); ++i) {
    const auto *p = verdef.data() + at;
    Bytes candidate;
    Address aux = at + integer(p + 12, 4, big);
    if (integer(p + 4, 2, big) > VER_NDX_GLOBAL &&
        read_string(integer(verdef.data() + aux, 4, big), candidate) &&
        equal(name, candidate))
      return true;
    at += integer(p + 16, 4, big);
  }
  return false;
}

bool DynamicInfo::accepts_dependency(Bytes needed,
                                     const DynamicInfo &provider) const {
  if (!valid || !provider.valid)
    return false;
  Address at = 0;
  for (Address i = 0; i < value(DynamicTag::Verneednum); ++i) {
    const auto *p = verneed.data() + at;
    Bytes file;
    read_string(integer(p + 4, 4, big), file);
    if (equal(file, needed)) {
      Address aux = at + integer(p + 8, 4, big);
      for (Address j = 0; j < integer(p + 2, 2, big); ++j) {
        const auto *a = verneed.data() + aux;
        Bytes name;
        read_string(integer(a + 8, 4, big), name);
        if (!(integer(a + 4, 2, big) & VER_FLG_WEAK) &&
            !provider.defines_version(name))
          return false;
        aux += integer(a + 12, 4, big);
      }
    }
    at += integer(p + 12, 4, big);
  }
  return true;
}

DynamicError DynamicInfo::validate_versions(const OwnedMetadataInput &input) {
  auto has = [this](DynamicTag t) {
    return (seen & (Address(1) << slot(t))) != 0;
  };
  auto val = [this](DynamicTag t) { return values[slot(t)]; };
  if (has(DynamicTag::Verdef) != has(DynamicTag::Verdefnum) ||
      has(DynamicTag::Verneed) != has(DynamicTag::Verneednum) ||
      ((has(DynamicTag::Verdef) || has(DynamicTag::Verneed)) &&
       !has(DynamicTag::Versym)))
    return DynamicError::Version;
  if (!has(DynamicTag::Versym))
    return DynamicError::None;
  versym = input.bytes(val(DynamicTag::Versym), symbols.size() / 24 * 2);
  if (val(DynamicTag::Versym) % 2 || versym.size() != symbols.size() / 24 * 2)
    return DynamicError::Version;
  // ELF version indices are 15 bits. These bounded bitsets reject ambiguous
  // indices without allocation, even during bootstrap of an untrusted image.
  Address definitions[512], requirements[512];
  __builtin_memset_inline(definitions, 0, sizeof(definitions));
  __builtin_memset_inline(requirements, 0, sizeof(requirements));
  const bool kinds[] = {true, false};
  for (bool def : kinds) {
    DynamicTag tag = def ? DynamicTag::Verdef : DynamicTag::Verneed;
    DynamicTag num = def ? DynamicTag::Verdefnum : DynamicTag::Verneednum;
    if (!has(tag))
      continue;
    Address count = val(num);
    Bytes &table = def ? verdef : verneed;
    table = input.tail(val(tag), tag);
    Address header = def ? 20 : 16, aux_size = def ? 8 : 16;
    if (!count || count > 32767 || val(tag) % 4 ||
        count > table.size() / header)
      return DynamicError::Version;
    Address at = 0, used = 0;
    // Headers and auxiliary records need not be interleaved. In particular,
    // lld places all Verneed headers before their Vernaux lists. Compare actual
    // records against previously checked lists, not their enclosing ranges.
    auto disjoint_from_prior = [&](Address start, Address size,
                                   Address prior_count) {
      auto overlaps = [&](Address other, Address length) {
        return start < other + length && other < start + size;
      };
      Address prior = 0;
      for (Address k = 0; k < prior_count; ++k) {
        const auto *p = table.data() + prior;
        if (overlaps(prior, header))
          return false;
        Address aux = prior + integer(p + (def ? 12 : 8), 4, big);
        for (Address j = 0; j < integer(p + (def ? 6 : 2), 2, big); ++j) {
          if (overlaps(aux, aux_size))
            return false;
          aux += integer(table.data() + aux + (def ? 4 : 12), 4, big);
        }
        prior += integer(p + (def ? 16 : 12), 4, big);
      }
      return true;
    };
    for (Address i = 0; i < count; ++i) {
      if (at > table.size() || table.size() - at < header ||
          !disjoint_from_prior(at, header, i))
        return DynamicError::Version;
      const auto *p = table.data() + at;
      Address aux_count = integer(p + (def ? 6 : 2), 2, big);
      Address offset = integer(p + (def ? 12 : 8), 4, big);
      Address next = integer(p + (def ? 16 : 12), 4, big);
      if (integer(p, 2, big) != 1 || !aux_count || offset < header ||
          offset % 4 || offset > table.size() - at ||
          aux_count > (table.size() - at - offset) / aux_size)
        return DynamicError::Version;
      Address aux = at + offset;
      Address index = def ? integer(p + 4, 2, big) : 0;
      if (def) {
        Address flags = integer(p + 2, 2, big);
        if (!index || index > 0x7fff ||
            (flags & ~(VER_FLG_BASE | VER_FLG_WEAK)) ||
            ((flags & VER_FLG_BASE) != 0) != (index == VER_NDX_GLOBAL) ||
            ((definitions[index / 64] | requirements[index / 64]) &
             (Address(1) << (index % 64))))
          return DynamicError::Version;
        definitions[index / 64] |= Address(1) << (index % 64);
      } else {
        Bytes file;
        if (!read_string(integer(p + 4, 4, big), file) || file.empty())
          return DynamicError::Version;
        bool found = false;
        for (Address d = 0; d < dynamic.size(); d += 16) {
          Address entry_tag = integer(dynamic.data() + d, 8, big);
          if (entry_tag == DT_NULL)
            break;
          Bytes name;
          if (entry_tag == DT_NEEDED &&
              read_string(integer(dynamic.data() + d + 8, 8, big), name) &&
              equal(file, name))
            found = true;
        }
        if (!found)
          return DynamicError::Version;
      }
      for (Address j = 0; j < aux_count; ++j) {
        if (aux > table.size() || table.size() - aux < aux_size ||
            !disjoint_from_prior(aux, aux_size, i))
          return DynamicError::Version;
        const auto *a = table.data() + aux;
        Bytes name;
        if (!read_string(integer(a + (def ? 0 : 8), 4, big), name) ||
            name.empty())
          return DynamicError::Version;
        if ((!def || !j) &&
            name_hash(name, false) != integer(def ? p + 8 : a, 4, big))
          return DynamicError::Version;
        if (!def) {
          index = integer(a + 6, 2, big) & 0x7fff;
          if (index <= VER_NDX_GLOBAL ||
              (integer(a + 4, 2, big) & ~Address(VER_FLG_WEAK)) ||
              ((definitions[index / 64] | requirements[index / 64]) &
               (Address(1) << (index % 64))))
            return DynamicError::Version;
          requirements[index / 64] |= Address(1) << (index % 64);
        }
        if (aux + aux_size > used)
          used = aux + aux_size;
        Address advance = integer(a + (def ? 4 : 12), 4, big);
        if (j + 1 == aux_count) {
          if (advance)
            return DynamicError::Version;
        } else {
          if (advance < aux_size || advance % 4 || advance > table.size() - aux)
            return DynamicError::Version;
          aux += advance;
        }
      }
      if (i + 1 == count) {
        if (next)
          return DynamicError::Version;
      } else {
        if (next < header || next % 4 || next > table.size() - at)
          return DynamicError::Version;
        at += next;
      }
    }
    table = table.first(used);
  }
  Address def_at = 0;
  for (Address i = 0; i < val(DynamicTag::Verdefnum); ++i) {
    const auto *p = verdef.data() + def_at;
    Address aux = def_at + integer(p + 12, 4, big);
    Bytes own_name;
    read_string(integer(verdef.data() + aux, 4, big), own_name);
    for (Address j = 0; j < integer(p + 6, 2, big); ++j) {
      const auto *a = verdef.data() + aux;
      Bytes name;
      read_string(integer(a, 4, big), name);
      Address other = 0, matches = 0;
      for (Address k = 0; k < val(DynamicTag::Verdefnum); ++k) {
        const auto *q = verdef.data() + other;
        Address name_at = other + integer(q + 12, 4, big);
        Bytes candidate;
        read_string(integer(verdef.data() + name_at, 4, big), candidate);
        matches += equal(name, candidate);
        other += integer(q + 16, 4, big);
      }
      // A definition name is unique; parent records refer to another node.
      // They never substitute for an exact requested symbol version.
      if (matches != 1 || (j && equal(own_name, name)))
        return DynamicError::Version;
      aux += integer(a + 4, 4, big);
    }
    def_at += integer(p + 16, 4, big);
  }
  for (Address i = 0; i < versym.size() / 2; ++i) {
    Address raw = integer(versym.data() + i * 2, 2, big);
    Address index = raw & 0x7fff;
    if ((!i && raw) || (index <= VER_NDX_GLOBAL && (raw & 0x8000)))
      return DynamicError::Version;
    if (index <= VER_NDX_GLOBAL)
      continue;
    Elf64_Sym symbol;
    read_symbol(i, symbol);
    auto *set = symbol.st_shndx == SHN_UNDEF ? requirements : definitions;
    if (!(set[index / 64] & (Address(1) << (index % 64))))
      return DynamicError::Version;
  }
  if (!gnu.empty()) {
    // validate_hashes proved that every visible definition occurs in its
    // GNU bucket, and that each bucket occupies one contiguous chain. Equal
    // names must have the same chain hash (excluding the end marker). Check
    // only earlier candidates in that chain instead of hashing and looking
    // up each definition again for both exact and default versions.
    Address first = gnu_layout.first_symbol, count = symbols.size() / 24;
    const auto *chains = gnu.data() + gnu.size() - (count - first) * 4;
    auto chain = [&](Address i) {
      return read_elf_integer<Elf64_Word>(chains + (i - first) * 4, big);
    };
    for (Address i = first; i < count; ++i) {
      Address raw = integer(versym.data() + i * 2, 2, big);
      Elf64_Sym symbol;
      read_symbol(i, symbol);
      if (!(raw & 0x7fff) || !lookup_definition(symbol))
        continue;
      if (symbol.st_name >= strings.size() || !strings[symbol.st_name])
        return DynamicError::Version;
      Elf64_Word hash = chain(i) & ~1U;
      for (Address j = i; j > first;) {
        Elf64_Word prior = chain(--j);
        if (prior & 1)
          break;
        if (prior != hash)
          continue;
        Address other = integer(versym.data() + j * 2, 2, big);
        // Distinct versions may share a name if at most one is default.
        bool same_version = (raw & 0x7fff) == (other & 0x7fff);
        bool both_default = !((raw | other) & 0x8000);
        if (!(other & 0x7fff) || (!same_version && !both_default))
          continue;
        Elf64_Sym candidate;
        read_symbol(j, candidate);
        if (!lookup_definition(candidate))
          continue;
        Bytes a, b;
        if (!read_string(symbol.st_name, a) ||
            !read_string(candidate.st_name, b) || equal(a, b))
          return DynamicError::Version;
      }
    }
    return DynamicError::None;
  }
  // SysV chains need not follow symbol order. Use the regular lookup.
  for (Address i = 1; i < versym.size() / 2; ++i) {
    Elf64_Sym symbol;
    read_symbol(i, symbol);
    Address raw = integer(versym.data() + i * 2, 2, big);
    Address index = raw & 0x7fff;
    if (!lookup_definition(symbol) || index == VER_NDX_LOCAL)
      continue;
    Bytes name;
    read_string(symbol.st_name, name);
    // Within this image the validated definition names and indexes are
    // unique. Cross-image lookups still have to compare version names.
    Address local_version = index > VER_NDX_GLOBAL ? index : 0;
    SymbolName lookup{name};
    Address found = 0;
    if (!find_definition_impl(lookup, found, {}, local_version) || found != i ||
        (index > VER_NDX_GLOBAL && !(raw & 0x8000) &&
         (!find_definition_impl(lookup, found, {}) || found != i)))
      return DynamicError::Version;
  }
  return DynamicError::None;
}

DynamicError DynamicInfo::parse(const ElfImage &image,
                                const OwnedMetadataInput &input,
                                RelocationScratch &scratch) {
  const auto *header = image.header();
  if (!header)
    return DynamicError::Image;
  big = header->e_ident[EI_DATA] == ELFDATA2MSB;
  Address dynamic_address = 0;
  for (unsigned i = 0; i < header->e_phnum; ++i) {
    Elf64_Phdr p;
    if (!image.program_header(i, p))
      return DynamicError::Image;
    if (p.p_type == PT_TLS)
      tls_required = true;
    if (p.p_type == PT_DYNAMIC) {
      dynamic = input.bytes(p.p_vaddr, p.p_filesz);
      dynamic_address = p.p_vaddr;
    }
  }
  bool terminated = false;
  bool main = image.role() == ImageRole::MainExecutable ||
              image.role() == ImageRole::MainPIE;
  for (Address i = 0; i < dynamic.size(); i += 16) {
    Address tag = integer(dynamic.data() + i, 8, big);
    Address value = integer(dynamic.data() + i + 8, 8, big);
    if (tag == DT_NULL) {
      terminated = true;
      break;
    }
    if (tag == DT_NEEDED) {
      ++needed_size;
      continue;
    }
    DynamicTag field;
    if (!tag_field(tag, field))
      return DynamicError::Unsupported;
    Address bit = Address(1) << slot(field);
    if (seen & bit)
      return DynamicError::Duplicate;
    seen |= bit;
    values[slot(field)] = value;
    if (field == DynamicTag::Debug) {
      Address ignored;
      // A resident main may already contain the loader's debugger record.
      // Never dereference that value; file inputs must still supply zero.
      if (!main || (value && !image.is_mapped()) ||
          !image.runtime_address(dynamic_address + i + 8, 8, PF_R | PF_W,
                                 ignored))
        return DynamicError::Unsupported;
    }
  }
  if (!terminated)
    return DynamicError::Table;
  auto has = [this](DynamicTag t) {
    return (seen & (Address(1) << slot(t))) != 0;
  };
  auto val = [this](DynamicTag t) { return values[slot(t)]; };
  tls_required |= (val(DynamicTag::Flags) & DF_STATIC_TLS) != 0;
  if ((val(DynamicTag::Flags) &
       ~Address(DF_BIND_NOW | DF_STATIC_TLS | DF_SYMBOLIC)) ||
      (val(DynamicTag::Flags1) &
       ~Address(DF_1_NOW | DF_1_PIE | DF_1_NODELETE)) ||
      ((val(DynamicTag::Flags1) & DF_1_PIE) &&
       image.role() != ImageRole::MainPIE))
    return DynamicError::Unsupported;
  if (!has(DynamicTag::Strtab) || !has(DynamicTag::Strsz) ||
      !has(DynamicTag::Symtab) || !has(DynamicTag::Syment) ||
      val(DynamicTag::Syment) != 24 || !val(DynamicTag::Strsz))
    return DynamicError::Table;
  strings = input.bytes(val(DynamicTag::Strtab), val(DynamicTag::Strsz));
  if (strings.size() != val(DynamicTag::Strsz) || strings.front() ||
      strings.back())
    return DynamicError::String;
  symbols = input.tail(val(DynamicTag::Symtab), DynamicTag::Symtab);
  for (Address i = 0; i < dynamic.size(); i += 16) {
    Address tag = integer(dynamic.data() + i, 8, big);
    if (tag == DT_NULL)
      break;
    if (tag == DT_NEEDED || tag == DT_SONAME || tag == DT_RPATH ||
        tag == DT_RUNPATH) {
      Bytes name;
      if (!read_string(integer(dynamic.data() + i + 8, 8, big), name) ||
          (tag == DT_NEEDED && name.empty()))
        return DynamicError::String;
    }
  }
  DynamicError error = validate_hashes(input);
  if (error != DynamicError::None)
    return error;
  error = validate_versions(input);
  if (error != DynamicError::None)
    return error;
  for (Address i = 0; i < symbols.size() / 24; ++i) {
    Elf64_Sym s;
    // The string table ends with NUL, so an in-range offset is terminated.
    if (!read_symbol(i, s) || s.st_name >= strings.size())
      return DynamicError::Symbol;
    unsigned bind = s.st_info >> 4, type = s.st_info & 15;
    tls_required |= type == STT_TLS;
    if (bind > STB_WEAK || type > STT_TLS || type == STT_COMMON ||
        (type >= STT_SECTION && type != STT_TLS && bind != STB_LOCAL) ||
        s.st_other > STV_PROTECTED ||
        (s.st_shndx >= SHN_LORESERVE && s.st_shndx != SHN_ABS))
      return DynamicError::Unsupported;
    if (!i) {
      if (s.st_name || s.st_info || s.st_other || s.st_shndx || s.st_value ||
          s.st_size)
        return DynamicError::Symbol;
    } else if (s.st_shndx == SHN_UNDEF) {
      if (bind == STB_LOCAL || s.st_value)
        return DynamicError::Symbol;
    } else if (type == STT_TLS) {
      const auto *tls = image.tls_header();
      if (!tls || s.st_shndx == SHN_ABS || s.st_value > tls->p_memsz ||
          s.st_size > tls->p_memsz - s.st_value)
        return DynamicError::Symbol;
    } else if (s.st_shndx != SHN_ABS) {
      Address ignored;
      bool covered =
          image.runtime_address(s.st_value, s.st_size ? s.st_size : 1,
                                type == STT_FUNC ? PF_R | PF_X : PF_R, ignored);
      // Zero-sized data/boundary symbols may denote a LOAD's end, without
      // promising that one byte can be dereferenced at that address.
      if (!covered && !s.st_size && type != STT_FUNC) {
        for (unsigned j = 0; j < header->e_phnum; ++j) {
          Elf64_Phdr p;
          if (image.program_header(j, p) && p.p_type == PT_LOAD && p.p_memsz &&
              s.st_value >= p.p_vaddr && s.st_value - p.p_vaddr == p.p_memsz &&
              image.runtime_address(s.st_value, 0, PF_R, ignored))
            covered = true;
        }
      }
      if (!covered || (type == STT_FUNC && !is_aligned_entry(s.st_value)))
        return DynamicError::Symbol;
    }
  }
  if (tls_required && image.role() == ImageRole::Interpreter)
    return DynamicError::Unsupported;
  bool any_rela = has(DynamicTag::Rela) || has(DynamicTag::Relasz) ||
                  has(DynamicTag::Relaent);
  if (any_rela) {
    Address size = val(DynamicTag::Relasz);
    if (!has(DynamicTag::Rela) || !has(DynamicTag::Relasz) ||
        !has(DynamicTag::Relaent) || val(DynamicTag::Relaent) != 24 ||
        size % 24)
      return DynamicError::Relocation;
    relas = input.bytes(val(DynamicTag::Rela), size);
    if (relas.size() != size)
      return DynamicError::Relocation;
  }
  if ((!any_rela && has(DynamicTag::Relacount)) ||
      val(DynamicTag::Relacount) > relas.size() / 24)
    return DynamicError::Relocation;
  struct MetadataRange {
    Address start, size;
  };
  const MetadataRange protected_ranges[] = {
      {image.header_address(), 64},
      {image.table_address(), Address(header->e_phnum) * 56},
      {dynamic_address, dynamic.size()},
      {val(DynamicTag::Strtab), strings.size()},
      {val(DynamicTag::Symtab), symbols.size()},
      {val(DynamicTag::Hash), sysv.size()},
      {val(DynamicTag::GnuHash), gnu.size()},
      {val(DynamicTag::Versym), versym.size()},
      {val(DynamicTag::Verdef), verdef.size()},
      {val(DynamicTag::Verneed), verneed.size()},
      {val(DynamicTag::Rela), relas.size()},
  };
  Address table = val(DynamicTag::Jmprel), slots = val(DynamicTag::Pltgot);
  Address jump_size = val(DynamicTag::Pltrelsz);
  Address slot_bytes = ((jump_size / 24) * 8 + 8191) & ~Address(8191);
  if (has(DynamicTag::Jmprel) || has(DynamicTag::Pltrelsz) ||
      has(DynamicTag::Pltrel) || has(DynamicTag::Pltgot)) {
    if (image.role() == ImageRole::Interpreter || !has(DynamicTag::Jmprel) ||
        !has(DynamicTag::Pltgot) || val(DynamicTag::Pltrel) != DT_RELA ||
        !jump_size || jump_size % 24 || (table & 7) || (slots & 8191) ||
        jump_size > ~Address(0) - table || slot_bytes > ~Address(0) - slots)
      return DynamicError::Relocation;
    auto conflict = [&](Address start, Address length) {
      return length && ((start < slots + slot_bytes &&
                         (start >= slots || length > slots - start)) ||
                        (start < table + jump_size &&
                         (start >= table || length > table - start)));
    };
    for (auto range : protected_ranges)
      if (conflict(range.start, range.size))
        return DynamicError::Relocation;
    const DynamicTag lifecycle_tags[] = {
        DynamicTag::PreinitArray, DynamicTag::InitArray, DynamicTag::FiniArray};
    for (DynamicTag t : lifecycle_tags)
      if (conflict(val(t), values[slot(t) + 1]))
        return DynamicError::Relocation;
    // Runtime bootstrap, cancellation and unwind paths can execute before
    // adoption or while a loader session is already interrupted.
    if (has(DynamicTag::Soname)) {
      Bytes name;
      if (!read_string(val(DynamicTag::Soname), name))
        return DynamicError::String;
      auto named = [&](const auto &text) {
        return equal(name, {reinterpret_cast<const unsigned char *>(text),
                            sizeof(text) - 1});
      };
      eager_runtime = named("libc.so.1") || named("libunwind.so.1") ||
                      named("libc++abi.so.1") || named("libc++.so.1");
    }
    bool ro = false, rw = false;
    for (unsigned i = 0; i != header->e_phnum; ++i) {
      Elf64_Phdr p;
      if (!image.program_header(i, p))
        return DynamicError::Image;
      if ((p.p_type == PT_GNU_RELRO || p.p_type == PT_TLS) &&
          conflict(p.p_vaddr, p.p_memsz))
        return DynamicError::Relocation;
      if (p.p_type != PT_LOAD)
        continue;
      auto covers = [&](Address start, Address length) {
        return start >= p.p_vaddr && length <= p.p_filesz &&
               start - p.p_vaddr <= p.p_filesz - length;
      };
      ro |= p.p_flags == PF_R && covers(table, jump_size);
      rw |= p.p_flags == (PF_R | PF_W) && covers(slots, slot_bytes);
    }
    if (!ro || !rw)
      return DynamicError::Relocation;
    jumps = input.bytes(table, jump_size);
    Bytes initial = image.file_backed_bytes(slots, slot_bytes);
    if (jumps.size() != jump_size || initial.size() != slot_bytes)
      return DynamicError::Relocation;
    for (auto b : initial)
      if (b)
        return DynamicError::Relocation;
  }
  // Most relocations stay in a gap between metadata ranges. Remember the
  // inclusive interval of eight-byte destinations proven safe in this parse.
  Address gap_first = 1, gap_last = 0;
  Address writable_first = 1, writable_last = 0;
  const size_t relocation_count = relas.size() / 24;
  bool destinations_sorted = true;
  const size_t count = jumps.size() / 24;
  Address *destinations =
      scratch.reserve(count > relocation_count ? count : relocation_count);
  if (!destinations)
    return DynamicError::Resource;
  for (size_t i = 0; i < count; ++i) {
    DynamicRelocation r;
    Elf64_Sym sym;
    if (!read_record(jumps, big, i, r) || !is_jump_slot(r.info) || r.addend ||
        r.offset != slots + 8 * i || !(r.info >> 32) ||
        !read_symbol(r.info >> 32, sym) ||
        sym.st_info != ((STB_GLOBAL << 4) | STT_FUNC) ||
        sym.st_other != STV_DEFAULT || !sym.st_name || !strings[sym.st_name] ||
        sym.st_shndx == SHN_ABS ||
        (!versym.empty() &&
         (integer(versym.data() + (r.info >> 32) * 2, 2, big) & 0x7fff) ==
             VER_NDX_LOCAL))
      return DynamicError::Relocation;
    destinations[i] = (r.info >> 32) * 8;
  }
  if (count && !disjoint_destinations(destinations, count, false, {}, big))
    return DynamicError::Relocation;
  for (Address i = 0; i < relas.size() / 24; ++i) {
    DynamicRelocation r;
    if (!read_relocation(i, r) || !is_supported_dynamic_relocation(r.info))
      return DynamicError::Unsupported;
    if (overlaps(r.offset, slots, slot_bytes) ||
        (r.info >> 32) >= symbols.size() / 24 ||
        (i < val(DynamicTag::Relacount) && !is_relative_relocation(r.info)) ||
        ((r.offset < writable_first || r.offset > writable_last) &&
         !image.writable_relocation_range(r.offset, writable_first,
                                          writable_last)))
      return DynamicError::Relocation;
    bool tls_relocation = is_tls_relocation(r.info);
    tls_required |= tls_relocation;
    if (r.info >> 32) {
      Elf64_Sym symbol;
      (void)read_symbol(r.info >> 32, symbol);
      if (((symbol.st_info & 15) == STT_TLS) != tls_relocation)
        return DynamicError::Relocation;
    }
    if (tls_relocation) {
      if (r.offset % 8 || image.role() == ImageRole::Interpreter ||
          (!(r.info >> 32) && !image.tls_header()) ||
          (is_tls_module_relocation(r.info) && r.addend))
        return DynamicError::Relocation;
      const auto *tls = image.tls_header();
      if (tls && overlaps(r.offset, tls->p_vaddr, tls->p_filesz))
        return DynamicError::Relocation;
    }
    if (r.offset < gap_first || r.offset > gap_last) {
      gap_first = 0;
      gap_last = Address(-1) - 7;
      for (const auto &range : protected_ranges) {
        if (!range.size)
          continue;
        if (overlaps(r.offset, range.start, range.size))
          return DynamicError::Relocation;
        // Disjointness makes both arithmetic bounds representable. The
        // destination's complete eight-byte extent was checked above.
        if (range.start < r.offset) {
          const Address bound = range.start + range.size;
          if (bound > gap_first)
            gap_first = bound;
        } else {
          const Address bound = range.start - 8;
          if (bound < gap_last)
            gap_last = bound;
        }
      }
    }
    if (i && destinations[i - 1] > r.offset)
      destinations_sorted = false;
    destinations[i] = r.offset;
  }
  if (!disjoint_destinations(destinations, relocation_count,
                             destinations_sorted, relas, big))
    return DynamicError::Relocation;

  const DynamicTag addresses[] = {DynamicTag::InitArray, DynamicTag::FiniArray,
                                  DynamicTag::PreinitArray};
  for (unsigned i = 0; i < 3; ++i) {
    DynamicTag tag = addresses[i],
               size_tag = static_cast<DynamicTag>(slot(tag) + 1);
    Address size = val(size_tag);
    if (has(tag) != has(size_tag) || (has(tag) && i == 2 && !main) || size % 8)
      return DynamicError::Lifecycle;
    if (has(tag)) {
      arrays[i] = image.file_backed_bytes(val(tag), size);
      if (arrays[i].size() != size)
        return DynamicError::Lifecycle;
    }
  }
  const DynamicTag functions[] = {DynamicTag::Init, DynamicTag::Fini};
  for (DynamicTag t : functions) {
    Address ignored;
    if (has(t) && val(t) &&
        (!is_aligned_entry(val(t)) ||
         !image.runtime_address(val(t), 4, PF_R | PF_X, ignored)))
      return DynamicError::Lifecycle;
  }
  return DynamicError::None;
}

DynamicError DynamicInfo::open(const ElfImage &image, DynamicInfo &out) {
  out.clear();
  RelocationScratch scratch;
  DynamicError error = out.parse(image, OwnedMetadataInput(image), scratch);
  if (scratch.release())
    error = DynamicError::Resource;
  if (error == DynamicError::None) {
    out.valid = true;
    out.source = &image;
  } else
    out.clear();
  return error;
}

long DynamicInfo::open_owned(const ElfImage &image, void *owner,
                             Allocate allocate, DynamicInfo &out) {
  out.clear();
  if (!image.is_mapped())
    return -ENOEXEC;
  snapshot_ranges::Plan plan;
  // A layout outside the snapshot planner's scope keeps the checked borrowed
  // path and its pre-relocation recheck.
  const bool captured = snapshot_ranges::discover(image, plan);
  OwnedMetadataInput input(image, captured);
  if (captured) {
    long error = input.capture(plan, owner, allocate);
    if (error)
      return error;
  }
  RelocationScratch scratch;
  DynamicError parsed = out.parse(image, input, scratch);
  long cleanup = scratch.release();
  // A pending lookup may outlive the startup transaction.
  if (parsed != DynamicError::None || cleanup ||
      (!captured && !out.jumps.empty())) {
    out.clear();
    return scratch.error ? scratch.error : cleanup ? cleanup : -ENOEXEC;
  }
  out.valid = true;
  out.stable = captured;
  out.source = &image;
  return 0;
}

} // namespace loader
} // namespace LIBC_NAMESPACE_DECL
