add_custom_target(libc_unistd_unittests)

add_subdirectory(testdata)

add_libc_test(
  execlp_test
  SUITE libc_unistd_unittests
  SRCS execlp_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.src.unistd.exec_args
    libc.src.__support.common
    libc.src.errno.errno
)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    mmix_sleep_test
    SUITE libc_unistd_unittests
    SRCS mmix_sleep_test.cpp
    DEPENDS
      libc.hdr.errno_macros libc.hdr.limits_macros
      libc.hdr.types.struct_timespec
      libc.src.errno.errno libc.src.__support.OSUtil.osutil
  )
  add_libc_test(
    mmix_ttyname_syscall_test
    OVERLAY_BUILD_ONLY
    SUITE libc_unistd_unittests
    SRCS mmix_ttyname_syscall_test.cpp
    COMPILE_OPTIONS -fexceptions -funwind-tables
    DEPENDS
      libc.hdr.errno_macros libc.hdr.fcntl_macros libc.hdr.limits_macros
      libc.hdr.sys_ioctl_macros libc.hdr.sys_stat_macros
      libc.hdr.types.size_t libc.hdr.types.struct_dirent
      libc.include.sys_syscall
      libc.src.__support.common
      libc.src.__support.CPP.stringstream
      libc.src.__support.OSUtil.linux.stat.kernel_statx_types
      libc.src.__support.OSUtil.osutil
      libc.src.string.memory_utils.inline_memcpy
      libc.src.errno.errno
  )
  add_libc_test(
    getlogin_test
    SUITE libc_unistd_unittests
    SRCS getlogin_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.limits_macros
      libc.hdr.types.size_t
      libc.hdr.utmp_macros
      libc.src.__support.common
      libc.src.errno.errno
  )
  add_libc_test(
    credential_triplet_syscall_test
    SUITE libc_unistd_unittests
    SRCS credential_triplet_syscall_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.limits_macros
      libc.hdr.types.uid_t
      libc.hdr.types.gid_t
      libc.include.sys_syscall
      libc.src.__support.CPP.type_traits
      libc.src.__support.OSUtil.osutil
      libc.src.__support.common
      libc.src.errno.errno
  )
  add_libc_test(
    fexecve_syscall_test
    SUITE libc_unistd_unittests
    SRCS fexecve_syscall_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.fcntl_macros
      libc.include.sys_syscall
      libc.src.__support.CPP.limits
      libc.src.__support.OSUtil.osutil
      libc.src.__support.common
      libc.src.__support.macros.config
      libc.src.errno.errno
  )
  add_libc_test(
    gethostid_syscall_test
    SUITE libc_unistd_unittests
    SRCS gethostid_syscall_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.fcntl_macros
      libc.hdr.stdint_proxy
      libc.hdr.types.size_t
      libc.src.__support.OSUtil.linux.syscall_wrappers.close
      libc.src.__support.OSUtil.linux.syscall_wrappers.open
      libc.src.__support.OSUtil.linux.syscall_wrappers.read
      libc.src.__support.common
      libc.src.__support.macros.config
      libc.src.__support.libc_errno
  )
  add_libc_test(
    mmix_fsync_test
    SUITE libc_unistd_unittests
    SRCS mmix_fsync_test.cpp
    DEPENDS libc.src.errno.errno libc.src.__support.OSUtil.osutil
  )
  foreach(name fchownat fdatasync)
    add_libc_test(
      ${name}_syscall_test
      SUITE libc_unistd_unittests
      SRCS ${name}_syscall_test.cpp
      DEPENDS
        libc.hdr.errno_macros
        libc.hdr.fcntl_macros
        libc.hdr.types.uid_t
        libc.hdr.types.gid_t
        libc.include.sys_syscall
        libc.src.__support.OSUtil.osutil
        libc.src.errno.errno
    )
    set(filesystem_dependencies)
    if(name STREQUAL "fchownat")
      set(filesystem_dependencies
        libc.src.fcntl.openat libc.src.sys.stat.fstatat
        libc.src.unistd.symlink libc.src.unistd.unlinkat)
    else()
      set(filesystem_dependencies
        libc.hdr.stdio_macros libc.hdr.unistd_macros
        libc.src.sys.stat.fstat libc.src.unistd.lseek
        libc.src.unistd.pipe libc.src.unistd.unlink libc.src.unistd.write)
    endif()
    add_libc_test(
      ${name}_test
      SUITE libc_unistd_unittests
      SRCS ${name}_test.cpp ${LIBC_SOURCE_DIR}/src/unistd/linux/${name}.cpp
      DEPENDS
        libc.hdr.errno_macros libc.hdr.fcntl_macros
        libc.hdr.sys_stat_macros libc.hdr.types.uid_t libc.hdr.types.gid_t
        libc.src.__support.OSUtil.osutil libc.include.sys_syscall
        libc.src.fcntl.open libc.src.unistd.close libc.src.errno.errno
        ${filesystem_dependencies}
    )
  endforeach()
  foreach(mode raw cancellable)
    set(pwrite_options)
    if(mode STREQUAL "cancellable")
      list(APPEND pwrite_options -DLIBC_MMIX_CANCELLATION_WINDOWS)
    endif()
    add_libc_test(
      mmix_pwrite_${mode}_test
      SUITE libc_unistd_unittests
      SRCS mmix_pwrite_test.cpp
      COMPILE_OPTIONS ${pwrite_options}
      DEPENDS
        libc.hdr.types.struct_iovec
        libc.src.errno.errno
        libc.src.__support.OSUtil.osutil
    )
    set(close_source close.cpp)
    set(close_options
      -include ${CMAKE_CURRENT_SOURCE_DIR}/mmix_close_test_syscall.h)
    if(mode STREQUAL "cancellable")
      set(close_source cancellation_close.cpp)
      list(APPEND close_options -DTEST_CANCELLABLE_CLOSE)
    endif()
    add_libc_test(
      mmix_close_${mode}_test
      SUITE libc_unistd_unittests
      SRCS
        mmix_close_test.cpp
        ${LIBC_SOURCE_DIR}/src/unistd/linux/mmix/${close_source}
        ${LIBC_SOURCE_DIR}/src/unistd/linux/mmix/posix_close.cpp
      HDRS mmix_close_test_syscall.h
      COMPILE_OPTIONS ${close_options}
      DEPENDS
        libc.src.errno.errno
        libc.src.__support.OSUtil.linux.syscall_wrappers.close
    )
  endforeach()
