foreach(name close read write pread pwrite fdatasync fsync sleep usleep)
  set(${name}_source ${name}.cpp)
endforeach()
if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  set(close_source mmix/close.cpp)
  set(pwrite_source mmix/pwrite.cpp)
  set(mmix_pwrite_dependencies libc.hdr.types.struct_iovec)
  if(LIBC_MMIX_BUILD_CANCELLATION_WINDOWS)
    set(mmix_pwrite_options -DLIBC_MMIX_CANCELLATION_WINDOWS)
  endif()
  include(${LIBC_SOURCE_DIR}/config/linux/mmix/CancellationPoints.cmake)
  mmix_select_cancellation_points(close read write pread fdatasync fsync sleep usleep)
  include(${CMAKE_CURRENT_SOURCE_DIR}/mmix/ProcessOperations.cmake)
else()
  foreach(name setuid setgid seteuid setegid setreuid setregid setresuid setresgid)
    set(${name}_source ${name}.cpp)
  endforeach()
endif()

if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  add_entrypoint_object(
    pause
    SRCS mmix/pause.cpp
    HDRS ../pause.h
    DEPENDS
      libc.hdr.signal_macros
      libc.hdr.types.sigset_t
      libc.include.sys_syscall
      libc.src.__support.OSUtil.osutil
      libc.src.signal.sigsuspend
      libc.src.errno.errno
    COMPILE_OPTIONS ${mmix_cancellation_options}
  )
  add_entrypoint_object(
    posix_close
    SRCS mmix/posix_close.cpp
    HDRS ../posix_close.h
    DEPENDS libc.src.unistd.close libc.src.errno.errno
    COMPILE_OPTIONS ${mmix_cancellation_options}
  )
endif()

add_entrypoint_object(
  getlogin_r
  SRCS getlogin_r.cpp
  HDRS ../getlogin_r.h
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.limits_macros
    libc.hdr.types.size_t
    libc.src.__support.common
    libc.src.errno.errno
    libc.src.unistd.ttyname_r
    libc.src.utmp.utmp_engine
)
add_entrypoint_object(
  getlogin
  SRCS getlogin.cpp
  HDRS ../getlogin.h
  DEPENDS
    libc.hdr.utmp_macros
    libc.src.__support.common
    libc.src.errno.errno
    libc.src.unistd.getlogin_r
)

foreach(kind uid gid)
  add_entrypoint_object(
    getres${kind}
    SRCS getres${kind}.cpp
    HDRS ../getres${kind}.h
    DEPENDS
      libc.hdr.types.${kind}_t
      libc.include.sys_syscall
      libc.src.__support.OSUtil.osutil
      libc.src.errno.errno
  )
  add_entrypoint_object(
    setres${kind}
    SRCS ${setres${kind}_source}
    HDRS ../setres${kind}.h
    DEPENDS
      libc.hdr.types.${kind}_t
      libc.include.sys_syscall
      libc.src.__support.OSUtil.osutil
      libc.src.errno.errno
      ${mmix_credential_dependencies}
  )
endforeach()

add_entrypoint_object(
  fchownat
  SRCS fchownat.cpp
  HDRS ../fchownat.h
  DEPENDS
    libc.hdr.types.uid_t
    libc.hdr.types.gid_t
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  fdatasync
  SRCS ${fdatasync_source}
  HDRS ../fdatasync.h
  DEPENDS
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options}
)

add_entrypoint_object(
  alarm
  SRCS
    alarm.cpp
  HDRS
    ../alarm.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.alarm
    libc.src.__support.common
    libc.src.__support.macros.config
)

add_entrypoint_object(
  access
  SRCS
    access.cpp
  HDRS
    ../access.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.access
    libc.src.errno.errno
)

add_entrypoint_object(
  chdir
  SRCS
    chdir.cpp
  HDRS
    ../chdir.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.chdir
    libc.src.errno.errno
)

add_entrypoint_object(
  chown
  SRCS
    chown.cpp
  HDRS
    ../chown.h
  DEPENDS
    libc.hdr.fcntl_macros
    libc.hdr.types.uid_t
    libc.hdr.types.gid_t
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  chroot
  SRCS
    chroot.cpp
  HDRS
    ../chroot.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.chroot
    libc.src.errno.errno
)

