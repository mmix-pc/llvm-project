if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
endif()

if(LIBC_TARGET_OS STREQUAL "linux" AND LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  add_entrypoint_object(
    futimens
    SRCS linux/mmix/futimens.cpp
    HDRS futimens.h
    DEPENDS
      libc.hdr.types.struct_timespec
      libc.src.__support.OSUtil.linux.syscall_wrappers.utimensat
      libc.src.__support.common
      libc.src.__support.libc_errno
  )
endif()

if(TARGET libc.src.sys.stat.${LIBC_TARGET_OS}.umask)
  add_entrypoint_object(
    umask
    ALIAS
    DEPENDS
      .${LIBC_TARGET_OS}.umask
  )
endif()

add_entrypoint_object(
  chmod
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.chmod
)

add_entrypoint_object(
  fchmodat
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.fchmodat
)

add_entrypoint_object(
  fchmod
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.fchmod
)

add_entrypoint_object(
  fstat
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.fstat
)

add_entrypoint_object(
  fstatat
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.fstatat
)

add_entrypoint_object(
  lstat
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.lstat
)

add_entrypoint_object(
  mkdir
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.mkdir
)

add_entrypoint_object(
  mkdirat
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.mkdirat
)

add_entrypoint_object(
  stat
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.stat
)

add_entrypoint_object(
  utimensat
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.utimensat
)

add_entrypoint_object(
  mknodat
  ALIAS
  DEPENDS .${LIBC_TARGET_OS}.mknodat
)

add_entrypoint_object(
  mknod
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.mknod
)

add_entrypoint_object(
  mkfifo
  SRCS mkfifo.cpp
  HDRS mkfifo.h
  DEPENDS
    libc.hdr.types.mode_t
    libc.hdr.sys_stat_macros
    libc.src.__support.common
    .mknod
)

add_entrypoint_object(
  mkfifoat
  SRCS mkfifoat.cpp
  HDRS mkfifoat.h
  DEPENDS
    libc.hdr.types.mode_t
    libc.hdr.sys_stat_macros
    libc.src.__support.common
    .mknodat
)

if(TARGET libc.src.sys.stat.${LIBC_TARGET_OS}.statx)
  add_entrypoint_object(statx ALIAS DEPENDS .${LIBC_TARGET_OS}.statx)
endif()

add_entrypoint_object(stat64 SRCS stat64.cpp HDRS stat64.h DEPENDS .stat libc.src.__support.common libc.hdr.types.struct_stat64 libc.src.__support.File.large_file)

add_entrypoint_object(fstat64 SRCS fstat64.cpp HDRS fstat64.h DEPENDS .fstat libc.src.__support.common libc.hdr.types.struct_stat64 libc.src.__support.File.large_file)

add_entrypoint_object(fstatat64 SRCS fstatat64.cpp HDRS fstatat64.h DEPENDS .fstatat libc.src.__support.common libc.hdr.types.struct_stat64 libc.src.__support.File.large_file)

add_entrypoint_object(lstat64 SRCS lstat64.cpp HDRS lstat64.h DEPENDS .lstat libc.src.__support.common libc.hdr.types.struct_stat64 libc.src.__support.File.large_file)