endif()

add_libc_test(
  alarm_test
  SUITE
    libc_unistd_unittests
  SRCS
    alarm_test.cpp
  DEPENDS
    libc.hdr.signal_macros
    libc.hdr.types.struct_timespec
    libc.include.unistd
    libc.src.signal.signal
    libc.src.time.nanosleep
    libc.src.unistd.alarm
)

add_libc_test(
  access_test
  SUITE
    libc_unistd_unittests
  SRCS
    access_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.access
    libc.src.unistd.close
    libc.src.unistd.unlink
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  chdir_test
  SUITE
    libc_unistd_unittests
  SRCS
    chdir_test.cpp
  DEPENDS
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.unistd.chdir
    libc.src.unistd.close
    libc.src.fcntl.open
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  chown_test
  SUITE
    libc_unistd_unittests
  SRCS
    chown_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.unistd.chown
    libc.src.unistd.close
    libc.src.unistd.unlink
    libc.src.fcntl.open
    libc.src.unistd.getuid
    libc.src.unistd.getgid
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  chroot_test
  SUITE
    libc_unistd_unittests
  SRCS
    chroot_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.src.errno.errno
    libc.src.sys.stat.mkdir
    libc.src.unistd.chroot
    libc.src.unistd.rmdir
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  dup_test
  SUITE
    libc_unistd_unittests
  SRCS
    dup_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.dup
    libc.src.unistd.read
    libc.src.unistd.unlink
    libc.src.unistd.write
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  dup2_test
  SUITE
    libc_unistd_unittests
  SRCS
    dup2_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.dup2
    libc.src.unistd.read
    libc.src.unistd.unlink
    libc.src.unistd.write
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  dup3_test
  SUITE
    libc_unistd_unittests
  SRCS
    dup3_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.dup3
    libc.src.unistd.read
    libc.src.unistd.unlink
    libc.src.unistd.write
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  faccessat_test
  SUITE
    libc_unistd_unittests
  SRCS
    faccessat_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.faccessat
    libc.src.unistd.close
    libc.src.unistd.unlink
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  fchdir_test
  SUITE
    libc_unistd_unittests
  SRCS
    fchdir_test.cpp
  DEPENDS
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.fchdir
    libc.src.unistd.close
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  fchown_test
  SUITE
    libc_unistd_unittests
  SRCS
    fchown_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.unistd.fchown
    libc.src.unistd.close
    libc.src.unistd.unlink
    libc.src.fcntl.open
    libc.src.unistd.getuid
    libc.src.unistd.getgid
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  ftruncate_test
  SUITE
    libc_unistd_unittests
  SRCS
    ftruncate_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.read
    libc.src.unistd.ftruncate
    libc.src.unistd.unlink
    libc.src.unistd.write
    libc.src.__support.CPP.string_view
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  pread_pwrite_test
  SUITE
    libc_unistd_unittests
  SRCS
    pread_pwrite_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.fsync
    libc.src.unistd.pread
    libc.src.unistd.pwrite
    libc.src.unistd.unlink
    libc.src.unistd.write
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  read_write_test
  SUITE
    libc_unistd_unittests
  SRCS
    read_write_test.cpp
  DEPENDS
    libc.include.unistd
    libc.src.errno.errno
    libc.src.unistd.close
    libc.src.unistd.pipe
    libc.src.unistd.read
    libc.src.unistd.write
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  link_test
  SUITE
    libc_unistd_unittests
  SRCS
    link_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.link
    libc.src.unistd.unlink
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  linkat_test
  SUITE
    libc_unistd_unittests
  SRCS
    linkat_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.linkat
    libc.src.unistd.unlink
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  lseek_test
  SUITE
    libc_unistd_unittests
  SRCS
    lseek_test.cpp
  DEPENDS
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.lseek
    libc.src.unistd.read
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  pipe_test
  SUITE
    libc_unistd_unittests
  SRCS
    pipe_test.cpp
  DEPENDS
    libc.include.unistd
    libc.src.errno.errno
    libc.src.unistd.close
    libc.src.unistd.pipe
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  pipe2_test
  SUITE
    libc_unistd_unittests
  SRCS
    pipe2_test.cpp
  DEPENDS
    libc.include.unistd
    libc.src.errno.errno
    libc.src.unistd.close
    libc.src.unistd.pipe2
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  rmdir_test
  SUITE
    libc_unistd_unittests
  SRCS
    rmdir_test.cpp
  DEPENDS
    libc.hdr.fcntl_macros
    libc.hdr.sys_stat_macros
    libc.src.errno.errno
    libc.src.sys.stat.mkdir
    libc.src.unistd.rmdir
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  swab_test
  SUITE
    libc_unistd_unittests
  SRCS
    swab_test.cpp
  DEPENDS
    libc.src.unistd.swab
)