add_entrypoint_object(
  close
  SRCS
    ${close_source}
  HDRS
    ../close.h
  DEPENDS
    libc.include.unistd
    libc.src.__support.OSUtil.linux.syscall_wrappers.close
    libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options}
)

add_entrypoint_object(
  dup
  SRCS
    dup.cpp
  HDRS
    ../dup.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.dup
    libc.src.errno.errno
)

add_entrypoint_object(
  dup2
  SRCS
    dup2.cpp
  HDRS
    ../dup2.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.dup2
    libc.src.errno.errno
)

add_entrypoint_object(
  dup3
  SRCS
    dup3.cpp
  HDRS
    ../dup3.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.dup3
    libc.src.errno.errno
)

add_entrypoint_object(
  faccessat
  SRCS
    faccessat.cpp
  HDRS
    ../faccessat.h
  DEPENDS
    libc.hdr.fcntl_macros
    libc.src.__support.OSUtil.linux.syscall_wrappers.faccessat
    libc.src.errno.errno
)

add_entrypoint_object(
  fchdir
  SRCS
    fchdir.cpp
  HDRS
    ../fchdir.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.fchdir
    libc.src.errno.errno
)

add_entrypoint_object(
  fchown
  SRCS
    fchown.cpp
  HDRS
    ../fchown.h
  DEPENDS
    libc.hdr.types.uid_t
    libc.hdr.types.gid_t
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

set(fork_source fork.cpp)
set(fork_extra_deps "")
if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  set(fork_source mmix/fork.cpp)
  include(${CMAKE_CURRENT_SOURCE_DIR}/mmix/MinimalFork.cmake)
  if(LIBC_MMIX_BUILD_SHARED_LIBC)
    list(APPEND fork_extra_deps libc.src.dlfcn.linux.mmix.loading)
  endif()
  if(LIBC_MMIX_BUILD_COORDINATED_FORK)
    set(fork_source mmix/coordinated_fork.cpp)
    list(APPEND fork_extra_deps libc.src.__support.threads.linux.mmix.fork_runtime)
  endif()
  list(APPEND fork_extra_deps
    libc.src.__support.threads.linux.mmix.fork_transport
    libc.src.__support.OSUtil.linux.syscall_wrappers.rt_sigprocmask
    libc.src.__support.threads.linux.mmix.process_operation_h)
endif()
add_entrypoint_object(
  fork
  SRCS
    ${fork_source}
  HDRS
    ../fork.h
  DEPENDS
    libc.hdr.types.pid_t
    libc.hdr.fcntl_macros
    libc.hdr.signal_macros
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.threads.fork_callbacks
    libc.src.__support.OSUtil.osutil
    libc.src.__support.threads.thread
    libc.src.errno.errno
    libc.src.__support.threads.identifier
    ${fork_extra_deps}
)

add_entrypoint_object(
  fpathconf
  SRCS
    fpathconf.cpp
  HDRS
    ../fpathconf.h
  DEPENDS
    libc.include.unistd
    libc.hdr.types.struct_statfs
    libc.src.__support.OSUtil.linux.syscall_wrappers.fstatfs
    libc.src.errno.errno
    libc.src.unistd.linux.pathconf_utils
    libc.src.unistd.linux.fallocate_query
)

add_entrypoint_object(
  execle
  SRCS
    execle.cpp
  HDRS
    ../execle.h
  DEPENDS
    libc.src.unistd.exec_args
    libc.src.unistd.execve
    libc.src.__support.common
)

add_entrypoint_object(
  execv
  SRCS
    execv.cpp
  HDRS
    ../execv.h
  DEPENDS
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
    libc.src.unistd.environ
)

add_entrypoint_object(
  execve
  SRCS
    execve.cpp
  HDRS
    ../execve.h
  DEPENDS
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_header_library(
  exec_path
  HDRS exec_path.h
  DEPENDS
    libc.src.__support.CPP.stringstream
    libc.src.__support.common
    libc.src.__support.libc_errno
    libc.src.stdlib.malloc
    libc.src.stdlib.free
    libc.src.stdlib.getenv
    libc.src.unistd.execve
)
add_entrypoint_object(
  execvp
  SRCS execvp.cpp
  HDRS ../execvp.h
  DEPENDS .exec_path libc.src.unistd.environ
)
add_entrypoint_object(
  execvpe
  SRCS execvpe.cpp
  HDRS ../execvpe.h
  DEPENDS .exec_path
)

add_entrypoint_object(
  fexecve
  SRCS
    fexecve.cpp
  HDRS
    ../fexecve.h
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.fcntl_macros
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.__support.common
    libc.src.__support.macros.config
    libc.src.errno.errno
)

add_entrypoint_object(
  fsync
  SRCS
    ${fsync_source}
  HDRS
    ../fsync.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.fsync
    libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options}
)

add_entrypoint_object(
  ftruncate
  SRCS
    ftruncate.cpp
  HDRS
    ../ftruncate.h
  DEPENDS
    libc.hdr.types.off_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.ftruncate
    libc.src.errno.errno
)

add_entrypoint_object(
  getcwd
  SRCS
    getcwd.cpp
  HDRS
    ../getcwd.h
  DEPENDS
    libc.hdr.types.size_t
    libc.hdr.types.ssize_t
    libc.src.__support.common
    libc.src.__support.CPP.optional
    libc.src.__support.macros.config
    libc.src.__support.OSUtil.linux.syscall_wrappers.getcwd
    libc.src.errno.errno
    libc.src.string.allocating_string_utils
)

add_entrypoint_object(
  getegid
  SRCS
    getegid.cpp
  HDRS
    ../getegid.h
  DEPENDS
    libc.hdr.types.gid_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.getegid
)

add_entrypoint_object(
  gethostid
  SRCS
    gethostid.cpp
  HDRS
    ../gethostid.h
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
)

add_entrypoint_object(
  gethostname
  SRCS
    gethostname.cpp
  HDRS
    ../gethostname.h
  DEPENDS
    libc.hdr.types.size_t
    libc.hdr.types.struct_utsname
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
    libc.src.string.string_utils
)

add_entrypoint_object(
  getpagesize
  SRCS
    getpagesize.cpp
  HDRS
    ../getpagesize.h
  DEPENDS
    libc.src.__support.OSUtil.linux.auxv
)

add_entrypoint_object(
  geteuid
  SRCS
    geteuid.cpp
  HDRS
    ../geteuid.h
  DEPENDS
    libc.hdr.types.uid_t
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
)

add_entrypoint_object(
  getpgid
  SRCS
    getpgid.cpp
  HDRS
    ../getpgid.h
  DEPENDS
    libc.hdr.types.pid_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.getpgid
    libc.src.errno.errno
)

add_entrypoint_object(
  getpgrp
  SRCS
    getpgrp.cpp
  HDRS
    ../getpgrp.h
  DEPENDS
    libc.hdr.types.pid_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.getpgid
)

add_entrypoint_object(
  getpid
  SRCS
    getpid.cpp
  HDRS
    ../getpid.h
  DEPENDS
    libc.hdr.types.pid_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.getpid
)

add_entrypoint_object(
  getppid
  SRCS
    getppid.cpp
  HDRS
    ../getppid.h
  DEPENDS
    libc.hdr.types.pid_t
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
)

add_entrypoint_object(
  getsid
  SRCS
    getsid.cpp
  HDRS
    ../getsid.h
  DEPENDS
    libc.hdr.types.pid_t
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  getgid
  SRCS
    getgid.cpp
  HDRS
    ../getgid.h
  DEPENDS
    libc.hdr.types.gid_t
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
)

add_entrypoint_object(
  getuid
  SRCS
    getuid.cpp
  HDRS
    ../getuid.h
  DEPENDS
    libc.hdr.types.uid_t
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
)

add_entrypoint_object(
  isatty
  SRCS
    isatty.cpp
  HDRS
    ../isatty.h
  DEPENDS
    libc.hdr.unistd_macros
    libc.include.unistd
    libc.hdr.sys_ioctl_macros
    libc.src.__support.OSUtil.linux.syscall_wrappers.ioctl
    libc.src.errno.errno
)

add_entrypoint_object(
  link
  SRCS
    link.cpp
  HDRS
    ../link.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.link
    libc.src.errno.errno
)

add_entrypoint_object(
  linkat
  SRCS
    linkat.cpp
  HDRS
    ../linkat.h
  DEPENDS
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  lseek
  SRCS
    lseek.cpp
  HDRS
    ../lseek.h
  DEPENDS
    libc.hdr.types.off_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.lseek
    libc.src.errno.errno
)

add_entrypoint_object(
  pathconf
  SRCS
    pathconf.cpp
  HDRS
    ../pathconf.h
  DEPENDS
    libc.include.unistd
    libc.hdr.types.struct_statfs
    libc.src.__support.OSUtil.linux.syscall_wrappers.statfs
    libc.src.errno.errno
    libc.src.unistd.linux.pathconf_utils
    libc.src.unistd.linux.fallocate_query
)

if("pathconf" IN_LIST TARGET_ENTRYPOINT_NAME_LIST OR
   "fpathconf" IN_LIST TARGET_ENTRYPOINT_NAME_LIST)
  set(fallocate_query_options)
  if("posix_fallocate" IN_LIST TARGET_ENTRYPOINT_NAME_LIST)
    list(APPEND fallocate_query_options -DLIBC_HAS_POSIX_FALLOCATE)
  endif()
  add_object_library(
    fallocate_query
    SRCS fallocate_query.cpp
    HDRS fallocate_query.h
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.fcntl_macros
      libc.src.__support.error_or
      libc.src.__support.OSUtil.linux.stat.kernel_statx_types
      libc.src.__support.OSUtil.linux.syscall_wrappers.close
      libc.src.__support.OSUtil.linux.syscall_wrappers.fstatfs
      libc.src.__support.OSUtil.linux.syscall_wrappers.open
      libc.src.__support.OSUtil.linux.syscall_wrappers.statx
    COMPILE_OPTIONS ${fallocate_query_options}
  )
  add_object_library(
    pathconf_utils
    SRCS
      pathconf_utils.cpp
    HDRS
      pathconf_utils.h
    DEPENDS
      libc.hdr.limits_macros
      libc.hdr.unistd_macros
      libc.src.errno.errno
      libc.hdr.types.struct_statfs
  )
endif()

add_entrypoint_object(
  pipe
  SRCS
    pipe.cpp
  HDRS
    ../pipe.h
  DEPENDS
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  pipe2
  SRCS
    pipe2.cpp
  HDRS
    ../pipe2.h
  DEPENDS
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  pread
  SRCS
    ${pread_source}
  HDRS
    ../pread.h
  DEPENDS
    libc.hdr.types.off_t
    libc.hdr.types.size_t
    libc.hdr.types.ssize_t
    libc.hdr.fcntl_macros
    libc.hdr.stdint_proxy
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.__support.macros.sanitizer
    libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options}
)

