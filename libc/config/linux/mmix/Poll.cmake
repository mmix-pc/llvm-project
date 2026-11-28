option(LIBC_MMIX_BUILD_POLL "Build Linux descriptor readiness providers" OFF)
if(LIBC_MMIX_BUILD_POLL)
  list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.poll.poll libc.src.poll.ppoll)
  list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.sys.select.select libc.src.sys.select.pselect)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.sys.epoll.epoll_create libc.src.sys.epoll.epoll_create1
    libc.src.sys.epoll.epoll_ctl libc.src.sys.epoll.epoll_wait
    libc.src.sys.epoll.epoll_pwait libc.src.sys.epoll.epoll_pwait2
    libc.src.sys.signalfd.signalfd
    libc.src.sys.eventfd.eventfd libc.src.sys.eventfd.eventfd_read
    libc.src.sys.eventfd.eventfd_write
    libc.src.sys.timerfd.timerfd_create libc.src.sys.timerfd.timerfd_settime
    libc.src.sys.timerfd.timerfd_gettime)
endif()