add_libc_test(
  readlink_test
  SUITE
    libc_unistd_unittests
  SRCS
    readlink_test.cpp
  DEPENDS
    libc.include.unistd
    libc.src.errno.errno
    libc.src.unistd.readlink
    libc.src.string.string_utils
    libc.src.unistd.symlink
    libc.src.unistd.unlink
    libc.src.__support.CPP.string_view
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  readlinkat_test
  SUITE
    libc_unistd_unittests
  SRCS
    readlinkat_test.cpp
  DEPENDS
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.unistd.readlinkat
    libc.src.string.string_utils
    libc.src.unistd.symlink
    libc.src.unistd.unlink
    libc.src.__support.CPP.string_view
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  setgid_test
  SUITE
    libc_unistd_unittests
  SRCS
    setgid_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.src.unistd.getgid
    libc.src.unistd.setgid
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  setpgid_test
  SUITE
    libc_unistd_unittests
  SRCS
    setpgid_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.src.unistd.setpgid
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  setregid_test
  SUITE
    libc_unistd_unittests
  SRCS
    setregid_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.src.unistd.getegid
    libc.src.unistd.getgid
    libc.src.unistd.setregid
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  setreuid_test
  SUITE
    libc_unistd_unittests
  SRCS
    setreuid_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.src.unistd.geteuid
    libc.src.unistd.getuid
    libc.src.unistd.setreuid
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  setsid_test
  SUITE
    libc_unistd_unittests
  SRCS
    setsid_test.cpp
  DEPENDS
    libc.src.unistd.setsid
)

