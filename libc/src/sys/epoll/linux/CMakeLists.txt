set(epoll_wait_source epoll_wait.cpp)
set(epoll_pwait_source epoll_pwait.cpp)
set(epoll_pwait2_source epoll_pwait2.cpp)
if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  set(epoll_wait_source mmix/epoll_wait.cpp)
  set(epoll_pwait_source mmix/epoll_pwait.cpp)
  set(epoll_pwait2_source mmix/epoll_pwait2.cpp)
  set(mmix_epoll_deps libc.src.signal.linux.mmix.private_signals)
  if(LIBC_MMIX_BUILD_CANCELLATION_WINDOWS)
    list(APPEND mmix_epoll_deps libc.src.__support.threads.linux.mmix.cancellation_point)
    set(mmix_epoll_options -DLIBC_MMIX_CANCELLATION_WINDOWS -fexceptions -funwind-tables)
  endif()
endif()

add_entrypoint_object(
  epoll_create
  SRCS
    epoll_create.cpp
  HDRS
    ../epoll_create.h
  DEPENDS
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  epoll_create1
  SRCS
    epoll_create1.cpp
  HDRS
    ../epoll_create1.h
  DEPENDS
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  epoll_ctl
  SRCS
    epoll_ctl.cpp
  HDRS
    ../epoll_ctl.h
  DEPENDS
    libc.hdr.types.struct_epoll_event
    libc.hdr.sys_epoll_macros
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.errno.errno
)

add_entrypoint_object(
  epoll_wait
  SRCS
    ${epoll_wait_source}
  HDRS
    ../epoll_wait.h
  DEPENDS
    libc.hdr.types.sigset_t
    libc.hdr.types.struct_epoll_event
    libc.hdr.types.struct_timespec
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.__support.macros.sanitizer
    libc.src.errno.errno
    ${mmix_epoll_deps}
  COMPILE_OPTIONS ${mmix_epoll_options}
)

add_entrypoint_object(
  epoll_pwait
  SRCS
    ${epoll_pwait_source}
  HDRS
    ../epoll_pwait.h
  DEPENDS
    libc.hdr.types.sigset_t
    libc.hdr.types.struct_epoll_event
    libc.hdr.types.struct_timespec
    libc.hdr.sys_epoll_macros
    libc.hdr.signal_macros
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.__support.macros.sanitizer
    libc.src.errno.errno
    ${mmix_epoll_deps}
  COMPILE_OPTIONS ${mmix_epoll_options}
)

add_entrypoint_object(
  epoll_pwait2
  SRCS
    ${epoll_pwait2_source}
  HDRS
    ../epoll_pwait2.h
  DEPENDS
    libc.hdr.types.sigset_t
    libc.hdr.types.struct_epoll_event
    libc.hdr.types.struct_timespec
    libc.hdr.sys_epoll_macros
    libc.hdr.signal_macros
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.__support.macros.sanitizer
    libc.src.errno.errno
    ${mmix_epoll_deps}
  COMPILE_OPTIONS ${mmix_epoll_options}
)
