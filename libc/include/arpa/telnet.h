//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_ARPA_TELNET_H
#define LLVM_LIBC_ARPA_TELNET_H

#include "../__llvm-libc-common.h"

#define IAC 255
#define DONT 254
#define DO 253
#define WONT 252
#define WILL 251
#define SB 250
#define GA 249
#define EL 248
#define EC 247
#define AYT 246
#define AO 245
#define IP 244
#define BREAK 243
#define DM 242
#define NOP 241
#define SE 240
#define EOR 239
#define ABORT 238
#define SUSP 237
#define xEOF 236
#define SYNCH 242
#define TELOPT_BINARY 0
#define TELOPT_ECHO 1
#define TELOPT_RCP 2
#define TELOPT_SGA 3
#define TELOPT_NAMS 4
#define TELOPT_STATUS 5
#define TELOPT_TM 6
#define TELOPT_RCTE 7
#define TELOPT_NAOL 8
#define TELOPT_NAOP 9
#define TELOPT_NAOCRD 10
#define TELOPT_NAOHTS 11
#define TELOPT_NAOHTD 12
#define TELOPT_NAOFFD 13
#define TELOPT_NAOVTS 14
#define TELOPT_NAOVTD 15
#define TELOPT_NAOLFD 16
#define TELOPT_XASCII 17
#define TELOPT_LOGOUT 18
#define TELOPT_BM 19
#define TELOPT_DET 20
#define TELOPT_SUPDUP 21
#define TELOPT_SUPDUPOUTPUT 22
#define TELOPT_SNDLOC 23
#define TELOPT_TTYPE 24
#define TELOPT_EOR 25
#define TELOPT_TUID 26
#define TELOPT_OUTMRK 27
#define TELOPT_TTYLOC 28
#define TELOPT_3270REGIME 29
#define TELOPT_X3PAD 30
#define TELOPT_NAWS 31
#define TELOPT_TSPEED 32
#define TELOPT_LFLOW 33
#define TELOPT_LINEMODE 34
#define TELOPT_XDISPLOC 35
#define TELOPT_OLD_ENVIRON 36
#define TELOPT_AUTHENTICATION 37
#define TELOPT_ENCRYPT 38
#define TELOPT_NEW_ENVIRON 39
#define TELOPT_EXOPL 255
#define NTELOPTS 40
#define TELQUAL_IS 0
#define TELQUAL_SEND 1
#define TELQUAL_INFO 2
#define TELQUAL_NAME 3
#define NEW_ENV_VAR 0
#define NEW_ENV_VALUE 1
#define ENV_ESC 2
#define ENV_USERVAR 3
#define OLD_ENV_VAR 1
#define OLD_ENV_VALUE 0

// Subnegotiation and local terminal mode values.
#define TELQUAL_REPLY 2

#define LFLOW_OFF 0
#define LFLOW_ON 1
#define LFLOW_RESTART_ANY 2
#define LFLOW_RESTART_XON 3

#define LM_MODE 1
#define LM_FORWARDMASK 2
#define LM_SLC 3

#define SLC_SYNCH 1
#define SLC_BRK 2
#define SLC_IP 3
#define SLC_AO 4
#define SLC_AYT 5
#define SLC_EOR 6
#define SLC_ABORT 7
#define SLC_EOF 8
#define SLC_SUSP 9
#define SLC_EC 10
#define SLC_EL 11
#define SLC_EW 12
#define SLC_RP 13
#define SLC_LNEXT 14
#define SLC_XON 15
#define SLC_XOFF 16
#define SLC_FORW1 17
#define SLC_FORW2 18

#define SLC_NOSUPPORT 0
#define SLC_CANTCHANGE 1
#define SLC_VARIABLE 2
#define SLC_DEFAULT 3

#define SLC_FUNC 0
#define SLC_FLAGS 1
#define SLC_VALUE 2

