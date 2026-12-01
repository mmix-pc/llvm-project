add_entrypoint_object(openpty SRCS openpty.cpp HDRS ../openpty.h owned_fd.h
  DEPENDS libc.hdr.types.pid_t libc.hdr.types.struct_termios libc.hdr.types.struct_winsize
    libc.hdr.fcntl_macros libc.hdr.errno_macros libc.hdr.limits_macros libc.hdr.termios_macros
    libc.include.sys_syscall libc.src.__support.OSUtil.osutil
    libc.src.__support.common libc.src.errno.errno libc.src.stdlib.grantpt libc.src.stdlib.unlockpt libc.src.stdlib.ptsname_r libc.src.termios.tcsetattr libc.src.string.strcpy
  COMPILE_OPTIONS -fexceptions -funwind-tables)
add_entrypoint_object(login_tty SRCS login_tty.cpp HDRS ../login_tty.h owned_fd.h
  DEPENDS libc.hdr.types.pid_t libc.hdr.types.struct_termios libc.hdr.types.struct_winsize
    libc.hdr.fcntl_macros libc.hdr.errno_macros libc.hdr.limits_macros libc.hdr.termios_macros
    libc.include.sys_syscall libc.src.__support.OSUtil.osutil
    libc.src.__support.common libc.src.errno.errno
  COMPILE_OPTIONS -fexceptions -funwind-tables)
add_entrypoint_object(forkpty SRCS forkpty.cpp HDRS ../forkpty.h owned_fd.h
  DEPENDS libc.hdr.types.pid_t libc.hdr.types.struct_termios libc.hdr.types.struct_winsize
    libc.hdr.fcntl_macros libc.hdr.errno_macros libc.hdr.limits_macros libc.hdr.termios_macros
    libc.include.sys_syscall libc.src.__support.OSUtil.osutil
    libc.src.__support.common libc.src.errno.errno libc.src.pty.openpty libc.src.pty.login_tty libc.src.unistd.fork
  COMPILE_OPTIONS -fexceptions -funwind-tables)
