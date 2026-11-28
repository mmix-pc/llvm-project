if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
endif()

add_entrypoint_object(
  sendfile
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.sendfile
)

add_entrypoint_object(sendfile64 SRCS sendfile64.cpp HDRS sendfile64.h DEPENDS .sendfile libc.src.__support.common libc.hdr.types.off64_t)