add_libc_test(
  setuid_test
  SUITE
    libc_unistd_unittests
  SRCS
    setuid_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.src.unistd.getuid
    libc.src.unistd.setuid
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  sleep_test
  SUITE
    libc_unistd_unittests
  SRCS
    sleep_test.cpp
  DEPENDS
    libc.hdr.time_macros
    libc.hdr.types.struct_timespec
    libc.src.__support.time.clock_gettime
    libc.src.unistd.sleep
)

add_libc_test(
  symlink_test
  SUITE
    libc_unistd_unittests
  SRCS
    symlink_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.symlink
    libc.src.unistd.unlink
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  symlinkat_test
  SUITE
    libc_unistd_unittests
  SRCS
    symlinkat_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.symlinkat
    libc.src.unistd.unlink
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  tcgetpgrp_test
  SUITE
    libc_unistd_unittests
  SRCS
    tcgetpgrp_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.fcntl_macros
    libc.hdr.sys_stat_macros
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.tcgetpgrp
    libc.src.unistd.unlink
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  tcsetpgrp_test
  SUITE
    libc_unistd_unittests
  SRCS
    tcsetpgrp_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.fcntl_macros
    libc.hdr.sys_stat_macros
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.tcsetpgrp
    libc.src.unistd.unlink
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  truncate_test
  SUITE
    libc_unistd_unittests
  SRCS
    truncate_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.read
    libc.src.unistd.truncate
    libc.src.unistd.unlink
    libc.src.unistd.write
    libc.src.__support.CPP.string_view
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  unlink_test
  SUITE
    libc_unistd_unittests
  SRCS
    unlink_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.unistd.unlink
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  unlinkat_test
  SUITE
    libc_unistd_unittests
  SRCS
    unlinkat_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.src.errno.errno
    libc.src.fcntl.open
    libc.src.fcntl.openat
    libc.src.unistd.close
    libc.src.unistd.unlinkat
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  usleep_test
  SUITE
    libc_unistd_unittests
  SRCS
    usleep_test.cpp
  DEPENDS
    libc.hdr.time_macros
    libc.hdr.types.struct_timespec
    libc.src.__support.time.clock_gettime
    libc.src.unistd.usleep
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  gethostname_test
  SUITE
    libc_unistd_unittests
  SRCS
    gethostname_test.cpp
  DEPENDS
    libc.src.unistd.gethostname
    libc.src.errno.errno
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  getpagesize_test
  SUITE
    libc_unistd_unittests
  SRCS
    getpagesize_test.cpp
  DEPENDS
    libc.src.unistd.getpagesize
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  getegid_test
  SUITE
    libc_unistd_unittests
  SRCS
    getegid_test.cpp
  DEPENDS
    libc.src.unistd.getegid
)

add_libc_test(
  getgid_test
  SUITE
    libc_unistd_unittests
  SRCS
    getgid_test.cpp
  DEPENDS
    libc.src.unistd.getgid
)

add_libc_test(
  getpid_test
  SUITE
    libc_unistd_unittests
  SRCS
    getpid_test.cpp
  DEPENDS
    libc.src.unistd.getpid
)

add_libc_test(
  getpgid_test
  SUITE
    libc_unistd_unittests
  SRCS
    getpgid_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.src.unistd.getpgid
    libc.src.unistd.getpid
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  getpgrp_test
  SUITE
    libc_unistd_unittests
  SRCS
    getpgrp_test.cpp
  DEPENDS
    libc.src.unistd.getpgid
    libc.src.unistd.getpgrp
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  getppid_test
  SUITE
    libc_unistd_unittests
  SRCS
    getppid_test.cpp
  DEPENDS
    libc.src.unistd.getppid
)

add_libc_test(
  getsid_test
  SUITE
    libc_unistd_unittests
  SRCS
    getsid_test.cpp
  DEPENDS
    libc.src.unistd.getsid
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  getuid_test
  SUITE
    libc_unistd_unittests
  SRCS
    getuid_test.cpp
  DEPENDS
    libc.src.unistd.getuid
)

add_libc_test(
  isatty_test
  SUITE
    libc_unistd_unittests
  SRCS
    isatty_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.src.unistd.isatty
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.src.errno.errno
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  geteuid_test
  SUITE
    libc_unistd_unittests
  SRCS
    geteuid_test.cpp
  DEPENDS
    libc.src.unistd.geteuid
)

