add_entrypoint_object(eventfd
  SRCS eventfd.cpp
  HDRS ../eventfd.h
  DEPENDS libc.include.sys_syscall libc.src.__support.OSUtil.osutil
    libc.src.errno.errno libc.hdr.types.eventfd_t
)