add_entrypoint_object(
  pwrite
  SRCS
    ${pwrite_source}
  HDRS
    ../pwrite.h
  DEPENDS
    libc.hdr.types.off_t
    libc.hdr.types.size_t
    libc.hdr.types.ssize_t
    libc.hdr.fcntl_macros
    libc.hdr.stdint_proxy
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
    ${mmix_pwrite_dependencies}
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_pwrite_options} ${mmix_cancellation_options}
)

add_entrypoint_object(
  read
  SRCS
    ${read_source}
  HDRS
    ../read.h
  DEPENDS
    libc.hdr.types.size_t
    libc.hdr.types.ssize_t
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.src.__support.OSUtil.linux.syscall_wrappers.read
    libc.src.__support.macros.sanitizer
    libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options}
)

add_entrypoint_object(
  rmdir
  SRCS
    rmdir.cpp
  HDRS
    ../rmdir.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.rmdir
    libc.src.errno.errno
)

add_entrypoint_object(
  readlink
  SRCS
    readlink.cpp
  HDRS
    ../readlink.h
  DEPENDS
    libc.hdr.types.size_t
    libc.hdr.types.ssize_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.readlink
    libc.src.errno.errno
)

add_entrypoint_object(
  readlinkat
  SRCS
    readlinkat.cpp
  HDRS
    ../readlinkat.h
  DEPENDS
    libc.hdr.types.size_t
    libc.hdr.types.ssize_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.readlinkat
    libc.src.errno.errno
)

