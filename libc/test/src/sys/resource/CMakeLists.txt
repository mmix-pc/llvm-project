add_custom_target(libc_sys_resource_unittests)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    priority_syscall_test
    SUITE libc_sys_resource_unittests
    SRCS priority_syscall_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.sys_resource_macros
      libc.hdr.types.id_t
      libc.src.__support.CPP.limits
      libc.src.__support.OSUtil.linux.syscall_wrappers.getpriority
      libc.src.__support.OSUtil.linux.syscall_wrappers.setpriority
      libc.src.__support.common
      libc.src.__support.macros.config
      libc.src.errno.errno
  )
endif()

add_libc_test(
  getpriority_setpriority_test
  SUITE
    libc_sys_resource_unittests
  SRCS
    getpriority_setpriority_test.cpp
  DEPENDS
    libc.hdr.sys_resource_macros
    libc.hdr.types.id_t
    libc.src.sys.resource.getpriority
    libc.src.sys.resource.setpriority
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  getrlimit_setrlimit_test
  SUITE
    libc_sys_resource_unittests
  SRCS
    getrlimit_setrlimit_test.cpp
  DEPENDS
    libc.include.fcntl
    libc.hdr.sys_resource_macros
    libc.hdr.sys_stat_macros
    libc.hdr.types.struct_rlimit
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.sys.resource.getrlimit
    libc.src.sys.resource.setrlimit
    libc.src.unistd.close
    libc.src.unistd.unlink
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  getrusage_test
  SUITE
    libc_sys_resource_unittests
  SRCS
    getrusage_test.cpp
  DEPENDS
    libc.hdr.sys_resource_macros
    libc.hdr.types.struct_rusage
    libc.src.sys.resource.getrusage
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  prlimit_test
  SUITE libc_sys_resource_unittests
  SRCS prlimit_test.cpp
  DEPENDS
    libc.hdr.sys_resource_macros
    libc.hdr.types.struct_rlimit
    libc.src.sys.resource.prlimit
    libc.src.sys.resource.getrlimit
    libc.src.errno.errno
)
