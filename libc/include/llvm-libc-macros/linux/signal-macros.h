//===-- Definition of Linux signal number macros --------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_MACROS_LINUX_SIGNAL_MACROS_H
#define LLVM_LIBC_MACROS_LINUX_SIGNAL_MACROS_H

#include "../../__llvm-libc-common.h"

#define SIGINT 2
#define SIGILL 4
#define SIGABRT 6
#define SIGFPE 8
#define SIGSEGV 11
#define SIGTERM 15

#define SIG_ERR __LLVM_LIBC_CAST(reinterpret_cast, void (*)(int), -1)
#define SIG_DFL __LLVM_LIBC_CAST(reinterpret_cast, void (*)(int), 0)
#define SIG_IGN __LLVM_LIBC_CAST(reinterpret_cast, void (*)(int), 1)

// Public namespace selection must not change the signal-set representation.
#define _NSIG 65
#define __NSIGSET_WORDS ((_NSIG - 1) / (sizeof(unsigned long) * 8))

#if !defined(__LIBC_EXPLICIT_NAMESPACE) || defined(__LIBC_USE_POSIX)
#define SIGHUP 1
#define SIGQUIT 3
#define SIGTRAP 5
#define SIGBUS 7
#define SIGKILL 9
#define SIGUSR1 10
#define SIGUSR2 12
#define SIGPIPE 13
#define SIGALRM 14
#define SIGCHLD 17
#define SIGCONT 18
#define SIGSTOP 19
#define SIGTSTP 20
#define SIGTTIN 21
#define SIGTTOU 22
#define SIGURG 23
#define SIGXCPU 24
#define SIGXFSZ 25
#define SIGVTALRM 26
#define SIGPROF 27
#define SIGSYS 31

#if !defined(__LIBC_EXPLICIT_NAMESPACE) || defined(__LIBC_USE_DEFAULT)
#define SIGIOT SIGABRT
#define SIGSTKFLT 16
#define SIGIO 29
#define SIGPWR 30
#define NSIG _NSIG
#endif

#if !defined(__LIBC_EXPLICIT_NAMESPACE) ||                                     \
    defined(__LIBC_USE_POSIX2024_OR_DEFAULT)
#define SIGWINCH 28
// Includes the terminating NUL for signal names and realtime offsets.
#define SIG2STR_MAX 32
#endif

#if !defined(__LIBC_EXPLICIT_NAMESPACE) || defined(__LIBC_USE_LEGACY_EXTENSIONS)
#define SIGPOLL 29
#define SIG_HOLD __LLVM_LIBC_CAST(reinterpret_cast, void (*)(int), 2)
#endif

// SIGRTMIN is current set to the minimum usable from user mode programs. If
// the libc itself uses some of these signal numbers for private operations,
// then it has to be adjusted in future to reflect that.
#define SIGRTMIN 32
// SIGRTMAX is the largest allowed value for the runtime signal.
#define SIGRTMAX (_NSIG - 1)

#define SIG_BLOCK 0   // For blocking signals
#define SIG_UNBLOCK 1 // For unblocking signals
#define SIG_SETMASK 2 // For setting signal mask

// Flag values to be used for setting sigaction.sa_flags.
#define SA_NOCLDSTOP 0x00000001
#define SA_NOCLDWAIT 0x00000002
#define SA_SIGINFO 0x00000004
#define SA_RESTART 0x10000000
#if !defined(__LIBC_EXPLICIT_NAMESPACE) || defined(__LIBC_USE_DEFAULT)
#define SA_RESTORER 0x04000000
#endif
#define SA_ONSTACK 0x08000000
#define SA_NODEFER 0x40000000
#define SA_RESETHAND 0x80000000

#if !defined(__LIBC_EXPLICIT_NAMESPACE) || defined(__LIBC_USE_XOPEN_OR_DEFAULT)
// Signal stack flags
#define SS_ONSTACK 0x1
#define SS_DISABLE 0x2

#if defined(__x86_64__) || defined(__i386__) || defined(__riscv)
#define MINSIGSTKSZ 2048
#define SIGSTKSZ 8192
#elif defined(__aarch64__)
#define MINSIGSTKSZ 5120
#define SIGSTKSZ 16384
#elif defined(__mmix__)
// Defined by the target header below.
#else
#error "Signal stack sizes not defined for your platform."
#endif
#endif