add_entrypoint_object(
  setgid
  SRCS
    ${setgid_source}
  HDRS
    ../setgid.h
  DEPENDS
    libc.hdr.types.gid_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.setgid
    ${mmix_credential_dependencies}
    libc.src.errno.errno
)

add_entrypoint_object(
  setpgid
  SRCS
    setpgid.cpp
  HDRS
    ../setpgid.h
  DEPENDS
    libc.hdr.types.pid_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.setpgid
    libc.src.errno.errno
)

add_entrypoint_object(
  setregid
  SRCS
    ${setregid_source}
  HDRS
    ../setregid.h
  DEPENDS
    libc.hdr.types.gid_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.setregid
    ${mmix_credential_dependencies}
    libc.src.errno.errno
)

add_entrypoint_object(
  setreuid
  SRCS
    ${setreuid_source}
  HDRS
    ../setreuid.h
  DEPENDS
    libc.hdr.types.uid_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.setreuid
    ${mmix_credential_dependencies}
    libc.src.errno.errno
)

add_entrypoint_object(
  setsid
  SRCS
    setsid.cpp
  HDRS
    ../setsid.h
  DEPENDS
    libc.hdr.types.pid_t
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
)

add_entrypoint_object(
  setuid
  SRCS
    ${setuid_source}
  HDRS
    ../setuid.h
  DEPENDS
    libc.hdr.types.uid_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.setuid
    ${mmix_credential_dependencies}
    libc.src.errno.errno
)