add_libc_test(
  syscall_test
  SUITE
    libc_unistd_unittests
  SRCS
    syscall_test.cpp
  DEPENDS
    libc.hdr.sys_stat_macros
    libc.include.unistd
    libc.hdr.fcntl_macros
    libc.include.sys_syscall
    libc.src.errno.errno
    libc.src.unistd.__llvm_libc_syscall
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)


add_libc_test(
  confstr_test
  SUITE
    libc_unistd_unittests
  SRCS
    confstr_test.cpp
  DEPENDS
    libc.hdr.unistd_macros
    libc.hdr.errno_macros
    libc.hdr.types.size_t
    libc.src.unistd.confstr
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

if(LIBC_TARGET_OS_IS_LINUX)
  # Compile the real search implementation against controlled exec, environment,
  # and allocation boundaries, without replacing the process running the tests.
  add_libc_test(
    execvp_test
    SUITE
      libc_unistd_unittests
    SRCS
      execvp_test.cpp
      ${LIBC_SOURCE_DIR}/src/unistd/linux/execvp.cpp
    DEPENDS
      libc.src.__support.CPP.stringstream
      libc.src.__support.common
      libc.src.__support.libc_errno
      libc.src.errno.errno
  )

  set(sysconf_test_modes full)
  if(NOT LLVM_LIBC_FULL_BUILD)
    list(PREPEND sysconf_test_modes overlay)
  endif()
  foreach(mode IN LISTS sysconf_test_modes)
    foreach(thread_mode platform single)
      string(TOUPPER ${thread_mode} thread_mode_upper)
      set(sysconf_test_options
        -include ${CMAKE_CURRENT_SOURCE_DIR}/sysconf_test_syscall.h
        -ULIBC_THREAD_MODE
        -DLIBC_THREAD_MODE=LIBC_THREAD_MODE_${thread_mode_upper})
      if(mode STREQUAL "full")
        list(APPEND sysconf_test_options -DLIBC_FULL_BUILD)
      endif()
      add_libc_test(
        sysconf_${mode}_${thread_mode}_test
        SUITE
          libc_unistd_unittests
        SRCS
          sysconf_limits_test.cpp
          sysconf_cpu_test.cpp
          ${LIBC_SOURCE_DIR}/src/unistd/linux/sysconf.cpp
        HDRS
          sysconf_test_syscall.h
          sysconf_cpu_test_syscall.h
        COMPILE_OPTIONS
          ${sysconf_test_options}
        DEPENDS
          libc.hdr.stdint_proxy
          libc.hdr.sys_resource_macros
          libc.hdr.unistd_macros
          libc.hdr.limits_macros
          libc.hdr.pthread_macros
          libc.hdr.signal_macros
          libc.hdr.stdio_macros
          libc.hdr.types.off_t
          libc.src.errno.errno
          libc.src.__support.macros.attributes
          libc.src.__support.CPP.atomic
          libc.src.__support.CPP.string_view
          libc.src.__support.OSUtil.linux.auxv
          libc.src.__support.OSUtil.linux.sysinfo
          libc.src.__support.OSUtil.linux.syscall_wrappers.prlimit
          libc.src.__support.OSUtil.linux.syscall_wrappers.sysinfo
      )
    endforeach()
  endforeach()
endif()

add_libc_test(
  sysconf_test
  SUITE
    libc_unistd_unittests
  SRCS
    sysconf_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.src.errno.errno
    libc.include.unistd
    libc.src.unistd.sysconf
)

add_libc_test(
  fpathconf_test
  SUITE
    libc_unistd_unittests
  SRCS
    fpathconf_test.cpp
  DEPENDS
    libc.hdr.limits_macros
    libc.hdr.unistd_macros
    libc.hdr.sys_stat_macros
    libc.src.unistd.fpathconf
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

foreach(provider IN ITEMS enabled disabled)
  set(fallocate_query_options)
  if(provider STREQUAL "enabled")
    list(APPEND fallocate_query_options -DLIBC_HAS_POSIX_FALLOCATE)
  endif()
  add_libc_test(
    fallocate_query_${provider}_test
    SUITE libc_unistd_unittests
    SRCS fallocate_query_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.fcntl_macros
      libc.src.__support.error_or
      libc.src.__support.OSUtil.linux.stat.kernel_statx_types
      libc.src.__support.OSUtil.linux.syscall_wrappers.close
      libc.src.__support.OSUtil.linux.syscall_wrappers.fstatfs
      libc.src.__support.OSUtil.linux.syscall_wrappers.open
      libc.src.__support.OSUtil.linux.syscall_wrappers.statx
      libc.src.errno.errno
    COMPILE_OPTIONS ${fallocate_query_options}
  )
endforeach()

add_libc_test(
  pathconf_utils_test
  SUITE
    libc_unistd_unittests
  SRCS
    pathconf_utils_test.cpp
  DEPENDS
    libc.hdr.limits_macros
    libc.hdr.unistd_macros
    libc.src.unistd.linux.pathconf_utils
    libc.test.UnitTest.ErrnoCheckingTest
)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    lockf_syscall_test
    SUITE libc_unistd_unittests
    SRCS lockf_syscall_test.cpp
    DEPENDS
      libc.hdr.errno_macros libc.hdr.fcntl_macros
      libc.hdr.unistd_macros libc.hdr.types.off_t
      libc.hdr.types.struct_flock libc.src.__support.CPP.limits
      libc.src.errno.errno
  )
  add_libc_test(
    lockf_test
    SUITE libc_unistd_unittests
    SRCS lockf_test.cpp ${LIBC_SOURCE_DIR}/src/unistd/lockf.cpp
    DEPENDS
      libc.hdr.errno_macros libc.hdr.fcntl_macros
      libc.hdr.unistd_macros libc.hdr.sys_stat_macros
      libc.hdr.types.struct_flock libc.src.errno.errno
      libc.src.fcntl.fcntl libc.src.fcntl.open
      libc.src.unistd.getpid libc.src.unistd.close
      libc.src.unistd.lseek libc.src.unistd.unlink
  )
endif()

add_libc_test(
  pathconf_test
  SUITE
    libc_unistd_unittests
  SRCS
    pathconf_test.cpp
  DEPENDS
    libc.hdr.limits_macros
    libc.hdr.unistd_macros
    libc.hdr.sys_stat_macros
    libc.src.unistd.pathconf
    libc.src.fcntl.open
    libc.src.unistd.close
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  getopt_test
  SUITE
    libc_unistd_unittests
  SRCS
    getopt_test.cpp
  DEPENDS
    libc.src.unistd.getopt
    libc.src.__support.CPP.array
    libc.src.stdio.fopencookie
    libc.src.stdio.fflush
)

add_libc_test(
  getopt_long_test
  SUITE libc_unistd_unittests
  SRCS
    getopt_long_test.cpp
    ${LIBC_SOURCE_DIR}/src/getopt/getopt_long.cpp
    ${LIBC_SOURCE_DIR}/src/getopt/getopt_long_only.cpp
  DEPENDS
    libc.src.unistd.getopt
    libc.src.stdlib.getenv
    libc.src.stdlib.setenv
    libc.src.stdlib.unsetenv
)

add_libc_test(
  getentropy_test
  SUITE
    libc_unistd_unittests
  SRCS
    getentropy_test.cpp
  DEPENDS
    libc.src.unistd.getentropy
    libc.src.errno.errno
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    getentropy_syscall_test
    SUITE libc_unistd_unittests
    SRCS getentropy_syscall_test.cpp
    DEPENDS
      libc.src.__support.OSUtil.linux.syscall_wrappers.getrandom
      libc.src.__support.libc_errno
  )
endif()

if(LLVM_LIBC_FULL_BUILD)
  add_libc_test(
    _exit_test
    SUITE
      libc_unistd_unittests
    SRCS
      _exit_test.cpp
    DEPENDS
      libc.include.unistd
      libc.src.unistd._exit
  )
endif()

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    nice_syscall_test
    SUITE libc_unistd_unittests
    SRCS nice_syscall_test.cpp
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

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    getdomainname_test
    SUITE libc_unistd_unittests
    SRCS getdomainname_test.cpp ${LIBC_SOURCE_DIR}/src/unistd/linux/getdomainname.cpp
    DEPENDS libc.src.sys.utsname.uname libc.src.errno.errno
  )
