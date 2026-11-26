// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef LLVM_LIBC_TYPES_STRUCT_SIGNALFD_SIGINFO_H
#define LLVM_LIBC_TYPES_STRUCT_SIGNALFD_SIGINFO_H

struct signalfd_siginfo {
  __UINT32_TYPE__ ssi_signo;
  __INT32_TYPE__ ssi_errno;
  __INT32_TYPE__ ssi_code;
  __UINT32_TYPE__ ssi_pid;
  __UINT32_TYPE__ ssi_uid;
  __INT32_TYPE__ ssi_fd;
  __UINT32_TYPE__ ssi_tid;
  __UINT32_TYPE__ ssi_band;
  __UINT32_TYPE__ ssi_overrun;
  __UINT32_TYPE__ ssi_trapno;
  __INT32_TYPE__ ssi_status;
  __INT32_TYPE__ ssi_int;
  __UINT64_TYPE__ ssi_ptr;
  __UINT64_TYPE__ ssi_utime;
  __UINT64_TYPE__ ssi_stime;
  __UINT64_TYPE__ ssi_addr;
  __UINT16_TYPE__ ssi_addr_lsb;
  __UINT16_TYPE__ __pad2;
  __INT32_TYPE__ ssi_syscall;
  __UINT64_TYPE__ ssi_call_addr;
  __UINT32_TYPE__ ssi_arch;
  __UINT8_TYPE__ __pad[28];
};

#endif
