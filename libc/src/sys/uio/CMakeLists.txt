if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
endif()

add_entrypoint_object(
  writev
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.writev
)

add_entrypoint_object(
  readv
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.readv
)

add_entrypoint_object(preadv ALIAS DEPENDS .${LIBC_TARGET_OS}.preadv)

add_entrypoint_object(pwritev ALIAS DEPENDS .${LIBC_TARGET_OS}.pwritev)

add_entrypoint_object(preadv2 ALIAS DEPENDS .${LIBC_TARGET_OS}.preadv2)

add_entrypoint_object(pwritev2 ALIAS DEPENDS .${LIBC_TARGET_OS}.pwritev2)

add_entrypoint_object(preadv64 SRCS preadv64.cpp HDRS preadv64.h DEPENDS .preadv libc.src.__support.common libc.hdr.types.off64_t)

add_entrypoint_object(pwritev64 SRCS pwritev64.cpp HDRS pwritev64.h DEPENDS .pwritev libc.src.__support.common libc.hdr.types.off64_t)

add_entrypoint_object(preadv64v2 SRCS preadv64v2.cpp HDRS preadv64v2.h DEPENDS .preadv2 libc.src.__support.common libc.hdr.types.off64_t)

add_entrypoint_object(pwritev64v2 SRCS pwritev64v2.cpp HDRS pwritev64v2.h DEPENDS .pwritev2 libc.src.__support.common libc.hdr.types.off64_t)

add_entrypoint_object(process_vm_readv ALIAS DEPENDS .${LIBC_TARGET_OS}.process_vm_readv)

add_entrypoint_object(process_vm_writev ALIAS DEPENDS .${LIBC_TARGET_OS}.process_vm_writev)
