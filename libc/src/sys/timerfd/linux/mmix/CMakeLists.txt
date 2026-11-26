add_entrypoint_object(timerfd_create
  SRCS timerfd_create.cpp
  HDRS ../../timerfd_create.h
  DEPENDS libc.include.sys_syscall libc.src.__support.OSUtil.osutil
    libc.src.errno.errno libc.hdr.types.clockid_t libc.hdr.types.struct_itimerspec
)
add_entrypoint_object(timerfd_settime
  SRCS timerfd_settime.cpp
  HDRS ../../timerfd_settime.h
  DEPENDS libc.include.sys_syscall libc.src.__support.OSUtil.osutil
    libc.src.errno.errno libc.hdr.types.clockid_t libc.hdr.types.struct_itimerspec
)
add_entrypoint_object(timerfd_gettime
  SRCS timerfd_gettime.cpp
  HDRS ../../timerfd_gettime.h
  DEPENDS libc.include.sys_syscall libc.src.__support.OSUtil.osutil
    libc.src.errno.errno libc.hdr.types.clockid_t libc.hdr.types.struct_itimerspec
)
