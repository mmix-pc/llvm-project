//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef TELNET_NO_NAMES
#define TELCMDS
#define TELOPTS
#define SLC_NAMES
#define AUTH_NAMES
#define ENCRYPT_NAMES
#endif
#include <arpa/telnet.h>
#include <netinet/in_systm.h>

#ifdef __cplusplus
#define CHECK static_assert
#else
#define CHECK _Static_assert
#endif
CHECK(sizeof(n_short) == 2 && sizeof(n_long) == 4 && sizeof(n_time) == 4,
      "network integer widths");
CHECK((n_short)-1 > 0 && (n_long)-1 > 0 && (n_time)-1 > 0,
      "network integers are unsigned");
CHECK(MODE_EDIT == 1 && MODE_TRAPSIG == 2 && MODE_ACK == 4 &&
          MODE_SOFT_TAB == 8 && MODE_LIT_ECHO == 16 && MODE_MASK == 31,
      "line mode bits");
CHECK(MODE_FLOW == 0x100 && MODE_ECHO == 0x200 && MODE_INBIN == 0x400 &&
          MODE_OUTBIN == 0x800 && MODE_FORCE == 0x1000,
      "local mode bits");
CHECK(LM_MODE == 1 && LM_FORWARDMASK == 2 && LM_SLC == 3, "line mode commands");
CHECK(LFLOW_OFF == 0 && LFLOW_ON == 1 && LFLOW_RESTART_ANY == 2 &&
          LFLOW_RESTART_XON == 3,
      "flow modes");
CHECK(SLC_NOSUPPORT == 0 && SLC_CANTCHANGE == 1 && SLC_VARIABLE == 2 &&
          SLC_DEFAULT == 3 && SLC_LEVELBITS == 3,
      "SLC levels");
CHECK(SLC_FUNC == 0 && SLC_FLAGS == 1 && SLC_VALUE == 2 && SLC_ACK == 128 &&
          SLC_FLUSHIN == 64 && SLC_FLUSHOUT == 32,
      "SLC record");
CHECK(AUTH_WHO_CLIENT == 0 && AUTH_WHO_SERVER == 1 && AUTH_WHO_MASK == 1 &&
          AUTH_HOW_ONE_WAY == 0 && AUTH_HOW_MUTUAL == 2 && AUTH_HOW_MASK == 2,
      "authentication flags");
CHECK(TELQUAL_IS == 0 && TELQUAL_SEND == 1 && TELQUAL_INFO == 2 &&
          TELQUAL_REPLY == 2 && TELQUAL_NAME == 3,
      "qualifiers");
CHECK(TELCMD_OK(xEOF) && TELCMD_OK(IAC) && !TELCMD_OK(xEOF - 1) &&
          !TELCMD_OK(IAC + 1) && !TELCMD_OK(-1),
      "command bounds");
CHECK(TELOPT_OK(0) && TELOPT_OK(39) && !TELOPT_OK(40) && !TELOPT_OK(-1) &&
          !TELOPT_OK(TELOPT_EXOPL),
      "option name bounds");
CHECK(SLC_NAME_OK(0) && SLC_NAME_OK(NSLC) && !SLC_NAME_OK(NSLC + 1) &&
          !SLC_NAME_OK(-1),
      "SLC name bounds");
CHECK(AUTHTYPE_NAME_OK(AUTHTYPE_MINK) && !AUTHTYPE_NAME_OK(AUTHTYPE_CNT) &&
          !AUTHTYPE_NAME_OK(-1) && !AUTHTYPE_NAME_OK(AUTHTYPE_TEST),
      "auth bounds");
CHECK(ENCRYPT_NAME_OK(ENCRYPT_DEC_KEYID) && !ENCRYPT_NAME_OK(ENCRYPT_CNT) &&
          !ENCRYPT_NAME_OK(-1),
      "encrypt bounds");
CHECK(ENCTYPE_NAME_OK(ENCTYPE_DES_OFB64) && !ENCTYPE_NAME_OK(ENCTYPE_CNT) &&
          !ENCTYPE_NAME_OK(-1),
      "cipher bounds");

static int same_telnet_name(const char *a, const char *b) {
  while (*a && *a == *b) {
    ++a;
    ++b;
  }
  return *a == *b;
}
static int check_telnet_headers(void) {
  const char *slc[] = {SLC_NAMELIST};
  const int functions[] = {SLC_SYNCH, SLC_BRK,   SLC_IP,   SLC_AO,    SLC_AYT,
                           SLC_EOR,   SLC_ABORT, SLC_EOF,  SLC_SUSP,  SLC_EC,
                           SLC_EL,    SLC_EW,    SLC_RP,   SLC_LNEXT, SLC_XON,
                           SLC_XOFF,  SLC_FORW1, SLC_FORW2};
  for (unsigned i = 0; i < NSLC; ++i)
    if (functions[i] != (int)i + 1)
      return 1;
  for (unsigned i = 0; i <= NSLC; ++i)
    if (!same_telnet_name(SLC_NAME(i), slc[i]))
      return 2;
  if (slc[NSLC + 1] || slc_names[NSLC + 1] || telcmds[20] || telopts[40] ||
      authtype_names[AUTHTYPE_CNT] || encrypt_names[ENCRYPT_CNT] ||
      enctype_names[ENCTYPE_CNT])
    return 3;
  if (!same_telnet_name(TELCMD(IAC), "IAC") ||
      !same_telnet_name(TELCMD(xEOF), "EOF") ||
      !same_telnet_name(TELOPT(TELOPT_LINEMODE), "LINEMODE") ||
      !same_telnet_name(TELOPT(TELOPT_NEW_ENVIRON), "NEW-ENVIRON") ||
      !same_telnet_name(AUTHTYPE_NAME(AUTHTYPE_KERBEROS_V5), "KERBEROS_V5") ||
      !same_telnet_name(ENCRYPT_NAME(ENCRYPT_REQSTART), "REQUEST-START") ||
      !same_telnet_name(ENCTYPE_NAME(ENCTYPE_DES_CFB64), "DES_CFB64"))
    return 4;
  struct {
    n_short short_value;
    n_long long_value;
    n_time time_value;
  } packet;
  packet.short_value = 0x1234;
  packet.long_value = 0x12345678;
  packet.time_value = 0x87654321;
  return packet.short_value != 0x1234 || packet.long_value != 0x12345678 ||
         packet.time_value != 0x87654321;
}