endif()

add_libc_test(daemon_test SUITE libc_unistd_unittests
  SRCS daemon_test.cpp ${LIBC_SOURCE_DIR}/src/unistd/daemon.cpp
  DEPENDS libc.src.unistd.fork libc.src.unistd._exit libc.src.unistd.setsid
    libc.src.unistd.chdir libc.src.unistd.dup2 libc.src.sys.stat.fstat
    libc.src.sys.sysmacros.makedev libc.src.unistd.pipe libc.src.unistd.close
    libc.src.unistd.read libc.src.unistd.write libc.src.unistd.getpid
    libc.src.unistd.getsid libc.src.sys.wait.waitpid libc.src.errno.errno
    libc.src.__support.OSUtil.linux.syscall_wrappers.open
    libc.src.__support.OSUtil.linux.syscall_wrappers.close)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    execvpe_test
    SUITE libc_unistd_unittests
    SRCS execvpe_test.cpp ${LIBC_SOURCE_DIR}/src/unistd/linux/execvpe.cpp
    DEPENDS
      libc.src.__support.CPP.stringstream
      libc.src.__support.common
      libc.src.__support.libc_errno
      libc.src.errno.errno
  )
endif()

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    get_current_dir_name_test
    SUITE libc_unistd_unittests
    SRCS get_current_dir_name_test.cpp ${LIBC_SOURCE_DIR}/src/unistd/linux/get_current_dir_name.cpp
    DEPENDS
      libc.hdr.errno_macros libc.hdr.fcntl_macros libc.hdr.types.struct_dirent
      libc.hdr.func.malloc libc.hdr.func.realloc libc.hdr.func.free
      libc.src.__support.OSUtil.osutil libc.src.__support.common
      libc.src.errno.errno libc.src.sys.stat.fstat libc.src.sys.stat.fstatat
      libc.src.string.memory_utils.inline_memcpy libc.src.string.memory_utils.inline_memmove
      libc.include.sys_syscall
  )
