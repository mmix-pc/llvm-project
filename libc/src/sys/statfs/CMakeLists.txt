if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
endif()

add_entrypoint_object(
  statfs
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.statfs
)

add_entrypoint_object(
  fstatfs
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.fstatfs
)

add_entrypoint_object(statfs64 SRCS statfs64.cpp HDRS statfs64.h DEPENDS .statfs libc.src.__support.common libc.hdr.types.struct_statfs64 libc.src.__support.File.large_file)

add_entrypoint_object(fstatfs64 SRCS fstatfs64.cpp HDRS fstatfs64.h DEPENDS .fstatfs libc.src.__support.common libc.hdr.types.struct_statfs64 libc.src.__support.File.large_file)
