//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_PROTOCOLS_TALKD_H
#define LLVM_LIBC_PROTOCOLS_TALKD_H

#include "../llvm-libc-types/struct_osockaddr.h"
#include <stdint.h>
#include <sys/socket.h>
#include <sys/types.h>

#define NAME_SIZE 12
#define TTY_SIZE 16

typedef struct {
  unsigned char vers;
  unsigned char type;
  unsigned char answer;
  unsigned char pad;
  uint32_t id_num;
  struct osockaddr addr;
  struct osockaddr ctl_addr;
  int32_t pid;
  char l_name[NAME_SIZE];
  char r_name[NAME_SIZE];
  char r_tty[TTY_SIZE];
} CTL_MSG;

typedef struct {
  unsigned char vers;
  unsigned char type;
  unsigned char answer;
  unsigned char pad;
  uint32_t id_num;
  struct osockaddr addr;
} CTL_RESPONSE;

#define TALK_VERSION 1
#define LEAVE_INVITE 0
#define LOOK_UP 1
#define DELETE 2
#define ANNOUNCE 3
#define SUCCESS 0
#define NOT_HERE 1
#define FAILED 2
#define MACHINE_UNKNOWN 3
#define PERMISSION_DENIED 4
#define UNKNOWN_REQUEST 5
#define BADVERSION 6
#define BADADDR 7
#define BADCTLADDR 8
#define MAX_LIFE 60
#define RING_WAIT 30

#endif // LLVM_LIBC_PROTOCOLS_TALKD_H
