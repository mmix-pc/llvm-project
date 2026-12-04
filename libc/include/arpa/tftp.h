//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_ARPA_TFTP_H
#define LLVM_LIBC_ARPA_TFTP_H

#define SEGSIZE 512
#define RRQ 1
#define WRQ 2
#define DATA 3
#define ACK 4
#define ERROR 5

// Preserve the BSD/Linux five-byte object and the variable wire payload:
// request text starts at byte two; data and error text start at byte four.
struct __attribute__((__packed__)) tftphdr {
  short th_opcode;
  union {
    char tu_padding[3];
    struct {
      union {
        unsigned short tu_block;
        short tu_code;
      } __attribute__((__packed__)) th_u3;
      char tu_data[0];
    } __attribute__((__packed__)) th_u2;
    char tu_stuff[0];
  } __attribute__((__packed__)) th_u1;
};

#define th_block th_u1.th_u2.th_u3.tu_block
#define th_code th_u1.th_u2.th_u3.tu_code
#define th_stuff th_u1.tu_stuff
#define th_data th_u1.th_u2.tu_data
#define th_msg th_u1.th_u2.tu_data

#define EUNDEF 0
#define ENOTFOUND 1
#define EACCESS 2
#define ENOSPACE 3
#define EBADOP 4
#define EBADID 5
#define EEXISTS 6
#define ENOUSER 7

#endif // LLVM_LIBC_ARPA_TFTP_H