add_entrypoint_object(
  sleep
  SRCS
    ${sleep_source}
  HDRS
    ../sleep.h
  DEPENDS
    libc.hdr.types.struct_timespec
    libc.hdr.types.time_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.nanosleep
    libc.src.__support.common
    libc.src.__support.macros.config
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options}
)

add_entrypoint_object(
  symlink
  SRCS
    symlink.cpp
  HDRS
    ../symlink.h
  DEPENDS
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  symlinkat
  SRCS
    symlinkat.cpp
  HDRS
    ../symlinkat.h
  DEPENDS
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix" AND
   LIBC_MMIX_BUILD_CANCELLATION_WINDOWS)
  set(raw_syscall_cancellation_dependencies libc.include.sys_syscall
      libc.src.__support.threads.linux.mmix.cancellation_point)
endif()
add_entrypoint_object(
  __llvm_libc_syscall
  SRCS
    syscall.cpp
  HDRS
    ../syscall.h
  DEPENDS
    libc.include.unistd
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
    ${raw_syscall_cancellation_dependencies}
)

add_entrypoint_object(
  sysconf
  SRCS
    sysconf.cpp
  HDRS
    ../sysconf.h
    sysconf_limits.h
    mmix/sysconf_limits.h
  DEPENDS
    libc.hdr.unistd_macros
    libc.hdr.limits_macros
    libc.hdr.pthread_macros
    libc.hdr.signal_macros
    libc.hdr.stdio_macros
    libc.hdr.types.off_t
    libc.hdr.sys_auxv_macros
    libc.hdr.sys_resource_macros
    libc.hdr.types.struct_rlimit
    libc.hdr.types.struct_sysinfo
    libc.src.__support.CPP.atomic
    libc.src.__support.libc_errno
    libc.src.__support.macros.config
    libc.src.__support.OSUtil.linux.sysinfo
    libc.src.__support.OSUtil.linux.auxv
    libc.src.__support.OSUtil.linux.syscall_wrappers.prlimit
    libc.src.__support.OSUtil.linux.syscall_wrappers.sysinfo
)