#define AUTHTYPE_NULL 0
#define AUTHTYPE_KERBEROS_V4 1
#define AUTHTYPE_KERBEROS_V5 2
#define AUTHTYPE_SPX 3
#define AUTHTYPE_MINK 4
#define AUTHTYPE_CNT 5

#define ENCRYPT_IS 0
#define ENCRYPT_SUPPORT 1
#define ENCRYPT_REPLY 2
#define ENCRYPT_START 3
#define ENCRYPT_END 4
#define ENCRYPT_REQSTART 5
#define ENCRYPT_REQEND 6
#define ENCRYPT_ENC_KEYID 7
#define ENCRYPT_DEC_KEYID 8
#define ENCRYPT_CNT 9

#define ENCTYPE_ANY 0
#define ENCTYPE_DES_CFB64 1
#define ENCTYPE_DES_OFB64 2
#define ENCTYPE_CNT 3
#define MODE_EDIT 0x01
#define MODE_TRAPSIG 0x02
#define MODE_ACK 0x04
#define MODE_SOFT_TAB 0x08
#define MODE_LIT_ECHO 0x10
#define MODE_MASK 0x1f
#define MODE_FLOW 0x0100
#define MODE_ECHO 0x0200
#define MODE_INBIN 0x0400
#define MODE_OUTBIN 0x0800
#define MODE_FORCE 0x1000
#define NSLC 18
#define SLC_LEVELBITS 3
#define SLC_ACK 0x80
#define SLC_FLUSHIN 0x40
#define SLC_FLUSHOUT 0x20
#define AUTH_WHO_CLIENT 0
#define AUTH_WHO_SERVER 1
#define AUTH_WHO_MASK 1
#define AUTH_HOW_ONE_WAY 0
#define AUTH_HOW_MUTUAL 2
#define AUTH_HOW_MASK 2
#define AUTHTYPE_TEST 99

#define TELCMD_FIRST xEOF
#define TELCMD_LAST IAC
#define TELCMD_OK(x)                                                           \
  ((unsigned int)(x) - TELCMD_FIRST <= TELCMD_LAST - TELCMD_FIRST)
#define TELCMD(x) telcmds[(x) - TELCMD_FIRST]
#define TELOPT_FIRST TELOPT_BINARY
#define TELOPT_LAST TELOPT_NEW_ENVIRON
#define TELOPT_OK(x) ((unsigned int)(x) <= TELOPT_LAST)
#define TELOPT(x) telopts[(x) - TELOPT_FIRST]
#define SLC_NAME_OK(x) ((unsigned int)(x) <= NSLC)
#define SLC_NAME(x) slc_names[(x)]
#define AUTHTYPE_NAME_OK(x) ((unsigned int)(x) < AUTHTYPE_CNT)
#define AUTHTYPE_NAME(x) authtype_names[(x)]
#define ENCRYPT_NAME_OK(x) ((unsigned int)(x) < ENCRYPT_CNT)
#define ENCRYPT_NAME(x) encrypt_names[(x)]
#define ENCTYPE_NAME_OK(x) ((unsigned int)(x) < ENCTYPE_CNT)
#define ENCTYPE_NAME(x) enctype_names[(x)]

// Define each name-table selector in exactly one application translation unit.
// These tables are not libc exports. Their historical element type is char *,
// but callers must not rely on the pointed-to strings being writable.
#ifdef __cplusplus
#define __LLVM_LIBC_TELNET_NAME(name) const_cast<char *>(name)
#else
#define __LLVM_LIBC_TELNET_NAME(name) ((char[]){name})
#endif

__BEGIN_C_DECLS

