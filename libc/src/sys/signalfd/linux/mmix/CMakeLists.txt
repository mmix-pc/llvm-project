add_entrypoint_object(signalfd
  SRCS signalfd.cpp
  HDRS ../../signalfd.h
  DEPENDS libc.include.sys_syscall libc.src.__support.OSUtil.osutil
    libc.src.errno.errno libc.hdr.types.sigset_t libc.src.signal.linux.mmix.private_signals
)
