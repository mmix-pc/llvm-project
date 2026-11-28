if(NOT LIBC_TARGET_OS STREQUAL "linux")
  return()
endif()
add_subdirectory(linux)
add_entrypoint_object(eventfd ALIAS DEPENDS .linux.eventfd)
foreach(op read write)
  add_entrypoint_object(eventfd_${op}
    SRCS eventfd_${op}.cpp
    HDRS eventfd_${op}.h
    DEPENDS libc.hdr.types.eventfd_t libc.src.unistd.${op}
  )
endforeach()
