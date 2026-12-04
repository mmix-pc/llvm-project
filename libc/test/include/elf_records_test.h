//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include <elf.h>

#ifdef __cplusplus
#define CHECK static_assert
#define ALIGNOF alignof
#define TYPEOF(x) decltype(x)
#else
#define CHECK _Static_assert
#define ALIGNOF _Alignof
#define TYPEOF(x) __typeof__(x)
#endif

#define OFFSET(type, member, value)                                            \
  CHECK(__builtin_offsetof(type, member) == value, #type "." #member)
#define PADDED_SIZE(type, bytes, scalar)                                       \
  CHECK(sizeof(type) == ((bytes + ALIGNOF(scalar) - 1) / ALIGNOF(scalar)) *    \
                            ALIGNOF(scalar),                                   \
        #type " size")

CHECK(sizeof(Elf32_Section) == 2, "section index width");
CHECK((Elf32_Section)-1 > 0, "unsigned section index");
CHECK(sizeof(Elf32_Relr) == 4, "RELR address-sized word");
CHECK((Elf32_Relr)-1 > 0, "unsigned RELR word");
CHECK(sizeof(Elf32_Sxword) == 8, "signed extended word width");
CHECK((Elf32_Sxword)-1 < 0, "signed extended word");
CHECK(sizeof(Elf32_Syminfo) == 4, "symbol information size");
OFFSET(Elf32_Syminfo, si_boundto, 0);
OFFSET(Elf32_Syminfo, si_flags, 2);
CHECK(sizeof(Elf32_Lib) == 20, "library record size");
OFFSET(Elf32_Lib, l_name, 0);
OFFSET(Elf32_Lib, l_time_stamp, 4);
OFFSET(Elf32_Lib, l_checksum, 8);
OFFSET(Elf32_Lib, l_version, 12);
OFFSET(Elf32_Lib, l_flags, 16);
OFFSET(Elf32_Move, m_value, 0);
OFFSET(Elf32_Move, m_info, 8);
OFFSET(Elf32_Move, m_poffset, 12);
OFFSET(Elf32_Move, m_repeat, 16);
OFFSET(Elf32_Move, m_stride, 18);
PADDED_SIZE(Elf32_Move, 20, Elf32_Xword);
CHECK(ELF32_M_SYM(ELF32_M_INFO((Elf32_Xword)0x12345, 0x1ff)) == 0x12345,
      "move symbol");
CHECK(ELF32_M_SIZE(ELF32_M_INFO((Elf32_Xword)0x12345, 0x1ff)) == 255,
      "move size truncation");

CHECK(sizeof(Elf64_Section) == 2, "section index width");
CHECK((Elf64_Section)-1 > 0, "unsigned section index");
CHECK(sizeof(Elf64_Relr) == 8, "RELR address-sized word");
CHECK((Elf64_Relr)-1 > 0, "unsigned RELR word");
CHECK(sizeof(Elf64_Sxword) == 8, "signed extended word width");
CHECK((Elf64_Sxword)-1 < 0, "signed extended word");
CHECK(sizeof(Elf64_Syminfo) == 4, "symbol information size");
OFFSET(Elf64_Syminfo, si_boundto, 0);
OFFSET(Elf64_Syminfo, si_flags, 2);
CHECK(sizeof(Elf64_Lib) == 20, "library record size");
OFFSET(Elf64_Lib, l_name, 0);
OFFSET(Elf64_Lib, l_time_stamp, 4);
OFFSET(Elf64_Lib, l_checksum, 8);
OFFSET(Elf64_Lib, l_version, 12);
OFFSET(Elf64_Lib, l_flags, 16);
OFFSET(Elf64_Move, m_value, 0);
OFFSET(Elf64_Move, m_info, 8);
OFFSET(Elf64_Move, m_poffset, 16);
OFFSET(Elf64_Move, m_repeat, 24);
OFFSET(Elf64_Move, m_stride, 26);
PADDED_SIZE(Elf64_Move, 28, Elf64_Xword);
CHECK(ELF64_M_SYM(ELF64_M_INFO((Elf64_Xword)0x12345, 0x1ff)) == 0x12345,
      "move symbol");
CHECK(ELF64_M_SIZE(ELF64_M_INFO((Elf64_Xword)0x12345, 0x1ff)) == 255,
      "move size truncation");

CHECK(ELF64_M_SYM(ELF64_M_INFO((Elf64_Xword)0x123456789abcULL, 8)) ==
          (Elf64_Xword)0x123456789abcULL,
      "64-bit move symbol is not truncated");
CHECK(SHT_RELR == 19 && DT_RELRSZ == 35 && DT_RELR == 36 && DT_RELRENT == 37,
      "RELR identifiers");
CHECK(SHT_NUM == 20 && DT_NUM == 38, "generic identifier bounds");
CHECK(SYMINFO_BT_SELF == 0xffff && SYMINFO_BT_PARENT == 0xfffe &&
          SYMINFO_BT_LOWRESERVE == 0xff00,
      "binding identifiers");
CHECK((SYMINFO_FLG_DIRECT | SYMINFO_FLG_PASSTHRU | SYMINFO_FLG_COPY |
       SYMINFO_FLG_LAZYLOAD) == 15,
      "symbol flags");
CHECK(SYMINFO_NONE == 0 && SYMINFO_CURRENT == 1 && SYMINFO_NUM == 2,
      "symbol information versions");
CHECK((LL_EXACT_MATCH | LL_IGNORE_INT_VER | LL_REQUIRE_MINOR | LL_EXPORTS |
       LL_DELAY_LOAD | LL_DELTA) == 63 &&
          LL_NONE == 0,
      "library flags");
CHECK(SHT_SUNW_move == 0x6ffffffa && SHT_SUNW_syminfo == 0x6ffffffc &&
          SHT_GNU_LIBLIST == 0x6ffffff7 && SHT_MIPS_LIBLIST == 0x70000000,
      "record section identifiers");
CHECK(DT_GNU_LIBLISTSZ == 0x6ffffdf7 && DT_MOVEENT == 0x6ffffdfa &&
          DT_MOVESZ == 0x6ffffdfb && DT_SYMINSZ == 0x6ffffdfe &&
          DT_SYMINENT == 0x6ffffdff,
      "record dynamic identifiers");

CHECK((TYPEOF(((Elf64_Rela *)0)->r_addend)) - 1 < 0,
      "signed relocation addend");

CHECK((TYPEOF(((Elf64_Dyn *)0)->d_tag)) - 1 < 0, "signed dynamic tag");

static int check_elf_records(void) {
  Elf64_Rela relocation = {0, 0, -7};
  if (relocation.r_addend >= 0)
    return 1;
  Elf64_Xword symbol = 9;
  unsigned size = 8;
  Elf64_Xword info = ELF64_M_INFO(symbol++, size++);
  if (symbol != 10 || size != 9 || ELF64_M_SYM(info) != 9 ||
      ELF64_M_SIZE(info) != 8)
    return 2;
  return 0;
}
