if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
endif()

foreach(name IN ITEMS posix_fallocate posix_fadvise)
  if(TARGET libc.src.fcntl.${LIBC_TARGET_OS}.${name})
    add_entrypoint_object(${name} ALIAS DEPENDS .${LIBC_TARGET_OS}.${name})
  endif()
endforeach()

add_entrypoint_object(
  creat
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.creat
)

add_entrypoint_object(
  fcntl
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.fcntl
)

add_entrypoint_object(
  open
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.open
)

add_entrypoint_object(
  openat
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.openat
)

add_entrypoint_object(readahead ALIAS DEPENDS .${LIBC_TARGET_OS}.readahead)

foreach(name IN ITEMS name_to_handle_at open_by_handle_at)
  if(TARGET libc.src.fcntl.${LIBC_TARGET_OS}.${name})
    add_entrypoint_object(${name} ALIAS DEPENDS .${LIBC_TARGET_OS}.${name})
  endif()
endforeach()

add_entrypoint_object(splice ALIAS DEPENDS .${LIBC_TARGET_OS}.splice)

add_entrypoint_object(tee ALIAS DEPENDS .${LIBC_TARGET_OS}.tee)

add_entrypoint_object(vmsplice ALIAS DEPENDS .${LIBC_TARGET_OS}.vmsplice)

add_entrypoint_object(fallocate ALIAS DEPENDS .${LIBC_TARGET_OS}.fallocate)

add_entrypoint_object(creat64 SRCS creat64.cpp HDRS creat64.h DEPENDS .creat libc.src.__support.common)

add_entrypoint_object(open64 SRCS open64.cpp HDRS open64.h DEPENDS .open libc.src.__support.common libc.hdr.fcntl_macros libc.hdr.types.mode_t)

add_entrypoint_object(openat64 SRCS openat64.cpp HDRS openat64.h DEPENDS .openat libc.src.__support.common libc.hdr.fcntl_macros libc.hdr.types.mode_t)

add_entrypoint_object(fallocate64 SRCS fallocate64.cpp HDRS fallocate64.h DEPENDS .fallocate libc.src.__support.common libc.hdr.types.off64_t)

add_entrypoint_object(posix_fadvise64 SRCS posix_fadvise64.cpp HDRS posix_fadvise64.h DEPENDS .posix_fadvise libc.src.__support.common libc.hdr.types.off64_t)

add_entrypoint_object(posix_fallocate64 SRCS posix_fallocate64.cpp HDRS posix_fallocate64.h DEPENDS .posix_fallocate libc.src.__support.common libc.hdr.types.off64_t)