// SIGILL si_codes
#define ILL_ILLOPC 1 // Illegal opcode
#define ILL_ILLOPN 2 // Illegal operand
#define ILL_ILLADR 3 // Illegal addressing mode
#define ILL_ILLTRP 4 // Illegal trap
#define ILL_PRVOPC 5 // Privileged opcode
#define ILL_PRVREG 6 // Privileged register
#define ILL_COPROC 7 // Coprocessor error
#define ILL_BADSTK 8 // Internal stack error
#define ILL_BADIADDR 9

// SIGFPE si_codes
#define FPE_INTDIV 1 // Integer divide by zero
#define FPE_INTOVF 2 // Integer overflow
#define FPE_FLTDIV 3 // Floating-point divide by zero
#define FPE_FLTOVF 4 // Floating-point overflow
#define FPE_FLTUND 5 // Floating-point underflow
#define FPE_FLTRES 6 // Floating-point inexact result
#define FPE_FLTINV 7 // Invalid floating-point operation
#define FPE_FLTSUB 8 // Subscript out of range
#define FPE_FLTUNK 14
#define FPE_CONDTRAP 15

// SIGSEGV si_codes
#define SEGV_MAPERR 1 // Address not mapped to object
#define SEGV_ACCERR 2 // Invalid permissions for mapped object
#define SEGV_BNDERR 3
#define SEGV_PKUERR 4
#define SEGV_ACCADI 5
#define SEGV_ADIDERR 6
#define SEGV_ADIPERR 7
#define SEGV_MTEAERR 8
#define SEGV_MTESERR 9
#define SEGV_CPERR 10

// SIGBUS si_codes
#define BUS_ADRALN 1 // Invalid address alignment
#define BUS_ADRERR 2 // Non-existent physical address
#define BUS_OBJERR 3 // Object-specific hardware error
#define BUS_MCEERR_AR 4
#define BUS_MCEERR_AO 5

// SIGTRAP si_codes
#define TRAP_BRKPT 1 // Process breakpoint
#define TRAP_TRACE 2 // Process trace trap
#define TRAP_BRANCH 3
#define TRAP_HWBKPT 4
#define TRAP_UNK 5
#define TRAP_PERF 6

// SIGSYS si_codes
#define SYS_SECCOMP 1
#define SYS_USER_DISPATCH 2

// SIGCHLD si_codes
#define CLD_EXITED 1    // child has exited
#define CLD_KILLED 2    // child was killed
#define CLD_DUMPED 3    // child terminated abnormally
#define CLD_TRAPPED 4   // traced child has trapped
#define CLD_STOPPED 5   // child has stopped
#define CLD_CONTINUED 6 // stopped child has continued

// SIGPOLL si_codes
#define POLL_IN 1  // Data input available
#define POLL_OUT 2 // Output buffers available
#define POLL_MSG 3 // Input message available
#define POLL_ERR 4 // I/O error
#define POLL_PRI 5 // High priority input available
#define POLL_HUP 6 // Device disconnected

// Other si_codes.
#define SI_USER 0        // Sent by kill()
#define SI_QUEUE (-1)    // Sent by sigqueue()
#define SI_TIMER (-2)    // Expiration of a timer set by timer_settime()
#define SI_ASYNCIO (-4)  // Completion of an synchronous I/O request
#define SI_MESGQ (-3)    // Arrival of a message on an empty message queue
#define SI_SIGIO (-5)    // Queued SIGIO, on older versions of Linux
#define SI_TKILL (-6)    // Sent by tkill or tgkill
#define SI_ASYNCNL (-60) // Async name lookup completion
#define SI_KERNEL 128    // Sent by the kernel

// `sigev_notify` values for `struct sigevent`.
#define SIGEV_SIGNAL 0
#define SIGEV_NONE 1
#define SIGEV_THREAD 2
#if !defined(__LIBC_EXPLICIT_NAMESPACE) || defined(__LIBC_USE_GNU)
#define SIGEV_THREAD_ID 4
#endif
#endif // POSIX namespace

#if defined(__mmix__)
#include "../mmix/linux-signal-macros.h"
#endif

#endif // LLVM_LIBC_MACROS_LINUX_SIGNAL_MACROS_H
