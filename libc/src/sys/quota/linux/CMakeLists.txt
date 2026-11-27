add_entrypoint_object(
  quotactl
  SRCS quotactl.cpp
  HDRS ../quotactl.h
  DEPENDS
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.__support.common
    libc.src.__support.libc_errno
)
