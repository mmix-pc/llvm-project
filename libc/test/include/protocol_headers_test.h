//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef PROTOCOL_NO_FTP_NAMES
#define FTP_NAMES
#endif
#include <arpa/ftp.h>
#include <arpa/tftp.h>
#include <stdint.h>

#ifdef __cplusplus
#define CHECK static_assert
#define ALIGNOF alignof
#define TYPEOF(x) decltype(x)
#define SAME_TYPE(a, b) __is_same(a, b)
#else
#define CHECK _Static_assert
#define ALIGNOF _Alignof
#define TYPEOF(x) __typeof__(x)
#define SAME_TYPE(a, b) __builtin_types_compatible_p(a, b)
#endif
#define OFFSET(type, member, offset)                                           \
  CHECK(__builtin_offsetof(type, member) == offset, #type "." #member)

CHECK(SEGSIZE == 512 && RRQ == 1 && WRQ == 2 && DATA == 3 && ACK == 4 &&
          ERROR == 5,
      "TFTP packet constants");
CHECK(EUNDEF == 0 && ENOTFOUND == 1 && EACCESS == 2 && ENOSPACE == 3 &&
          EBADOP == 4 && EBADID == 5 && EEXISTS == 6 && ENOUSER == 7,
      "TFTP error constants");
CHECK(sizeof(struct tftphdr) == 5 && ALIGNOF(struct tftphdr) == 1,
      "TFTP historical packed object");
OFFSET(struct tftphdr, th_opcode, 0);
OFFSET(struct tftphdr, th_block, 2);
OFFSET(struct tftphdr, th_code, 2);
OFFSET(struct tftphdr, th_stuff, 2);
OFFSET(struct tftphdr, th_data, 4);
OFFSET(struct tftphdr, th_msg, 4);
CHECK(SAME_TYPE(TYPEOF(((struct tftphdr *)0)->th_opcode), short),
      "opcode type");
CHECK(SAME_TYPE(TYPEOF(((struct tftphdr *)0)->th_block), unsigned short),
      "block type");
CHECK(SAME_TYPE(TYPEOF(((struct tftphdr *)0)->th_code), short), "error type");
CHECK(PRELIM == 1 && COMPLETE == 2 && CONTINUE == 3 && TRANSIENT == 4,
      "FTP reply constants");
CHECK(TYPE_A == 1 && TYPE_E == 2 && TYPE_I == 3 && TYPE_L == 4, "FTP types");
CHECK(FORM_N == 1 && FORM_T == 2 && FORM_C == 3, "FTP forms");
CHECK(STRU_F == 1 && STRU_R == 2 && STRU_P == 3, "FTP structures");
CHECK(MODE_S == 1 && MODE_B == 2 && MODE_C == 3, "FTP modes");
CHECK((unsigned char)REC_ESC == 255 && REC_EOR == 1 && REC_EOF == 2,
      "FTP record tokens");
CHECK(BLK_EOR == 0x80 && BLK_EOF == 0x40 && BLK_ERRORS == 0x20 &&
          BLK_RESTART == 0x10 && BLK_BYTECOUNT == 2,
      "FTP blocks");
#ifndef PROTOCOL_NO_FTP_NAMES
CHECK(SAME_TYPE(TYPEOF(typenames), char *[5]), "FTP type table");
CHECK(SAME_TYPE(TYPEOF(formnames), char *[4]), "FTP form table");
CHECK(SAME_TYPE(TYPEOF(strunames), char *[4]), "FTP structure table");
CHECK(SAME_TYPE(TYPEOF(modenames), char *[4]), "FTP mode table");
static int same_name(const char *a, const char *b) {
  while (*a && *a == *b) {
    ++a;
    ++b;
  }
  return *a == *b;
}
#endif

static int check_protocol_headers(void) {
#ifndef PROTOCOL_NO_FTP_NAMES
  const char *expected_types[] = {"0", "ASCII", "EBCDIC", "Image", "Local"};
  const char *expected_forms[] = {"0", "Nonprint", "Telnet",
                                  "Carriage-control"};
  const char *expected_structures[] = {"0", "File", "Record", "Page"};
  const char *expected_modes[] = {"0", "Stream", "Block", "Compressed"};
  for (unsigned i = 0; i != 5; ++i)
    if (!same_name(typenames[i], expected_types[i]))
      return 1;
  for (unsigned i = 0; i != 4; ++i)
    if (!same_name(formnames[i], expected_forms[i]) ||
        !same_name(strunames[i], expected_structures[i]) ||
        !same_name(modenames[i], expected_modes[i]))
      return 2;
  char *saved = typenames[TYPE_I];
  typenames[TYPE_I] = typenames[TYPE_A];
  int changed = same_name(typenames[TYPE_I], "ASCII");
  typenames[TYPE_I] = saved;
  if (!changed)
    return 3;
#endif
  volatile struct __attribute__((__packed__, __aligned__(2))) {
    unsigned char before;
    struct tftphdr header;
    unsigned char after;
  } packet;
  if (((uintptr_t)&packet.header & 1) == 0)
    return 9;
  packet.before = 0xa5;
  packet.after = 0x5a;
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
  packet.header.th_opcode = DATA;
  packet.header.th_block = 0x1234;
#else
  packet.header.th_opcode = (short)__builtin_bswap16(DATA);
  packet.header.th_block = __builtin_bswap16(0x1234);
#endif
  const volatile unsigned char *wire =
      (const volatile unsigned char *)&packet.header;
  if (wire[0] != 0 || wire[1] != DATA || wire[2] != 0x12 || wire[3] != 0x34 ||
      packet.before != 0xa5 || packet.after != 0x5a)
    return 4;
  packet.header.th_code = -1;
  if (packet.header.th_code != -1)
    return 5;
  return 0;
}
