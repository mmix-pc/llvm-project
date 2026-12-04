# Helper function to set up dependencies if they exist.
function(add_macro_header name)
  cmake_parse_arguments(
    "MACRO_HEADER"
    "" # Optional arguments
    "HDR;DEST_HDR" # Single value arguments
    "DEPENDS" # Multi-value arguments
    ${ARGN}
  )
  if(MACRO_HEADER_DEST_HDR)
    set(dest_header_arg DEST_HDR ${MACRO_HEADER_DEST_HDR})
  endif()
  if(TARGET libc.include.llvm-libc-macros.${LIBC_TARGET_OS}.${name})
    add_header(
      ${name}
      HDR
        ${MACRO_HEADER_HDR}
      ${dest_header_arg}
      DEPENDS
        .${LIBC_TARGET_OS}.${name}
        ${MACRO_HEADER_DEPENDS}
    )
  else()
    add_header(
      ${name}
      HDR
        ${MACRO_HEADER_HDR}
      ${dest_header_arg}
      DEPENDS
        ${MACRO_HEADER_DEPENDS}
    )
  endif()
endfunction()

if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  add_subdirectory(mmix)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
endif()

add_macro_header(
  annex_k_macros
  HDR
    annex-k-macros.h
)

add_macro_header(
  strerror_r_macros
  HDR
    strerror-r-macros.h
)

add_macro_header(
  spawn_macros
  HDR
    spawn-macros.h
)

add_macro_header(
  threads_macros
  HDR
    threads-macros.h
)

add_macro_header(
  assert_macros
  HDR
    assert-macros.h
)

add_macro_header(
  getopt_macros
  HDR
    getopt-macros.h
)

add_macro_header(
  byteswap_macros
  HDR
    byteswap-macros.h
)

add_macro_header(
  error_number_macros
  HDR
    error-number-macros.h
)

add_macro_header(
  generic_error_number_macros
  HDR
    generic-error-number-macros.h
)

add_macro_header(
  null_macro
  HDR
    null-macro.h
)

add_macro_header(
  dirent_macros
  HDR
    dirent-macros.h
)

add_macro_header(
  fcntl_macros
  HDR
    fcntl-macros.h
)

add_macro_header(
  cfloat128_macros
  HDR
    cfloat128-macros.h
)

add_macro_header(
  cfloat16_macros
  HDR
    cfloat16-macros.h
)

add_macro_header(
  complex_macros
  HDR
    complex-macros.h
  DEPENDS
    .cfloat128_macros
    .cfloat16_macros
)

add_macro_header(
  features_macros
  HDR
    features-macros.h
)

add_macro_header(
  fenv_macros
  HDR
    fenv-macros.h
)

add_macro_header(
  fnmatch_macros
  HDR
    fnmatch-macros.h
)

add_macro_header(
  file_seek_macros
  HDR
    file-seek-macros.h
)

add_macro_header(
  stdint_macros
  HDR
    stdint-macros.h
)

add_macro_header(
  float_macros
  HDR
    float-macros.h
)

add_macro_header(
  float16_macros
  HDR
    float16-macros.h
)

add_macro_header(
  posix_limits_macros
  HDR
    posix-limits-macros.h
)

set(limits_macro_deps .posix_limits_macros)
if(TARGET libc.include.llvm-libc-macros.mmix.linux_limits_macros)
  list(APPEND limits_macro_deps .mmix.linux_limits_macros)
endif()
add_macro_header(
  limits_macros
  HDR
    limits-macros.h
  DEPENDS
    ${limits_macro_deps}
)

add_macro_header(
  link_macros
  HDR
    link-macros.h
)

add_macro_header(
  malloc_macros
  HDR
    malloc-macros.h
)

add_macro_header(
  math_macros
  HDR
    math-macros.h
  DEPENDS
    .limits_macros
)

add_macro_header(
  math_function_macros
  HDR
    math-function-macros.h
  DEPENDS
    .math_macros
    .float16_macros
)

add_macro_header(
  netinet_in_macros
  HDR
    netinet-in-macros.h
)

add_macro_header(
  offsetof_macro
  HDR
    offsetof-macro.h
)

add_macro_header(
  containerof_macro
  HDR
    containerof-macro.h
  DEPENDS
    .offsetof_macro
)

add_macro_header(
  sched_macros
  HDR
    sched-macros.h
)