add_entrypoint_object(
  tcgetpgrp
  SRCS
    tcgetpgrp.cpp
  HDRS
    ../tcgetpgrp.h
  DEPENDS
    libc.hdr.sys_ioctl_macros
    libc.hdr.types.pid_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.ioctl
    libc.src.errno.errno
)

add_entrypoint_object(
  tcsetpgrp
  SRCS
    tcsetpgrp.cpp
  HDRS
    ../tcsetpgrp.h
  DEPENDS
    libc.hdr.sys_ioctl_macros
    libc.hdr.types.pid_t
    libc.src.__support.OSUtil.linux.syscall_wrappers.ioctl
    libc.src.errno.errno
)

add_entrypoint_object(
  truncate
  SRCS
    truncate.cpp
  HDRS
    ../truncate.h
  DEPENDS
    libc.hdr.types.off_t
    libc.hdr.fcntl_macros
    libc.hdr.stdint_proxy
    libc.include.unistd
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  unlink
  SRCS
    unlink.cpp
  HDRS
    ../unlink.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.unlink
    libc.src.errno.errno
)

add_entrypoint_object(
  unlinkat
  SRCS
    unlinkat.cpp
  HDRS
    ../unlinkat.h
  DEPENDS
    libc.src.__support.OSUtil.linux.syscall_wrappers.unlinkat
    libc.src.errno.errno
)

add_entrypoint_object(
  usleep
  SRCS
    ${usleep_source}
  HDRS
    ../usleep.h
  DEPENDS
    libc.hdr.types.useconds_t
    libc.hdr.types.struct_timespec
    libc.src.__support.OSUtil.linux.syscall_wrappers.nanosleep
    libc.src.__support.common
    libc.src.__support.libc_errno
    libc.src.__support.macros.config
    libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options}
)

add_entrypoint_object(
  write
  SRCS
    ${write_source}
  HDRS
    ../write.h
  DEPENDS
    libc.hdr.types.size_t
    libc.hdr.types.ssize_t
    libc.hdr.fcntl_macros
    libc.include.unistd
    libc.src.__support.OSUtil.linux.syscall_wrappers.write
    libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options}
)

if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  include(${CMAKE_CURRENT_SOURCE_DIR}/mmix/TerminalNames.cmake)
  include(${CMAKE_CURRENT_SOURCE_DIR}/mmix/Vfork.cmake)
endif()

add_entrypoint_object(
  getentropy
  SRCS
    getentropy.cpp
  HDRS
    ../getentropy.h
  DEPENDS
    libc.hdr.types.size_t
    libc.hdr.types.ssize_t
    libc.hdr.errno_macros
    libc.src.__support.OSUtil.linux.syscall_wrappers.getrandom
    libc.src.errno.errno
)

add_entrypoint_object(
  sync
  SRCS
    sync.cpp
  HDRS
    ../sync.h
  DEPENDS
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
)

add_entrypoint_object(
  lchown
  SRCS
    lchown.cpp
  HDRS
    ../lchown.h
  DEPENDS
    libc.src.__support.common
    libc.src.__support.macros.config
    libc.hdr.types.uid_t
    libc.hdr.types.gid_t
    libc.hdr.fcntl_macros
    libc.src.__support.OSUtil.osutil
    libc.src.__support.libc_errno
)
foreach(name seteuid setegid getgroups)
  set(source ${name}.cpp)
  set(extra_deps "")
  if(DEFINED ${name}_source)
    set(source ${${name}_source})
    set(extra_deps ${mmix_credential_dependencies})
  endif()
  add_entrypoint_object(
    ${name}
    SRCS ${source}
    HDRS ../${name}.h
    DEPENDS
      libc.hdr.types.uid_t
      libc.hdr.types.gid_t
      libc.include.sys_syscall
      libc.src.__support.OSUtil.osutil
      libc.src.__support.common
      libc.src.__support.libc_errno
      ${extra_deps}
  )
endforeach()

add_entrypoint_object(
  nice
  SRCS
    nice.cpp
  HDRS
    ../nice.h
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.sys_resource_macros
    libc.src.__support.OSUtil.linux.syscall_wrappers.getpriority
    libc.src.__support.OSUtil.linux.syscall_wrappers.setpriority
    libc.src.__support.common
    libc.src.__support.macros.config
    libc.src.errno.errno
)

