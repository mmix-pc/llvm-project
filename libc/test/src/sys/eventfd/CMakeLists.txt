if(NOT LIBC_TARGET_OS STREQUAL "linux")
  return()
endif()
add_libc_test(eventfd_test
  SUITE libc_unistd_unittests
  SRCS eventfd_test.cpp
  DEPENDS libc.include.sys_eventfd libc.src.sys.eventfd.eventfd
    libc.src.sys.eventfd.eventfd_read libc.src.sys.eventfd.eventfd_write
    libc.src.errno.errno libc.src.unistd.close
)
