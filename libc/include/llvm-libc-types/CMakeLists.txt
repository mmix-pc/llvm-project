# Helper function to set up dependencies if they exist.
function(add_type_header name)
  cmake_parse_arguments(
    "TYPE_HEADER"
    "" # Optional arguments
    "HDR;DEST_HDR" # Single value arguments
    "DEPENDS" # Multi-value arguments
    ${ARGN}
  )
  if(TYPE_HEADER_DEST_HDR)
    set(dest_header_arg DEST_HDR ${TYPE_HEADER_DEST_HDR})
  endif()
  set(deps)
  if(TARGET libc.include.llvm-libc-types.${LIBC_TARGET_OS}.${name})
    list(APPEND deps .${LIBC_TARGET_OS}.${name})
  endif()
  if(TARGET libc.include.llvm-libc-types.${LIBC_TARGET_ARCHITECTURE}.${name})
    list(APPEND deps .${LIBC_TARGET_ARCHITECTURE}.${name})
  endif()
  if(TYPE_HEADER_DEPENDS)
    list(APPEND deps ${TYPE_HEADER_DEPENDS})
  endif()
  add_header(
    ${name}
    HDR
      ${TYPE_HEADER_HDR}
    ${dest_header_arg}
    DEPENDS
      ${deps}
  )
endfunction()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
endif()

add_header(off64_t HDR off64_t.h)
add_header(size_t HDR size_t.h)
add_header(
  rsize_t
  HDR
    rsize_t.h
  DEPENDS
    .size_t
    libc.include.llvm-libc-macros.annex_k_macros
)
add_header(reclen_t HDR reclen_t.h)
add_header(ssize_t HDR ssize_t.h)
add_header(__atfork_callback_t HDR __atfork_callback_t.h)
add_header(__search_compare_t HDR __search_compare_t.h)
add_header(__call_once_func_t HDR __call_once_func_t.h)
add_header(__dl_iterate_phdr_callback_t HDR __dl_iterate_phdr_callback_t.h DEPENDS .size_t)
add_header(__exec_argv_t HDR __exec_argv_t.h)
add_header(__exec_envp_t HDR __exec_envp_t.h)
add_header(__futex_word HDR __futex_word.h)
add_header(pid_t HDR pid_t.h)
add_header(__mutex_type HDR __mutex_type.h DEPENDS .__futex_word .pid_t .size_t)
add_header(__barrier_type HDR __barrier_type.h)
add_header(__pthread_once_func_t HDR __pthread_once_func_t.h)
add_header(__pthread_start_t HDR __pthread_start_t.h)
add_header(__pthread_tss_dtor_t HDR __pthread_tss_dtor_t.h)
add_header(__qsortcompare_t HDR __qsortcompare_t.h)
add_header(__qsortrcompare_t HDR __qsortrcompare_t.h)
add_header(__thread_type HDR __thread_type.h)
add_header(blkcnt_t HDR blkcnt_t.h)
add_header(blksize_t HDR blksize_t.h)
add_header(cc_t HDR cc_t.h)
add_header(clock_t HDR clock_t.h)
add_header(struct_tms HDR struct_tms.h DEPENDS .clock_t)
add_header(struct_option HDR struct_option.h)
add_header(struct_mntent HDR struct_mntent.h)
add_header(clockid_t HDR clockid_t.h)
add_header(cnd_t HDR cnd_t.h DEPENDS .__futex_word)
add_header(cookie_io_functions_t HDR cookie_io_functions_t.h DEPENDS .off64_t .ssize_t)
add_header(cpu_set_t HDR cpu_set_t.h)
add_header(double_t HDR double_t.h)
add_header(DIR HDR DIR.h)
add_header(caddr_t HDR caddr_t.h)
add_header(dev_t HDR dev_t.h)
add_header(div_t HDR div_t.h)
add_header(id_t HDR id_t.h)
add_header(idtype_t HDR idtype_t.h DEPENDS libc.include.llvm-libc-macros.sys_wait_macros)
add_header(ino64_t HDR ino64_t.h)
add_header(u_int HDR u_int.h)
add_header(u_int16_t HDR u_int16_t.h)
add_header(u_int8_t HDR u_int8_t.h)
add_header(u_long HDR u_long.h)
add_header(u_short HDR u_short.h)
add_header(ulong HDR ulong.h)
add_header(ushort HDR ushort.h)
add_header(useconds_t HDR useconds_t.h)
add_header(__off_t HDR __off_t.h)
add_header(__off64_t HDR __off64_t.h)
add_header(__uint64_t HDR __uint64_t.h)

