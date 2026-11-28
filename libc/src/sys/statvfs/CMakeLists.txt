if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
endif()

add_entrypoint_object(
  statvfs
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.statvfs
)

add_entrypoint_object(
  fstatvfs
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.fstatvfs
)

add_entrypoint_object(statvfs64 SRCS statvfs64.cpp HDRS statvfs64.h DEPENDS .statvfs libc.src.__support.common libc.hdr.types.struct_statvfs64 libc.src.__support.File.large_file)

add_entrypoint_object(fstatvfs64 SRCS fstatvfs64.cpp HDRS fstatvfs64.h DEPENDS .fstatvfs libc.src.__support.common libc.hdr.types.struct_statvfs64 libc.src.__support.File.large_file)