#ifdef TELCMDS
char *telcmds[21] = {__LLVM_LIBC_TELNET_NAME("EOF"),
                     __LLVM_LIBC_TELNET_NAME("SUSP"),
                     __LLVM_LIBC_TELNET_NAME("ABORT"),
                     __LLVM_LIBC_TELNET_NAME("EOR"),
                     __LLVM_LIBC_TELNET_NAME("SE"),
                     __LLVM_LIBC_TELNET_NAME("NOP"),
                     __LLVM_LIBC_TELNET_NAME("DMARK"),
                     __LLVM_LIBC_TELNET_NAME("BRK"),
                     __LLVM_LIBC_TELNET_NAME("IP"),
                     __LLVM_LIBC_TELNET_NAME("AO"),
                     __LLVM_LIBC_TELNET_NAME("AYT"),
                     __LLVM_LIBC_TELNET_NAME("EC"),
                     __LLVM_LIBC_TELNET_NAME("EL"),
                     __LLVM_LIBC_TELNET_NAME("GA"),
                     __LLVM_LIBC_TELNET_NAME("SB"),
                     __LLVM_LIBC_TELNET_NAME("WILL"),
                     __LLVM_LIBC_TELNET_NAME("WONT"),
                     __LLVM_LIBC_TELNET_NAME("DO"),
                     __LLVM_LIBC_TELNET_NAME("DONT"),
                     __LLVM_LIBC_TELNET_NAME("IAC"),
                     0};
#else
extern char *telcmds[21];
#endif

#ifdef TELOPTS
char *telopts[41] = {__LLVM_LIBC_TELNET_NAME("BINARY"),
                     __LLVM_LIBC_TELNET_NAME("ECHO"),
                     __LLVM_LIBC_TELNET_NAME("RCP"),
                     __LLVM_LIBC_TELNET_NAME("SUPPRESS GO AHEAD"),
                     __LLVM_LIBC_TELNET_NAME("NAME"),
                     __LLVM_LIBC_TELNET_NAME("STATUS"),
                     __LLVM_LIBC_TELNET_NAME("TIMING MARK"),
                     __LLVM_LIBC_TELNET_NAME("RCTE"),
                     __LLVM_LIBC_TELNET_NAME("NAOL"),
                     __LLVM_LIBC_TELNET_NAME("NAOP"),
                     __LLVM_LIBC_TELNET_NAME("NAOCRD"),
                     __LLVM_LIBC_TELNET_NAME("NAOHTS"),
                     __LLVM_LIBC_TELNET_NAME("NAOHTD"),
                     __LLVM_LIBC_TELNET_NAME("NAOFFD"),
                     __LLVM_LIBC_TELNET_NAME("NAOVTS"),
                     __LLVM_LIBC_TELNET_NAME("NAOVTD"),
                     __LLVM_LIBC_TELNET_NAME("NAOLFD"),
                     __LLVM_LIBC_TELNET_NAME("EXTEND ASCII"),
                     __LLVM_LIBC_TELNET_NAME("LOGOUT"),
                     __LLVM_LIBC_TELNET_NAME("BYTE MACRO"),
                     __LLVM_LIBC_TELNET_NAME("DATA ENTRY TERMINAL"),
                     __LLVM_LIBC_TELNET_NAME("SUPDUP"),
                     __LLVM_LIBC_TELNET_NAME("SUPDUP OUTPUT"),
                     __LLVM_LIBC_TELNET_NAME("SEND LOCATION"),
                     __LLVM_LIBC_TELNET_NAME("TERMINAL TYPE"),
                     __LLVM_LIBC_TELNET_NAME("END OF RECORD"),
                     __LLVM_LIBC_TELNET_NAME("TACACS UID"),
                     __LLVM_LIBC_TELNET_NAME("OUTPUT MARKING"),
                     __LLVM_LIBC_TELNET_NAME("TTYLOC"),
                     __LLVM_LIBC_TELNET_NAME("3270 REGIME"),
                     __LLVM_LIBC_TELNET_NAME("X.3 PAD"),
                     __LLVM_LIBC_TELNET_NAME("NAWS"),
                     __LLVM_LIBC_TELNET_NAME("TSPEED"),
                     __LLVM_LIBC_TELNET_NAME("LFLOW"),
                     __LLVM_LIBC_TELNET_NAME("LINEMODE"),
                     __LLVM_LIBC_TELNET_NAME("XDISPLOC"),
                     __LLVM_LIBC_TELNET_NAME("OLD-ENVIRON"),
                     __LLVM_LIBC_TELNET_NAME("AUTHENTICATION"),
                     __LLVM_LIBC_TELNET_NAME("ENCRYPT"),
                     __LLVM_LIBC_TELNET_NAME("NEW-ENVIRON"),
                     0};