set(signal_macro_deps)
if(TARGET libc.include.llvm-libc-macros.mmix.signal_macros)
  list(APPEND signal_macro_deps .mmix.signal_macros)
endif()
add_macro_header(
  semaphore_macros
  HDR
    semaphore-macros.h
)

add_macro_header(
  signal_macros
  HDR
    signal-macros.h
  DEPENDS
    ${signal_macro_deps}
)

add_macro_header(
  stdbit_macros
  HDR
    stdbit-macros.h
)

add_macro_header(
  stdio_ext_macros
  HDR
    stdio-ext-macros.h
)

add_macro_header(
  stdio_macros
  HDR
    stdio-macros.h
)

add_macro_header(
  alloca_macros
  HDR
    alloca-macros.h
)

add_macro_header(
  sys_wait_macros
  HDR
    sys-wait-macros.h
)

add_macro_header(
  stdlib_macros
  HDR
    stdlib-macros.h
  DEPENDS
    .alloca_macros
    .sys_wait_macros
    .fcntl_macros
)

add_macro_header(
  sys_auxv_macros
  HDR
    sys-auxv-macros.h
)

add_macro_header(
  sys_ptrace_macros
  HDR
    sys-ptrace-macros.h
)

add_macro_header(
  sys_epoll_macros
  HDR
    sys-epoll-macros.h
  DEPENDS
    .fcntl_macros
)

add_macro_header(
  sys_ioctl_macros
  HDR
    sys-ioctl-macros.h
)

add_macro_header(
  sys_ipc_macros
  HDR
    sys-ipc-macros.h
)

add_macro_header(sys_msg_macros HDR sys-msg-macros.h)
add_macro_header(sys_shm_macros HDR sys-shm-macros.h)

add_macro_header(
  sys_sem_macros
  HDR
    sys-sem-macros.h
)

add_macro_header(
  sys_stat_macros
  HDR
    sys-stat-macros.h
)

add_macro_header(
  sys_statfs_macros
  HDR
    sys-statfs-macros.h
)

add_macro_header(
  sys_statvfs_macros
  HDR
    sys-statvfs-macros.h
)

add_macro_header(
  sys_mman_macros
  HDR
    sys-mman-macros.h
)

add_macro_header(
  sys_mount_macros
  HDR
    sys-mount-macros.h
)

add_macro_header(
  sys_personality_macros
  HDR
    sys-personality-macros.h
)

add_macro_header(
  sys_param_macros
  HDR
    sys-param-macros.h
  DEPENDS
    .limits_macros
)

add_macro_header(
  sys_queue_macros
  HDR
    sys-queue-macros.h
  DEPENDS
    .null_macro
    .containerof_macro
)

add_macro_header(
  sys_random_macros
  HDR
    sys-random-macros.h
)

add_macro_header(
  sys_resource_macros
  HDR
    sys-resource-macros.h
)

add_macro_header(
  sys_select_macros
  HDR
    sys-select-macros.h
)

add_macro_header(
  sys_socket_macros
  HDR
    sys-socket-macros.h
)

add_macro_header(
  net_if_macros
  HDR
    net-if-macros.h
)

add_macro_header(
  netdb_macros
  HDR
    netdb-macros.h
)

add_macro_header(
  sys_time_macros
  HDR
    sys-time-macros.h
)

add_macro_header(
  sys_sysmacros_macros
  HDR
    sys-sysmacros-macros.h
)

add_macro_header(
  termios_macros
  HDR
    termios-macros.h
)

set(time_macro_deps)
if(TARGET libc.include.llvm-libc-macros.mmix.linux_time_macros)
  list(APPEND time_macro_deps .mmix.linux_time_macros)
endif()
add_macro_header(
  time_macros
  HDR
    time-macros.h
  DEPENDS
    ${time_macro_deps}
)

set(unistd_macro_deps)
if(TARGET libc.include.llvm-libc-macros.mmix.unistd_macros)
  list(APPEND unistd_macro_deps .mmix.unistd_macros)
endif()
add_macro_header(
  unistd_macros
  HDR
    unistd-macros.h
  DEPENDS
    ${unistd_macro_deps}
)

add_macro_header(
  wchar_macros
  HDR
    wchar-macros.h
)

add_macro_header(
  inet_address_macros
  HDR
    inet-address-macros.h
)

add_macro_header(
  inttypes_macros
  HDR
    inttypes-macros.h
)