add_header(errno_t HDR errno_t.h DEPENDS libc.include.llvm-libc-macros.annex_k_macros)
add_header(
  constraint_handler_t
  HDR
    constraint_handler_t.h
  DEPENDS
    .errno_t
    libc.include.llvm-libc-macros.annex_k_macros
)
add_header(ldiv_t HDR ldiv_t.h)
add_header(lldiv_t HDR lldiv_t.h)
add_type_header(
  loff_t
  HDR
    loff_t.h
)
add_header(FILE HDR FILE.h)
add_header(fd_set HDR fd_set.h DEPENDS libc.include.llvm-libc-macros.sys_select_macros)
add_header(fenv_t HDR fenv_t.h)
add_header(fexcept_t HDR fexcept_t.h)
add_header(float_t HDR float_t.h)
add_header(gid_t HDR gid_t.h)
add_header(uid_t HDR uid_t.h)
add_header(imaxdiv_t HDR imaxdiv_t.h)
add_header(in_addr_t HDR in_addr_t.h)
add_header(in_port_t HDR in_port_t.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(struct_in_addr HDR struct_in_addr.h DEPENDS .in_addr_t)
add_header(struct_in6_addr HDR struct_in6_addr.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(struct_ipv6_mreq HDR struct_ipv6_mreq.h DEPENDS .struct_in6_addr)
add_header(struct_ip_mreq HDR struct_ip_mreq.h DEPENDS .struct_in_addr)
add_header(struct_ip_mreq_source HDR struct_ip_mreq_source.h DEPENDS .struct_in_addr)
add_header(struct_ip_mreqn HDR struct_ip_mreqn.h DEPENDS .struct_in_addr)
add_header(struct_ip_msfilter HDR struct_ip_msfilter.h DEPENDS libc.include.llvm-libc-macros.stdint_macros .struct_in_addr)
add_header(struct_ip_opts HDR struct_ip_opts.h DEPENDS .struct_in_addr)
add_header(ino_t HDR ino_t.h)
add_header(intptr_t HDR intptr_t.h)
add_header(key_t HDR key_t.h)
add_header(mbstate_t HDR mbstate_t.h)
add_header(mode_t HDR mode_t.h)
add_header(mtx_t HDR mtx_t.h DEPENDS .__futex_word .__mutex_type)
add_header(nfds_t HDR nfds_t.h)
add_header(nl_catd HDR nl_catd.h)
add_header(nl_item HDR nl_item.h)
add_header(nlink_t HDR nlink_t.h)
add_header(off_t HDR off_t.h)
add_header(fpos_t HDR fpos_t.h DEPENDS .mbstate_t)
add_header(once_flag HDR once_flag.h DEPENDS .__futex_word)
add_header(posix_spawn_file_actions_t HDR posix_spawn_file_actions_t.h)
add_header(posix_tnode HDR posix_tnode.h)
if(LIBC_TARGET_OS STREQUAL "linux" AND
   LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  add_header(pthread_attr_t HDR linux/mmix/pthread_attr_t.h
    DEST_HDR pthread_attr_t.h DEPENDS .size_t)
else()
  add_header(pthread_attr_t HDR pthread_attr_t.h DEPENDS .size_t)
endif()
add_header(pthread_cond_t HDR pthread_cond_t.h DEPENDS .__futex_word .size_t)
add_header(pthread_condattr_t HDR pthread_condattr_t.h DEPENDS .clockid_t)
add_header(pthread_key_t HDR pthread_key_t.h)
add_header(pthread_mutex_t HDR pthread_mutex_t.h DEPENDS .__futex_word .__mutex_type)
add_header(pthread_mutexattr_t HDR pthread_mutexattr_t.h)
add_header(pthread_barrier_t HDR pthread_barrier_t.h DEPENDS .__barrier_type)
add_header(pthread_barrierattr_t HDR pthread_barrierattr_t.h)
add_header(pthread_once_t HDR pthread_once_t.h DEPENDS .__futex_word)
add_header(pthread_rwlock_t HDR pthread_rwlock_t.h DEPENDS .__futex_word .pid_t)
add_header(pthread_rwlockattr_t HDR pthread_rwlockattr_t.h)
add_header(pthread_spinlock_t HDR pthread_spinlock_t.h DEPENDS .pid_t)
add_header(pthread_t HDR pthread_t.h DEPENDS .__thread_type)
add_header(pthread_id_np_t HDR pthread_id_np_t.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(rlim_t HDR rlim_t.h)
add_header(sem_t HDR sem_t.h DEPENDS .__futex_word)
add_header(time_t HDR time_t_64.h DEST_HDR time_t.h)
add_header(timer_t HDR timer_t.h)
add_header(sig_t HDR sig_t.h)
add_header(__signal_handler_t HDR __signal_handler_t.h)
add_header(sighandler_t HDR sighandler_t.h)
add_header(stack_t HDR stack_t.h DEPENDS .size_t)
add_header(suseconds_t HDR suseconds_t.h)
add_header(struct_dirent HDR struct_dirent.h DEPENDS .ino_t .off_t .reclen_t)
add_header(__dirent_filter_t HDR __dirent_filter_t.h DEPENDS .struct_dirent)
add_header(__dirent_compare_t HDR __dirent_compare_t.h DEPENDS .struct_dirent)
add_header(struct_posix_dent HDR struct_posix_dent.h DEPENDS .ino_t .off_t .reclen_t)
add_header(struct_dl_phdr_info HDR struct_dl_phdr_info.h DEPENDS .size_t libc.include.llvm-libc-macros.link_macros)
add_header(
  struct_link_map
  HDR struct_link_map.h
  DEPENDS
    libc.include.llvm-libc-macros.link_macros
)
add_header(
  struct_r_debug
  HDR struct_r_debug.h
  DEPENDS
    .struct_link_map
    libc.include.llvm-libc-macros.link_macros
)
if(LIBC_TARGET_OS STREQUAL "linux" AND
   LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  add_header(dl_info_t HDR linux/mmix/Dl_info_t.h DEST_HDR Dl_info_t.h)
  add_header(dl_info HDR linux/mmix/Dl_info.h DEST_HDR Dl_info.h
    DEPENDS .dl_info_t)
else()
  add_header(dl_info HDR Dl_info.h)
  add_header(dl_info_t HDR Dl_info_t.h DEPENDS .dl_info)
endif()
add_header(struct_f_owner_ex HDR struct_f_owner_ex.h DEPENDS .pid_t)
add_header(struct_flock HDR struct_flock.h DEPENDS .off_t .pid_t)
add_header(struct_flock64 HDR struct_flock64.h DEPENDS .off64_t .pid_t)
if(LIBC_TARGET_ARCHITECTURE_IS_MMIX AND LIBC_TARGET_OS_IS_LINUX)
  add_header(struct_ipc_perm HDR linux/mmix/struct_ipc_perm.h
    DEST_HDR struct_ipc_perm.h DEPENDS .key_t .uid_t .gid_t .mode_t)
else()
add_header(
  struct_ipc_perm
  HDR struct_ipc_perm.h
  DEPENDS
    .key_t
    .uid_t
    .gid_t
    .mode_t
)
endif()
add_header(struct_pollfd HDR struct_pollfd.h)
add_header(struct_rlimit HDR struct_rlimit.h DEPENDS .rlim_t)
add_header(struct_sched_param HDR struct_sched_param.h)
add_header(struct_sembuf HDR struct_sembuf.h)
add_header(struct_seminfo HDR struct_seminfo.h)
add_header(DBM HDR DBM.h)
add_header(datum HDR datum.h DEPENDS .size_t)
add_header(msgqnum_t HDR msgqnum_t.h)
add_header(msglen_t HDR msglen_t.h)
add_header(shmatt_t HDR shmatt_t.h)
add_header(struct_msqid_ds_mmix HDR linux/mmix/struct_msqid_ds.h
  DEPENDS .struct_ipc_perm .time_t .pid_t .msgqnum_t .msglen_t)
add_header(struct_shmid_ds_mmix HDR linux/mmix/struct_shmid_ds.h
  DEPENDS .struct_ipc_perm .size_t .time_t .pid_t .shmatt_t)
add_header(struct_msqid_ds HDR struct_msqid_ds.h DEPENDS .struct_msqid_ds_mmix)
add_header(struct_shmid_ds HDR struct_shmid_ds.h DEPENDS .struct_shmid_ds_mmix)
if(LIBC_TARGET_OS STREQUAL "linux" AND
   LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  add_header(struct_semid_ds HDR linux/mmix/struct_semid_ds.h
    DEST_HDR struct_semid_ds.h DEPENDS .struct_ipc_perm .time_t)
else()
  add_header(
    struct_semid_ds
    HDR struct_semid_ds.h
    DEPENDS
      .struct_ipc_perm
      .time_t
  )
endif()
add_header(struct_timeval HDR struct_timeval.h DEPENDS .suseconds_t .time_t)
add_header(struct_timezone HDR struct_timezone.h)
add_header(struct_itimerval HDR struct_itimerval.h DEPENDS .struct_timeval)
add_header(struct_rusage HDR struct_rusage.h DEPENDS .struct_timeval)
add_header(union_sigval HDR union_sigval.h)
add_header(siginfo_t HDR siginfo_t.h DEPENDS .union_sigval .pid_t .uid_t .clock_t)
add_header(sig_atomic_t HDR sig_atomic_t.h)
add_header(sigset_t HDR sigset_t.h DEPENDS libc.include.llvm-libc-macros.signal_macros)
add_header(posix_spawnattr_t HDR posix_spawnattr_t.h DEPENDS .pid_t .sigset_t)
add_header(u_char HDR u_char.h)
add_header(u_int32_t HDR u_int32_t.h)
add_header(uint HDR uint.h)
add_header(__jmp_buf HDR __jmp_buf.h DEPENDS .sigset_t)
add_header(jmp_buf HDR jmp_buf.h DEPENDS .__jmp_buf)
add_header(sigjmp_buf HDR sigjmp_buf.h DEPENDS .__jmp_buf)
add_header(struct_sigaction HDR struct_sigaction.h DEPENDS .sigset_t .siginfo_t)
add_header(struct_sigevent HDR struct_sigevent.h DEPENDS .union_sigval .pthread_attr_t .pid_t)
add_header(struct_aiocb HDR struct_aiocb.h DEPENDS .off_t .size_t .struct_sigevent)
add_header(struct_timespec HDR struct_timespec.h DEPENDS .time_t)
add_header(struct_itimerspec HDR struct_itimerspec.h DEPENDS .struct_timespec)
add_header(
  struct_stat
  HDR struct_stat.h
  DEPENDS
    .dev_t .ino_t .mode_t .nlink_t .uid_t .gid_t .off_t .struct_timespec
    .blksize_t .blkcnt_t
)
add_header(struct_tm HDR struct_tm.h)
add_header(struct_passwd HDR struct_passwd.h DEPENDS .uid_t .gid_t)
add_header(struct_group HDR struct_group.h DEPENDS .gid_t)
add_type_header(
  struct_sysinfo
  HDR
    struct_sysinfo.h
)
add_header(struct_utsname HDR struct_utsname.h)
add_header(thrd_start_t HDR thrd_start_t.h)
add_header(thrd_t HDR thrd_t.h DEPENDS .__thread_type)
add_header(tm_gmtoff_t HDR tm_gmtoff_t.h)
add_header(tss_t HDR tss_t.h)
add_header(tss_dtor_t HDR tss_dtor_t.h)
add_header(__atexithandler_t HDR __atexithandler_t.h)
add_header(speed_t HDR speed_t.h)
add_header(tcflag_t HDR tcflag_t.h)
add_header(struct_termios HDR struct_termios.h DEPENDS .cc_t .speed_t .tcflag_t libc.include.llvm-libc-macros.termios_macros)
add_header(struct_winsize HDR struct_winsize.h)
add_header(__getoptargv_t HDR __getoptargv_t.h)
add_header(wchar_t HDR wchar_t.h)
add_header(char8_t HDR char8_t.h)
add_header(
  char16_t
  HDR
    char16_t.h
  DEPENDS
    libc.include.llvm-libc-macros.stdint_macros
)
add_header(
  char32_t
  HDR
    char32_t.h
  DEPENDS
    libc.include.llvm-libc-macros.stdint_macros
)
add_header(wint_t HDR wint_t.h)
add_header(wctype_t HDR wctype_t.h)
add_header(wctrans_t HDR wctrans_t.h)
add_header(sa_family_t HDR sa_family_t.h)
add_header(socklen_t HDR socklen_t.h)
if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix" AND LIBC_TARGET_OS_IS_LINUX)
  add_header(struct_sockaddr HDR linux/mmix/struct_sockaddr.h
    DEST_HDR struct_sockaddr.h DEPENDS .sa_family_t)
else()
  add_header(struct_sockaddr HDR struct_sockaddr.h DEPENDS .sa_family_t)
endif()
add_header(struct_addrinfo HDR struct_addrinfo.h DEPENDS .socklen_t .struct_sockaddr)
add_header(struct_hostent HDR struct_hostent.h)
add_header(mqd_t HDR mqd_t.h)
add_header(struct_mq_attr HDR struct_mq_attr.h)
add_header(struct_netent HDR struct_netent.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(struct_protoent HDR struct_protoent.h)
add_header(struct_servent HDR struct_servent.h)
add_header(struct_sockaddr_in HDR struct_sockaddr_in.h DEPENDS .in_port_t .sa_family_t .struct_in_addr)
add_header(
  struct_sockaddr_in6
  HDR
    struct_sockaddr_in6.h
  DEPENDS
    .in_port_t
    .sa_family_t
    .struct_in6_addr
    libc.include.llvm-libc-macros.stdint_macros
)
add_header(struct_sockaddr_storage HDR struct_sockaddr_storage.h DEPENDS .sa_family_t)
add_header(
  struct_group_req
  HDR
    struct_group_req.h
  DEPENDS
    .struct_sockaddr_storage
    libc.include.llvm-libc-macros.stdint_macros
)
add_header(
  struct_group_source_req
  HDR
    struct_group_source_req.h
  DEPENDS
    .struct_sockaddr_storage
    libc.include.llvm-libc-macros.stdint_macros
)
add_header(struct_sockaddr_un HDR struct_sockaddr_un.h DEPENDS .sa_family_t)
add_header(struct_ifmap HDR struct_ifmap.h)
add_header(struct_ifreq HDR struct_ifreq.h DEPENDS libc.include.llvm-libc-macros.net_if_macros .struct_sockaddr .struct_ifmap)
add_header(struct_if_nameindex HDR struct_if_nameindex.h)
add_header(struct_iovec HDR struct_iovec.h DEPENDS .size_t)
add_header(struct_linger HDR struct_linger.h)
add_header(struct_ucred HDR struct_ucred.h DEPENDS .pid_t .uid_t .gid_t)
add_header(struct_cmsghdr HDR struct_cmsghdr.h DEPENDS .size_t)
add_header(struct_msghdr HDR struct_msghdr.h DEPENDS .size_t .socklen_t .struct_iovec)
add_header(struct_mmsghdr HDR struct_mmsghdr.h DEPENDS .struct_msghdr)
add_header(struct_udphdr HDR struct_udphdr.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(ACTION HDR ACTION.h)
add_header(ENTRY HDR ENTRY.h)
add_header(VISIT HDR VISIT.h)
add_header(struct_hsearch_data HDR struct_hsearch_data.h)
add_header(regex_t HDR regex_t.h DEPENDS .size_t)
add_header(regoff_t HDR regoff_t.h)
add_header(regmatch_t HDR regmatch_t.h DEPENDS .regoff_t)
add_header(struct_epoll_event HDR struct_epoll_event.h)
add_header(struct_epoll_data HDR struct_epoll_data.h)
add_header(
  float128
  HDR
    float128.h
  DEPENDS
    libc.include.llvm-libc-macros.float_macros
)
add_header(
  cfloat128
  HDR
    cfloat128.h
  DEPENDS
    libc.include.llvm-libc-macros.cfloat128_macros
)
add_header(
  cfloat16
  HDR
    cfloat16.h
  DEPENDS
    libc.include.llvm-libc-macros.cfloat16_macros
)
add_header(fsblkcnt_t HDR fsblkcnt_t.h)
add_header(fsfilcnt_t HDR fsfilcnt_t.h)
add_header(
  struct_statvfs
  HDR
    struct_statvfs.h
  DEPENDS
    .fsblkcnt_t
    .fsfilcnt_t
)
add_header(fsid_t HDR fsid_t.h)
add_header(
  struct_statfs
  HDR
    struct_statfs.h
  DEPENDS
    .fsblkcnt_t
    .fsfilcnt_t
    .fsid_t
)
add_header(locale_t HDR locale_t.h)
add_header(struct_lconv HDR struct_lconv.h)
add_header(int_hk_t HDR int_hk_t.h)
add_header(int_hr_t HDR int_hr_t.h)
add_header(int_k_t HDR int_k_t.h)
add_header(int_lk_t HDR int_lk_t.h)
add_header(int_lr_t HDR int_lr_t.h)
add_header(int_r_t HDR int_r_t.h)
add_header(uint_uhk_t HDR uint_uhk_t.h)
add_header(uint_uhr_t HDR uint_uhr_t.h)
add_header(uint_uk_t HDR uint_uk_t.h)
add_header(uint_ulk_t HDR uint_ulk_t.h)
add_header(uint_ulr_t HDR uint_ulr_t.h)
add_header(uint_ur_t HDR uint_ur_t.h)

# ELF
add_header(Elf32_Addr HDR Elf32_Addr.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf32_Half HDR Elf32_Half.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf32_Lword HDR Elf32_Lword.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf32_Off HDR Elf32_Off.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf32_Sword HDR Elf32_Sword.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf32_Word HDR Elf32_Word.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf32_Xword HDR Elf32_Xword.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf32_auxv_t HDR Elf32_auxv_t.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(
  Elf32_Chdr
  HDR
    Elf32_Chdr.h
  DEPENDS
    .Elf32_Word
)
add_header(
  Elf32_Dyn
  HDR
    Elf32_Dyn.h
  DEPENDS
    .Elf32_Addr
    .Elf32_Sword
    .Elf32_Word
)
add_header(
  Elf32_Ehdr
  HDR
    Elf32_Ehdr.h
  DEPENDS
    .Elf32_Addr
    .Elf32_Half
    .Elf32_Off
    .Elf32_Word
)
add_header(Elf32_Nhdr HDR Elf32_Nhdr.h DEPENDS .Elf32_Word)
add_header(
  Elf32_Phdr
  HDR
    Elf32_Phdr.h
  DEPENDS
    .Elf32_Addr
    .Elf32_Off
    .Elf32_Word
)
add_header(
  Elf32_Rel
  HDR
    Elf32_Rel.h
  DEPENDS
    .Elf32_Addr
    .Elf32_Word
)
add_header(
  Elf32_Rela
  HDR
    Elf32_Rela.h
  DEPENDS
    .Elf32_Addr
    .Elf32_Sword
    .Elf32_Word
)
add_header(
  Elf32_Shdr
  HDR
    Elf32_Shdr.h
  DEPENDS
    .Elf32_Addr
    .Elf32_Off
    .Elf32_Word
)
add_header(
  Elf32_Sym
  HDR
    Elf32_Sym.h
  DEPENDS
    .Elf32_Addr
    .Elf32_Half
    .Elf32_Word
)
add_header(
  Elf32_Verdaux
  HDR
    Elf32_Verdaux.h
  DEPENDS
    .Elf32_Word
)
add_header(
  Elf32_Verdef
  HDR
    Elf32_Verdef.h
  DEPENDS
    .Elf32_Half
    .Elf32_Word
)
add_header(
  Elf32_Vernaux
  HDR
    Elf32_Vernaux.h
  DEPENDS
    .Elf32_Half
    .Elf32_Word
)
add_header(
  Elf32_Verneed
  HDR
    Elf32_Verneed.h
  DEPENDS
    .Elf32_Half
    .Elf32_Word
)
add_header(
  Elf32_Versym
  HDR
    Elf32_Versym.h
  DEPENDS
    .Elf32_Half
)

add_header(Elf64_Addr HDR Elf64_Addr.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf64_Half HDR Elf64_Half.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf64_Lword HDR Elf64_Lword.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf64_Off HDR Elf64_Off.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf64_Sword HDR Elf64_Sword.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf64_Sxword HDR Elf64_Sxword.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf64_Word HDR Elf64_Word.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf64_Xword HDR Elf64_Xword.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(Elf64_auxv_t HDR Elf64_auxv_t.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(
  Elf64_Chdr
  HDR
    Elf64_Chdr.h
  DEPENDS
    .Elf64_Word
    .Elf64_Xword
)
add_header(
  Elf64_Dyn
  HDR
    Elf64_Dyn.h
  DEPENDS
    .Elf64_Addr
    .Elf64_Off
    .Elf64_Sxword
    .Elf64_Xword
)
add_header(
  Elf64_Ehdr
  HDR
    Elf64_Ehdr.h
  DEPENDS
    .Elf64_Addr
    .Elf64_Half
    .Elf64_Off
    .Elf64_Word
)
add_header(Elf64_Nhdr HDR Elf64_Nhdr.h DEPENDS .Elf64_Word)
add_header(
  Elf64_Phdr
  HDR
    Elf64_Phdr.h
  DEPENDS
    .Elf64_Addr
    .Elf64_Off
    .Elf64_Word
    .Elf64_Xword
)
add_header(
  Elf64_Rel
  HDR
    Elf64_Rel.h
  DEPENDS
    .Elf64_Addr
    .Elf64_Xword
)
add_header(
  Elf64_Rela
  HDR
    Elf64_Rela.h
  DEPENDS
    .Elf64_Addr
    .Elf64_Sxword
    .Elf64_Xword
)
add_header(
  Elf64_Shdr
  HDR
    Elf64_Shdr.h
  DEPENDS
    .Elf64_Addr
    .Elf64_Off
    .Elf64_Word
    .Elf64_Xword
)
add_header(
  Elf64_Sym
  HDR
    Elf64_Sym.h
  DEPENDS
    .Elf64_Addr
    .Elf64_Half
    .Elf64_Word
    .Elf64_Xword
)
add_header(
  Elf64_Verdaux
  HDR
    Elf64_Verdaux.h
  DEPENDS
    .Elf64_Word
)
add_header(
  Elf64_Verdef
  HDR
    Elf64_Verdef.h
  DEPENDS
    .Elf64_Half
    .Elf64_Word
)
add_header(
  Elf64_Vernaux
  HDR
    Elf64_Vernaux.h
  DEPENDS
    .Elf64_Half
    .Elf64_Word
)
add_header(
  Elf64_Verneed
  HDR
    Elf64_Verneed.h
  DEPENDS
    .Elf64_Half
    .Elf64_Word
)
add_header(
  Elf64_Versym
  HDR
    Elf64_Versym.h
  DEPENDS
    .Elf64_Half
)

# Extended ELF records used by class-independent object readers.
add_header(Elf32_Section HDR Elf32_Section.h DEPENDS .Elf32_Half)
add_header(Elf32_Relr HDR Elf32_Relr.h DEPENDS .Elf32_Word)
add_header(Elf32_Syminfo HDR Elf32_Syminfo.h DEPENDS .Elf32_Half)
add_header(Elf32_Move HDR Elf32_Move.h DEPENDS .Elf32_Xword .Elf32_Half .Elf32_Word)
add_header(Elf32_Lib HDR Elf32_Lib.h DEPENDS .Elf32_Word)
add_header(Elf64_Section HDR Elf64_Section.h DEPENDS .Elf64_Half)
add_header(Elf64_Relr HDR Elf64_Relr.h DEPENDS .Elf64_Xword)
add_header(Elf64_Syminfo HDR Elf64_Syminfo.h DEPENDS .Elf64_Half)
add_header(Elf64_Move HDR Elf64_Move.h DEPENDS .Elf64_Xword .Elf64_Half)
add_header(Elf64_Lib HDR Elf64_Lib.h DEPENDS .Elf64_Word)
add_header(Elf32_Sxword HDR Elf32_Sxword.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

# Arch-specific types
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_ARCHITECTURE})
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_ARCHITECTURE})
endif()

add_type_header(mcontext_t HDR mcontext_t.h)
add_type_header(ucontext_t HDR ucontext_t.h)
add_type_header(struct_user_regs_struct HDR struct_user_regs_struct.h)

# UEFI
add_header(EFI_GUID HDR EFI_GUID.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(EFI_CONFIGURATION_TABLE HDR EFI_CONFIGURATION_TABLE.h DEPENDS .EFI_GUID)

add_header(EFI_PHYSICAL_ADDRESS HDR EFI_PHYSICAL_ADDRESS.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(EFI_VIRTUAL_ADDRESS HDR EFI_VIRTUAL_ADDRESS.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

add_header(EFI_MEMORY_DESCRIPTOR
  HDR
    EFI_MEMORY_DESCRIPTOR.h
  DEPENDS
    libc.include.llvm-libc-macros.stdint_macros
    .EFI_PHYSICAL_ADDRESS
    .EFI_VIRTUAL_ADDRESS
)

add_header(EFI_ALLOCATE_TYPE HDR EFI_ALLOCATE_TYPE.h)
add_header(EFI_EVENT HDR EFI_EVENT.h)
add_header(EFI_INTERFACE_TYPE HDR EFI_INTERFACE_TYPE.h)
add_header(EFI_LOCATE_SEARCH_TYPE HDR EFI_LOCATE_SEARCH_TYPE.h)
add_header(EFI_MEMORY_TYPE HDR EFI_MEMORY_TYPE.h)
add_header(EFI_HANDLE HDR EFI_HANDLE.h)
add_header(EFI_TIME HDR EFI_TIME.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
add_header(EFI_TIMER_DELAY HDR EFI_TIMER_DELAY.h)
add_header(EFI_TPL HDR EFI_TPL.h DEPENDS .size_t)
add_header(EFI_STATUS HDR EFI_STATUS.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

add_header(EFI_OPEN_PROTOCOL_INFORMATION_ENTRY
  HDR
    EFI_OPEN_PROTOCOL_INFORMATION_ENTRY.h
  DEPENDS
    libc.include.llvm-libc-macros.stdint_macros
    .EFI_HANDLE
)

add_header(EFI_CAPSULE
  HDR
    EFI_CAPSULE.h
  DEPENDS
    libc.include.llvm-libc-macros.stdint_macros
    .EFI_GUID
)

add_header(EFI_TABLE_HEADER
  HDR
    EFI_TABLE_HEADER.h
  DEPENDS
    libc.include.llvm-libc-macros.stdint_macros
)

add_header(EFI_DEVICE_PATH_PROTOCOL
  HDR
    EFI_DEVICE_PATH_PROTOCOL.h
  DEPENDS
    libc.include.llvm-libc-macros.stdint_macros
)

add_header(EFI_SIMPLE_TEXT_INPUT_PROTOCOL
  HDR
    EFI_SIMPLE_TEXT_INPUT_PROTOCOL.h
  DEPENDS
    libc.include.llvm-libc-macros.EFIAPI_macros
    libc.include.llvm-libc-macros.stdint_macros
    .EFI_EVENT
    .EFI_STATUS
    .char16_t
)

add_header(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL
  HDR
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL.h
  DEPENDS
    libc.include.llvm-libc-macros.EFIAPI_macros
    libc.include.llvm-libc-macros.stdint_macros
    .EFI_STATUS
    .size_t
)

add_header(EFI_BOOT_SERVICES
  HDR
    EFI_BOOT_SERVICES.h
  DEPENDS
    libc.include.llvm-libc-macros.EFIAPI_macros
    .EFI_ALLOCATE_TYPE
    .EFI_DEVICE_PATH_PROTOCOL
    .EFI_EVENT
    .EFI_INTERFACE_TYPE
    .EFI_LOCATE_SEARCH_TYPE
    .EFI_MEMORY_DESCRIPTOR
    .EFI_MEMORY_TYPE
    .EFI_OPEN_PROTOCOL_INFORMATION_ENTRY
    .EFI_PHYSICAL_ADDRESS
    .EFI_STATUS
    .EFI_TABLE_HEADER
    .EFI_TIMER_DELAY
    .EFI_TPL
    .char16_t
)

add_header(EFI_RUNTIME_SERVICES
  HDR
    EFI_RUNTIME_SERVICES.h
  DEPENDS
    .EFI_CAPSULE
    .EFI_STATUS
    .EFI_TABLE_HEADER
    .EFI_TIME
    .char16_t
)

add_header(EFI_SYSTEM_TABLE
  HDR
    EFI_SYSTEM_TABLE.h
  DEPENDS
    .EFI_BOOT_SERVICES
    .EFI_CONFIGURATION_TABLE
    .EFI_HANDLE
    .EFI_RUNTIME_SERVICES
    .EFI_SIMPLE_TEXT_INPUT_PROTOCOL
    .EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL
    .EFI_STATUS
    .EFI_TABLE_HEADER
    .char16_t
)
add_header(__action_closure_fn_t
  HDR
    __action_closure_fn_t.h
  DEPENDS
    .posix_tnode
    .VISIT
)
add_header(__action_fn_t
  HDR
    __action_fn_t.h
  DEPENDS
    .posix_tnode
    .VISIT
)
add_header(__free_fn_t HDR __free_fn_t.h)

add_header(struct_spwd HDR struct_spwd.h)
add_header(struct_utmp HDR struct_utmp.h DEPENDS .pid_t .struct_timeval)
add_header(struct_utmpx HDR struct_utmpx.h DEPENDS .struct_utmp)
add_header(ns_class HDR ns_class.h)
add_header(ns_flag HDR ns_flag.h)
add_header(ns_header HDR ns_header.h)
add_header(ns_opcode HDR ns_opcode.h)
add_header(ns_sect HDR ns_sect.h)
add_header(ns_type HDR ns_type.h)
add_header(ns_msg HDR ns_msg.h DEPENDS .ns_sect .ns_flag)
add_header(ns_rr HDR ns_rr.h DEPENDS .ns_class .ns_type
  libc.include.llvm-libc-macros.arpa_nameser_macros)
add_header(FTS HDR FTS.h DEPENDS .size_t .dev_t .ino_t .nlink_t)
add_header(FTSENT HDR FTSENT.h DEPENDS .FTS)
add_header(__fts_compare_t HDR __fts_compare_t.h DEPENDS .FTS)
add_header(glob_t HDR glob_t.h DEPENDS .size_t)
add_header(iconv_t HDR iconv_t.h)
add_header(wordexp_t HDR wordexp_t.h DEPENDS .size_t)
add_header(struct_FTW HDR struct_FTW.h)
add_header(__nftw_func_t HDR __nftw_func_t.h DEPENDS .struct_FTW .struct_stat)
add_header(__glob_errfunc_t HDR __glob_errfunc_t.h)

add_header(quad_t HDR quad_t.h)
add_header(u_quad_t HDR u_quad_t.h)
add_header(u_int64_t HDR u_int64_t.h)
add_header(fd_mask HDR fd_mask.h)

add_header(struct_in_pktinfo HDR struct_in_pktinfo.h DEPENDS .struct_in_addr)

add_header(struct_in6_pktinfo HDR struct_in6_pktinfo.h DEPENDS .struct_in6_addr)

add_header(struct_ifaddrs HDR struct_ifaddrs.h)

add_header(struct_inotify_event HDR struct_inotify_event.h)

add_header(struct_ether_addr HDR struct_ether_addr.h)

add_header(struct_timex HDR struct_timex.h DEPENDS .struct_timeval)

add_header(struct_shminfo HDR struct_shminfo.h)
add_header(struct_msginfo HDR struct_msginfo.h)

add_header(struct_signalfd_siginfo HDR struct_signalfd_siginfo.h)

add_header(struct_statx HDR struct_statx.h)

add_header(struct_file_handle HDR struct_file_handle.h)

add_header(struct_dqblk HDR struct_dqblk.h)

add_header(struct_dqinfo HDR struct_dqinfo.h)

add_type_header(eventfd_t HDR eventfd_t.h)

add_header(struct_group_filter HDR struct_group_filter.h DEPENDS .struct_sockaddr_storage libc.include.llvm-libc-macros.stdint_macros)

add_header(struct_dirent64 HDR struct_dirent64.h DEPENDS .struct_dirent)
add_header(__dirent64_filter_t HDR __dirent64_filter_t.h DEPENDS .struct_dirent64)
add_header(__dirent64_compare_t HDR __dirent64_compare_t.h DEPENDS .struct_dirent64)

add_header(blkcnt64_t HDR blkcnt64_t.h DEPENDS .blkcnt_t)
add_header(fsblkcnt64_t HDR fsblkcnt64_t.h DEPENDS .fsblkcnt_t)
add_header(fsfilcnt64_t HDR fsfilcnt64_t.h DEPENDS .fsfilcnt_t)
add_header(rlim64_t HDR rlim64_t.h DEPENDS .rlim_t)
add_header(fpos64_t HDR fpos64_t.h DEPENDS .fpos_t)
add_header(struct_stat64 HDR struct_stat64.h DEPENDS .struct_stat .off64_t .ino64_t .blkcnt64_t)
add_header(struct_statfs64 HDR struct_statfs64.h DEPENDS .struct_statfs .fsblkcnt64_t .fsfilcnt64_t)
add_header(struct_statvfs64 HDR struct_statvfs64.h DEPENDS .struct_statvfs .fsblkcnt64_t .fsfilcnt64_t)
add_header(struct_rlimit64 HDR struct_rlimit64.h DEPENDS .struct_rlimit .rlim64_t)

add_header(__ftw64_func_t HDR __ftw64_func_t.h DEPENDS .struct_stat64 .struct_FTW)

add_header(__nftw64_func_t HDR __nftw64_func_t.h DEPENDS .struct_stat64 .struct_FTW)

add_header(__res_state_data HDR __res_state_data.h)
add_header(struct___res_state HDR struct___res_state.h DEPENDS .struct_sockaddr_in .struct_sockaddr_storage .__res_state_data)
add_header(res_state HDR res_state.h DEPENDS .struct___res_state)

add_type_header(__clone_func_t HDR __clone_func_t.h)

add_header(struct_ifconf HDR struct_ifconf.h DEPENDS .struct_ifreq)
add_header(struct_lastlog HDR struct_lastlog.h DEPENDS .time_t)

add_header(struct_utimbuf HDR struct_utimbuf.h DEPENDS .time_t)

add_header(struct_ar_hdr HDR struct_ar_hdr.h)

add_header(struct_osockaddr HDR struct_osockaddr.h)

add_header(struct_ip6_mtuinfo HDR struct_ip6_mtuinfo.h DEPENDS libc.include.llvm-libc-macros.stdint_macros .struct_sockaddr_in6)

add_header(struct_tcp_info HDR struct_tcp_info.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

add_header(struct_tcp_md5sig HDR struct_tcp_md5sig.h DEPENDS libc.include.llvm-libc-macros.stdint_macros .struct_sockaddr_storage)

add_header(struct_tcp_diag_md5sig HDR struct_tcp_diag_md5sig.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

add_header(struct_tcp_ao_add HDR struct_tcp_ao_add.h DEPENDS libc.include.llvm-libc-macros.stdint_macros .struct_sockaddr_storage)

add_header(struct_tcp_ao_del HDR struct_tcp_ao_del.h DEPENDS libc.include.llvm-libc-macros.stdint_macros .struct_sockaddr_storage)

add_header(struct_tcp_ao_info_opt HDR struct_tcp_ao_info_opt.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

add_header(struct_tcp_ao_getsockopt HDR struct_tcp_ao_getsockopt.h DEPENDS libc.include.llvm-libc-macros.stdint_macros .struct_sockaddr_storage)

add_header(struct_tcp_ao_repair HDR struct_tcp_ao_repair.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

add_header(struct_tcp_repair_opt HDR struct_tcp_repair_opt.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

add_header(struct_tcp_cookie_transactions HDR struct_tcp_cookie_transactions.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

add_header(struct_tcp_repair_window HDR struct_tcp_repair_window.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

add_header(struct_tcp_zerocopy_receive HDR struct_tcp_zerocopy_receive.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

add_header(struct_tcphdr HDR struct_tcphdr.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)

add_header(tcp_seq HDR tcp_seq.h DEPENDS libc.include.llvm-libc-macros.stdint_macros)
