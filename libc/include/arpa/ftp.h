//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_ARPA_FTP_H
#define LLVM_LIBC_ARPA_FTP_H

#include "../__llvm-libc-common.h"

#define PRELIM 1
#define COMPLETE 2
#define CONTINUE 3
#define TRANSIENT 4
#define ERROR 5

#define TYPE_A 1
#define TYPE_E 2
#define TYPE_I 3
#define TYPE_L 4
#define FORM_N 1
#define FORM_T 2
#define FORM_C 3
#define STRU_F 1
#define STRU_R 2
#define STRU_P 3
#define MODE_S 1
#define MODE_B 2
#define MODE_C 3

#define REC_ESC '\377'
#define REC_EOR '\001'
#define REC_EOF '\002'
#define BLK_EOR 0x80
#define BLK_EOF 0x40
#define BLK_ERRORS 0x20
#define BLK_RESTART 0x10
#define BLK_BYTECOUNT 2

#ifdef FTP_NAMES
// These are application definitions, not libc exports. Enable FTP_NAMES in
// exactly one translation unit. The historical element type is char *, but
// callers must not rely on the pointed-to names being writable.
#ifdef __cplusplus
#define __LLVM_LIBC_FTP_NAME(name) const_cast<char *>(name)
#else
#define __LLVM_LIBC_FTP_NAME(name) ((char[]){name})
#endif

__BEGIN_C_DECLS
char *typenames[] = {__LLVM_LIBC_FTP_NAME("0"), __LLVM_LIBC_FTP_NAME("ASCII"),
                     __LLVM_LIBC_FTP_NAME("EBCDIC"),
                     __LLVM_LIBC_FTP_NAME("Image"),
                     __LLVM_LIBC_FTP_NAME("Local")};
char *formnames[] = {
    __LLVM_LIBC_FTP_NAME("0"), __LLVM_LIBC_FTP_NAME("Nonprint"),
    __LLVM_LIBC_FTP_NAME("Telnet"), __LLVM_LIBC_FTP_NAME("Carriage-control")};
char *strunames[] = {__LLVM_LIBC_FTP_NAME("0"), __LLVM_LIBC_FTP_NAME("File"),
                     __LLVM_LIBC_FTP_NAME("Record"),
                     __LLVM_LIBC_FTP_NAME("Page")};
char *modenames[] = {__LLVM_LIBC_FTP_NAME("0"), __LLVM_LIBC_FTP_NAME("Stream"),
                     __LLVM_LIBC_FTP_NAME("Block"),
                     __LLVM_LIBC_FTP_NAME("Compressed")};
__END_C_DECLS
#undef __LLVM_LIBC_FTP_NAME
#endif // FTP_NAMES

#endif // LLVM_LIBC_ARPA_FTP_H