add_macro_header(
  stdfix_macros
  HDR
    stdfix-macros.h
)

add_macro_header(
  stdckdint_macros
  HDR
    stdckdint-macros.h
)

add_macro_header(
  dlfcn_macros
  HDR
    dlfcn-macros.h
)

add_macro_header(
  elf_macros
  HDR
    elf-macros.h
)

add_macro_header(
  endian_macros
  HDR
    endian-macros.h
  DEPENDS
    .stdint_macros
)

add_macro_header(
  locale_macros
  HDR
    locale-macros.h
)

add_macro_header(
  langinfo_macros
  HDR
    langinfo-macros.h
  DEPENDS
    .locale_macros
)

add_macro_header(
  nl_types_macros
  HDR
    nl_types-macros.h
)

if(TARGET libc.include.llvm-libc-macros.mmix.pthread_cleanup)
  add_macro_header(pthread_macros HDR mmix/pthread-macros.h
    DEST_HDR pthread-macros.h
    DEPENDS .null_macro .mmix.pthread_base_macros .mmix.pthread_cleanup)
else()
  set(pthread_macro_deps .null_macro)
  if(TARGET libc.include.llvm-libc-macros.mmix.pthread_scheduling_macros)
    list(APPEND pthread_macro_deps .mmix.pthread_scheduling_macros)
  endif()
  add_macro_header(pthread_macros HDR pthread-macros.h DEPENDS ${pthread_macro_deps})
endif()

add_macro_header(
  poll-macros
  HDR
    poll-macros.h
)

add_macro_header(
  regex_macros
  HDR
    regex-macros.h
)

add_macro_header(
  EFIAPI_macros
  HDR
    EFIAPI-macros.h
)

add_macro_header(
  sysexits_macros
  HDR
    sysexits-macros.h
)

if(LIBC_CONF_PRINTF_MODULAR)
  add_macro_header(
    _LIBC_MODULAR_FORMAT_PRINTF
    HDR
      _LIBC_MODULAR_FORMAT_PRINTF.h
  )
else()
  add_macro_header(
    _LIBC_MODULAR_FORMAT_PRINTF
    HDR
      _LIBC_MODULAR_FORMAT_PRINTF-disable.h
    DEST_HDR
      _LIBC_MODULAR_FORMAT_PRINTF.h
  )
endif()

add_macro_header(
  syslog_macros
  HDR
    syslog-macros.h
)
add_header(mntent_macros HDR mntent-macros.h)
add_macro_header(sys_reboot_macros HDR sys-reboot-macros.h)
add_macro_header(utmpx_macros HDR utmpx-macros.h)
add_macro_header(utmp_macros HDR utmp-macros.h DEPENDS .utmpx_macros)
add_macro_header(arpa_nameser_macros HDR arpa-nameser-macros.h)
add_macro_header(resolv_macros HDR resolv-macros.h DEPENDS .arpa_nameser_macros)
add_macro_header(sys_xattr_macros HDR sys-xattr-macros.h)
add_header(glob_macros HDR glob-macros.h)
add_header(wordexp_macros HDR wordexp-macros.h)

add_macro_header(sys_un_macros HDR sys-un-macros.h)

add_macro_header(sys_file_macros HDR sys-file-macros.h)

add_macro_header(sys_inotify_macros HDR sys-inotify-macros.h DEPENDS .fcntl_macros .stdint_macros)

add_macro_header(sys_timex_macros HDR sys-timex-macros.h)

add_macro_header(sys_swap_macros HDR sys-swap-macros.h)

add_macro_header(sys_signalfd_macros HDR sys-signalfd-macros.h DEPENDS .fcntl_macros)

add_macro_header(sys_timerfd_macros HDR sys-timerfd-macros.h DEPENDS .fcntl_macros)

add_macro_header(sys_quota_macros HDR sys-quota-macros.h)

add_macro_header(sys_eventfd_macros HDR sys-eventfd-macros.h DEPENDS .fcntl_macros)

add_macro_header(sys_uio_macros HDR sys-uio-macros.h)

add_macro_header(sys_fanotify_macros HDR sys-fanotify-macros.h)

add_header(netinet_in_extensions HDR netinet-in-extensions.h)

add_header(netinet_tcp_extensions HDR netinet-tcp-extensions.h)

add_header(netinet_udp_extensions HDR netinet-udp-extensions.h)