endif()

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(descriptor_range_test SUITE libc_unistd_unittests
    SRCS descriptor_range_test.cpp
    DEPENDS libc.src.unistd.close_range libc.src.unistd.closefrom
      libc.src.unistd.getdtablesize libc.src.sys.resource.getrlimit
      libc.src.__support.OSUtil.osutil libc.src.errno.errno
      libc.hdr.fcntl_macros libc.hdr.sys_resource_macros libc.include.sys_syscall)
  add_libc_test(descriptor_failure_test SUITE libc_unistd_unittests
    SRCS descriptor_failure_test.cpp
      ${LIBC_SOURCE_DIR}/src/unistd/linux/getdtablesize.cpp
      ${LIBC_SOURCE_DIR}/src/unistd/linux/closefrom.cpp
    DEPENDS libc.hdr.sys_resource_macros libc.hdr.types.struct_rlimit
      libc.hdr.errno_macros libc.src.__support.common libc.src.errno.errno
      libc.hdr.func.abort)
endif()

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(extended_io_test SUITE libc_unistd_unittests
    SRCS extended_io_test.cpp
    DEPENDS libc.src.sys.uio.preadv libc.src.sys.uio.pwritev
      libc.src.sys.uio.preadv2 libc.src.sys.uio.pwritev2
      libc.src.unistd.copy_file_range libc.src.fcntl.splice libc.src.fcntl.tee
      libc.src.fcntl.vmsplice libc.src.fcntl.fallocate
      libc.src.__support.OSUtil.osutil libc.src.errno.errno
      libc.hdr.fcntl_macros libc.include.sys_syscall)
endif()

add_libc_test(largefile_test SUITE libc_unistd_unittests
  SRCS largefile_test.cpp
  DEPENDS libc.src.fcntl.open64 libc.src.unistd.close libc.src.unistd.pwrite64 libc.src.unistd.pread64 libc.src.unistd.lseek64 libc.src.unistd.ftruncate64 libc.src.sys.stat.fstat64 libc.src.sys.stat.fstat libc.src.stdio.fopen64 libc.src.stdio.fclose libc.src.stdio.fseeko64 libc.src.stdio.ftello64 libc.src.stdio.fgetpos64 libc.src.stdio.fsetpos64 libc.src.stdio.remove libc.src.sys.resource.getrlimit64 libc.src.sys.resource.getrlimit libc.hdr.fcntl_macros libc.hdr.stdio_macros libc.hdr.sys_resource_macros)
