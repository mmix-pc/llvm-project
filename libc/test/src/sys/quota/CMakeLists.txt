if(LIBC_TARGET_OS_IS_LINUX)
  add_custom_target(libc_sys_quota_unittests)
  add_libc_test(
    quotactl_test
    SUITE libc_sys_quota_unittests
    SRCS quotactl_test.cpp
    DEPENDS
      libc.include.llvm-libc-types.struct_dqblk
      libc.include.llvm-libc-types.struct_dqinfo
      libc.include.sys_syscall
      libc.src.__support.OSUtil.osutil
      libc.src.__support.common
      libc.src.__support.libc_errno
  )
endif()
