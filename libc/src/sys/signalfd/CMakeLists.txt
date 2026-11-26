if(LIBC_TARGET_OS STREQUAL "linux" AND LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  add_subdirectory(linux/mmix)
  add_entrypoint_object(signalfd ALIAS DEPENDS .linux.mmix.signalfd)
endif()
