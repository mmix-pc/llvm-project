add_custom_target(libc_time_unittests)

add_libc_test(
  strftime_capacity_test
  SUITE libc_time_unittests
  FULL_BUILD_ONLY
  SRCS strftime_capacity_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.src.__support.libc_errno
    libc.src.locale.locale
    libc.src.time.strftime
    libc.src.time.strftime_l
    libc.src.wchar.wcsftime
)

set(timezone_test_support_deps
  libc.src.__support.CPP.string
  libc.src.__support.CPP.string_view
  libc.src.__support.macros.config)
if(LIBC_TARGET_OS_IS_LINUX)
  if(LLVM_LIBC_FULL_BUILD)
    list(APPEND timezone_test_support_deps
      libc.config.app_h libc.src.stdlib.environ_internal)
  else()
    list(APPEND timezone_test_support_deps libc.hdr.stdlib_overlay)
  endif()
endif()
add_object_library(
  timezone_test_support
  SRCS TimezoneGuard.cpp
  HDRS TimezoneGuard.h
  DEPENDS ${timezone_test_support_deps}
)

add_libc_test(
  posix_timezone_test
  SUITE libc_time_unittests
  SRCS posix_timezone_test.cpp
  DEPENDS libc.src.time.posix_timezone
)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    timezone_thread_test
    SUITE libc_time_unittests
    SRCS timezone_thread_test.cpp
    DEPENDS
      .timezone_test_support
      libc.src.pthread.pthread_create
      libc.src.pthread.pthread_join
      libc.src.time.localtime_r
      libc.src.time.mktime
      libc.src.time.strftime
      libc.src.time.tzset
  )
  add_libc_test(
    timezone_test
    SUITE libc_time_unittests
    SRCS timezone_test.cpp
    DEPENDS
      .timezone_test_support
      libc.hdr.errno_macros
      libc.src.__support.CPP.limits
      libc.src.__support.libc_errno
      libc.src.time.ctime_r
      libc.src.time.gmtime_r
      libc.src.time.localtime_r
      libc.src.time.mktime
      libc.src.time.strftime
      libc.src.time.time_utils
      libc.src.time.tz_variables
      libc.src.time.tzset
  )
endif()

if(LIBC_TARGET_OS_IS_LINUX AND NOT LLVM_LIBC_FULL_BUILD)
  add_libc_test(
    ctime_r_concurrent_test
    OVERLAY_BUILD_ONLY
    SUITE
      libc_time_unittests
    SRCS
      ctime_r_concurrent_test.cpp
      # ctime_r is not selected as an overlay entrypoint.
      ${LIBC_SOURCE_DIR}/src/time/ctime_r.cpp
    DEPENDS
      .timezone_test_support
      libc.src.__support.CPP.atomic
      libc.src.__support.common
      libc.src.errno.errno
      libc.src.time.asctime_utils
      libc.src.time.time_utils
      libc.src.time.time_zone
    LINK_LIBRARIES
      pthread
  )
endif()

add_header_library(
  time_test_utils
  HDRS
    TmHelper.h
    TmMatcher.h
  DEPENDS
    libc.hdr.types.struct_tm
    libc.src.__support.macros.config
    libc.src.time.time_constants
    libc.test.UnitTest.LibcTest
)

add_libc_test(
  asctime_test
  SUITE
    libc_time_unittests
  SRCS
    asctime_test.cpp
  CXX_STANDARD
    20
  DEPENDS
    .time_test_utils
    libc.hdr.errno_macros
    libc.src.time.asctime
    libc.hdr.types.struct_tm
    libc.src.time.time_constants
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  asctime_r_test
  SUITE
    libc_time_unittests
  SRCS
    asctime_r_test.cpp
  CXX_STANDARD
    20
  DEPENDS
    .time_test_utils
    libc.hdr.errno_macros
    libc.src.time.asctime_r
    libc.hdr.types.struct_tm
    libc.src.time.time_constants
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  ctime_test
  SUITE
    libc_time_unittests
  SRCS
    ctime_test.cpp
  CXX_STANDARD
    20
  DEPENDS
    .timezone_test_support
    .time_test_utils
    libc.include.time
    libc.hdr.types.time_t
    libc.src.time.ctime
    libc.src.time.time_constants
    libc.hdr.types.struct_tm
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  ctime_r_test
  SUITE
    libc_time_unittests
  SRCS
    ctime_r_test.cpp
  CXX_STANDARD
    20
  DEPENDS
    .timezone_test_support
    .time_test_utils
    libc.include.time
    libc.hdr.types.time_t
    libc.src.time.ctime_r
    libc.src.time.time_constants
    libc.hdr.types.struct_tm
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  localtime_test
  SUITE
    libc_time_unittests
  SRCS
    localtime_test.cpp
  DEPENDS
    .timezone_test_support
    libc.hdr.types.time_t
    libc.src.time.localtime
)

add_libc_test(
  localtime_r_test
  SUITE
    libc_time_unittests
  SRCS
    localtime_r_test.cpp
  DEPENDS
    .timezone_test_support
    libc.hdr.types.struct_tm
    libc.hdr.types.time_t
    libc.src.time.localtime_r
)

add_libc_test(
  clock_gettime_test
  SUITE
    libc_time_unittests
  SRCS
    clock_gettime_test.cpp
  DEPENDS
    libc.src.time.clock_gettime
    libc.hdr.types.time_t
    libc.hdr.types.struct_timespec
    libc.hdr.time_macros
)

