if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
endif()

add_entrypoint_object(
  getpriority
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.getpriority
)

add_entrypoint_object(
  getrlimit
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.getrlimit
)

add_entrypoint_object(
  getrusage
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.getrusage
)

add_entrypoint_object(
  setpriority
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.setpriority
)

add_entrypoint_object(
  setrlimit
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.setrlimit
)

if(LIBC_TARGET_OS_IS_LINUX)
  add_entrypoint_object(
    prlimit
    ALIAS
    DEPENDS .linux.prlimit
  )
endif()

add_entrypoint_object(getrlimit64 SRCS getrlimit64.cpp HDRS getrlimit64.h DEPENDS .getrlimit libc.src.__support.common libc.hdr.types.struct_rlimit64 libc.src.__support.File.large_file)

add_entrypoint_object(setrlimit64 SRCS setrlimit64.cpp HDRS setrlimit64.h DEPENDS .setrlimit libc.src.__support.common libc.hdr.types.struct_rlimit64 libc.src.__support.File.large_file)

add_entrypoint_object(prlimit64 SRCS prlimit64.cpp HDRS prlimit64.h DEPENDS .prlimit libc.src.__support.common libc.hdr.types.struct_rlimit64 libc.src.__support.File.large_file)