add_entrypoint_object(
  getdomainname
  SRCS getdomainname.cpp
  HDRS ../getdomainname.h
  DEPENDS
    libc.hdr.types.size_t
    libc.src.errno.errno
    libc.src.sys.utsname.uname
)

add_entrypoint_object(
  syncfs
  SRCS syncfs.cpp
  HDRS ../syncfs.h
  DEPENDS
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  sethostname
  SRCS sethostname.cpp
  HDRS ../sethostname.h
  DEPENDS
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
    libc.hdr.types.size_t
)

add_entrypoint_object(
  vhangup
  SRCS vhangup.cpp
  HDRS ../vhangup.h
  DEPENDS
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_object_library(usershell_internal SRCS usershell.cpp HDRS usershell.h
  DEPENDS libc.hdr.errno_macros libc.hdr.fcntl_macros libc.hdr.sys_mman_macros
    libc.src.__support.OSUtil.linux.syscall_wrappers.open
    libc.src.__support.OSUtil.linux.syscall_wrappers.read
    libc.src.__support.OSUtil.linux.syscall_wrappers.close
    libc.src.__support.OSUtil.linux.syscall_wrappers.mmap
    libc.src.__support.OSUtil.linux.syscall_wrappers.munmap
    libc.src.errno.errno)

add_entrypoint_object(getusershell SRCS getusershell.cpp HDRS ../getusershell.h DEPENDS .usershell_internal)

add_entrypoint_object(setusershell SRCS setusershell.cpp HDRS ../setusershell.h DEPENDS .usershell_internal)

add_entrypoint_object(endusershell SRCS endusershell.cpp HDRS ../endusershell.h DEPENDS .usershell_internal)

add_entrypoint_object(acct SRCS acct.cpp HDRS ../acct.h DEPENDS libc.include.sys_syscall libc.src.__support.OSUtil.osutil libc.src.errno.errno)

add_entrypoint_object(
  get_current_dir_name
  SRCS get_current_dir_name.cpp
  HDRS ../get_current_dir_name.h
  DEPENDS
    libc.hdr.errno_macros libc.hdr.fcntl_macros libc.hdr.types.struct_dirent
    libc.hdr.func.malloc libc.hdr.func.realloc libc.hdr.func.free
    libc.src.__support.OSUtil.osutil libc.src.__support.common
    libc.src.errno.errno libc.src.stdlib.getenv
    libc.src.sys.stat.fstat libc.src.sys.stat.fstatat libc.src.unistd.getcwd
    libc.src.string.memory_utils.inline_memcpy
    libc.src.string.memory_utils.inline_memmove libc.include.sys_syscall
)

add_entrypoint_object(close_range SRCS close_range.cpp HDRS ../close_range.h DEPENDS libc.include.sys_syscall libc.src.__support.OSUtil.osutil libc.src.errno.errno libc.src.__support.common)

add_entrypoint_object(closefrom SRCS closefrom.cpp HDRS ../closefrom.h DEPENDS libc.src.unistd.close_range libc.hdr.func.abort libc.src.__support.common)

add_entrypoint_object(getdtablesize SRCS getdtablesize.cpp HDRS ../getdtablesize.h DEPENDS libc.hdr.errno_macros libc.hdr.sys_resource_macros libc.hdr.types.struct_rlimit libc.src.sys.resource.getrlimit libc.src.errno.errno libc.src.__support.common)

set(copy_file_range_source copy_file_range.cpp)
if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  include(${LIBC_SOURCE_DIR}/config/linux/mmix/CancellationPoints.cmake)
  mmix_select_cancellation_points(copy_file_range)
endif()
add_entrypoint_object(copy_file_range SRCS ${copy_file_range_source} HDRS ../copy_file_range.h
  DEPENDS libc.hdr.types.ssize_t libc.hdr.types.size_t libc.hdr.types.off_t
    libc.hdr.types.struct_iovec libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil libc.src.__support.common libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options})