add_libc_test(
  clock_getcpuclockid_test
  SUITE
    libc_time_unittests
  SRCS
    clock_getcpuclockid_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.types.clockid_t
    libc.hdr.types.pid_t
    libc.hdr.types.struct_timespec
    libc.src.time.clock_getcpuclockid
    libc.src.time.clock_gettime
    libc.src.unistd.getpid
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  clock_getres_test
  SUITE
    libc_time_unittests
  SRCS
    clock_getres_test.cpp
  DEPENDS
    libc.src.time.clock_getres
)

add_libc_test(
  clock_settime_test
  SUITE
    libc_time_unittests
  SRCS
    clock_settime_test.cpp
  DEPENDS
    libc.src.time.clock_settime
    libc.hdr.types.time_t
    libc.hdr.types.struct_timespec
    libc.hdr.time_macros
    libc.hdr.errno_macros
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  timer_test
  SUITE
    libc_time_unittests
  SRCS
    timer_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.signal_macros
    libc.hdr.time_macros
    libc.hdr.types.clockid_t
    libc.hdr.types.struct_itimerspec
    libc.hdr.types.struct_sigevent
    libc.hdr.types.timer_t
    libc.src.time.clock_gettime
    libc.src.time.timer_create
    libc.src.time.timer_delete
    libc.src.time.timer_gettime
    libc.src.time.timer_settime
    libc.src.unistd.gettid
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  timer_getoverrun_test
  SUITE libc_time_unittests
  SRCS timer_getoverrun_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.signal_macros
    libc.hdr.time_macros
    libc.hdr.types.struct_itimerspec
    libc.hdr.types.struct_sigevent
    libc.hdr.types.timer_t
    libc.src.__support.libc_errno
    libc.src.time.clock_gettime
    libc.src.time.timer_create
    libc.src.time.timer_delete
    libc.src.time.timer_getoverrun
    libc.src.time.timer_gettime
    libc.src.time.timer_settime
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  difftime_test
  SUITE
    libc_time_unittests
  SRCS
    difftime_test.cpp
  DEPENDS
    libc.src.time.difftime
    libc.src.time.time_constants
    libc.src.__support.FPUtil.fp_bits
)

add_libc_test(
  gmtime_test
  SUITE
    libc_time_unittests
  SRCS
    gmtime_test.cpp
  DEPENDS
    .time_test_utils
    libc.hdr.errno_macros
    libc.src.time.gmtime
    libc.src.time.time_utils
    libc.src.__support.CPP.limits
    libc.hdr.types.struct_tm
    libc.src.time.time_constants
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  gmtime_r_test
  SUITE
    libc_time_unittests
  SRCS
    gmtime_r_test.cpp
  DEPENDS
    .time_test_utils
    libc.src.time.gmtime_r
    libc.hdr.types.struct_tm
    libc.src.time.time_constants
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  mktime_test
  SUITE
    libc_time_unittests
  SRCS
    mktime_test.cpp
  CXX_STANDARD
    20
  DEPENDS
    .timezone_test_support
    .time_test_utils
    libc.src.time.mktime
    libc.src.__support.CPP.limits
    libc.hdr.types.struct_tm
    libc.src.time.time_constants
)

add_libc_test(
  nanosleep_test
  SUITE
    libc_time_unittests
  SRCS
    nanosleep_test.cpp
  DEPENDS
    libc.hdr.types.struct_timespec
    libc.hdr.signal_macros
    libc.src.time.nanosleep
    libc.src.__support.macros.config
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  strftime_test
  SUITE
    libc_time_unittests
  SRCS
    strftime_test.cpp
  DEPENDS
    .timezone_test_support
    libc.hdr.types.struct_tm
    libc.src.time.strftime
)

add_libc_test(
  strptime_test
  SUITE
    libc_time_unittests
  SRCS
    strptime_test.cpp
  DEPENDS
    libc.hdr.types.struct_tm
    libc.src.time.strptime
)

add_libc_test(
  time_test
  SUITE
    libc_time_unittests
  SRCS
    time_test.cpp
  DEPENDS
    libc.src.time.time
    libc.src.__support.time.clock_gettime
    libc.src.errno.errno
)

add_libc_test(
  timespec_get_test
  SUITE
    libc_time_unittests
  SRCS
    timespec_get_test.cpp
  DEPENDS
    libc.src.time.timespec_get
    libc.hdr.types.struct_timespec
)

add_libc_test(
  clock_test
  SUITE
    libc_time_unittests
  SRCS
    clock_test.cpp
  DEPENDS
    libc.include.time
    libc.src.time.clock
    libc.src.errno.errno
    libc.hdr.types.clock_t
)

add_libc_test(
  tzset_test
  SUITE
    libc_time_unittests
  SRCS
    tzset_test.cpp
  DEPENDS
    .timezone_test_support
    libc.src.time.tz_variables
    libc.src.time.tzset
)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    clock_adjtime_test
    SUITE libc_time_unittests
    SRCS clock_adjtime_test.cpp
    DEPENDS
      libc.src.time.clock_adjtime
      libc.hdr.time_macros
      libc.hdr.sys_timex_macros
      libc.src.errno.errno
  )
endif()
