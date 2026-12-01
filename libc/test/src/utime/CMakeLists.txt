add_custom_target(libc_utime_unittests)

# The host supplies independent file and clock observations for the overlay.
add_libc_test(
  utime_test
  C_TEST
  OVERLAY_BUILD_ONLY
  SUITE libc_utime_unittests
  SRCS utime_test.cpp
  DEPENDS libc.src.utime.utime libc.src.errno.errno
)