#else
extern char *telopts[41];
#endif

#ifdef SLC_NAMES
char *slc_names[20] = {
    __LLVM_LIBC_TELNET_NAME("0"),     __LLVM_LIBC_TELNET_NAME("SYNCH"),
    __LLVM_LIBC_TELNET_NAME("BRK"),   __LLVM_LIBC_TELNET_NAME("IP"),
    __LLVM_LIBC_TELNET_NAME("AO"),    __LLVM_LIBC_TELNET_NAME("AYT"),
    __LLVM_LIBC_TELNET_NAME("EOR"),   __LLVM_LIBC_TELNET_NAME("ABORT"),
    __LLVM_LIBC_TELNET_NAME("EOF"),   __LLVM_LIBC_TELNET_NAME("SUSP"),
    __LLVM_LIBC_TELNET_NAME("EC"),    __LLVM_LIBC_TELNET_NAME("EL"),
    __LLVM_LIBC_TELNET_NAME("EW"),    __LLVM_LIBC_TELNET_NAME("RP"),
    __LLVM_LIBC_TELNET_NAME("LNEXT"), __LLVM_LIBC_TELNET_NAME("XON"),
    __LLVM_LIBC_TELNET_NAME("XOFF"),  __LLVM_LIBC_TELNET_NAME("FORW1"),
    __LLVM_LIBC_TELNET_NAME("FORW2"), 0};
#else
extern char *slc_names[20];
#endif

#ifdef AUTH_NAMES
char *authtype_names[6] = {__LLVM_LIBC_TELNET_NAME("NULL"),
                           __LLVM_LIBC_TELNET_NAME("KERBEROS_V4"),
                           __LLVM_LIBC_TELNET_NAME("KERBEROS_V5"),
                           __LLVM_LIBC_TELNET_NAME("SPX"),
                           __LLVM_LIBC_TELNET_NAME("MINK"),
                           0};
#else
extern char *authtype_names[6];
#endif

#ifdef ENCRYPT_NAMES
char *encrypt_names[10] = {__LLVM_LIBC_TELNET_NAME("IS"),
                           __LLVM_LIBC_TELNET_NAME("SUPPORT"),
                           __LLVM_LIBC_TELNET_NAME("REPLY"),
                           __LLVM_LIBC_TELNET_NAME("START"),
                           __LLVM_LIBC_TELNET_NAME("END"),
                           __LLVM_LIBC_TELNET_NAME("REQUEST-START"),
                           __LLVM_LIBC_TELNET_NAME("REQUEST-END"),
                           __LLVM_LIBC_TELNET_NAME("ENC-KEYID"),
                           __LLVM_LIBC_TELNET_NAME("DEC-KEYID"),
                           0};
#else
extern char *encrypt_names[10];
#endif

#ifdef ENCRYPT_NAMES
char *enctype_names[4] = {__LLVM_LIBC_TELNET_NAME("ANY"),
                          __LLVM_LIBC_TELNET_NAME("DES_CFB64"),
                          __LLVM_LIBC_TELNET_NAME("DES_OFB64"), 0};
#else
extern char *enctype_names[4];
#endif

__END_C_DECLS
#undef __LLVM_LIBC_TELNET_NAME

#define SLC_NAMELIST                                                           \
  "0", "SYNCH", "BRK", "IP", "AO", "AYT", "EOR", "ABORT", "EOF", "SUSP", "EC", \
      "EL", "EW", "RP", "LNEXT", "XON", "XOFF", "FORW1", "FORW2", 0
#ifndef SLC_NAMES
#define SLC_NAMES SLC_NAMELIST
#endif

#endif // LLVM_LIBC_ARPA_TELNET_H
