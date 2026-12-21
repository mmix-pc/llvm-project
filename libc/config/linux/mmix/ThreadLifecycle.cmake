include(${CMAKE_CURRENT_LIST_DIR}/RuntimeMode.cmake)
if(NOT LIBC_MMIX_BUILD_THREAD_LIFECYCLE)
  return()
endif()
mmix_check_runtime_mode()
if(LIBC_MMIX_BUILD_COORDINATED_FORK)
  list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_atfork
    libc.src.unistd.execve)
endif()
if(LIBC_MMIX_BUILD_PTHREAD_CLOCKS)
  list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_getcpuclockid
    libc.src.time.clock_gettime)
endif()
if(LIBC_MMIX_BUILD_CONCURRENCY_HINTS)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.pthread.pthread_getconcurrency libc.src.pthread.pthread_setconcurrency)
endif()
if(LIBC_MMIX_BUILD_PTHREAD_SCHEDULING)
  foreach(operation sched_get_priority_min sched_get_priority_max
      sched_getparam sched_getscheduler
      sched_setparam sched_setscheduler sched_rr_get_interval
      sched_setaffinity sched_getaffinity sched_getcpu
      __sched_setcpuzero __sched_setcpuset __sched_getcpuisset __sched_cpuequal
      __sched_cpualloc __sched_cpufree __sched_getcpucount __sched_clrcpuset
      __sched_andcpuset __sched_orcpuset __sched_xorcpuset)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.sched.${operation})
  endforeach()
  foreach(operation getschedparam setschedparam setschedprio
      attr_getschedparam attr_setschedparam attr_getschedpolicy attr_setschedpolicy
      attr_getinheritsched attr_setinheritsched attr_getscope attr_setscope)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_${operation})
  endforeach()
endif()
list(APPEND TARGET_LIBC_ENTRYPOINTS
  libc.src.stdlib.atexit
  libc.src.stdlib.exit
  libc.src.unistd.environ
  libc.src.errno.program_invocation_name
  libc.src.errno.program_invocation_short_name
  libc.src.compiler.__stack_chk_fail)
if(LIBC_MMIX_BUILD_PTHREAD_CREATION)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.pthread.pthread_create
    libc.src.pthread.pthread_self
    libc.src.pthread.pthread_equal
    libc.src.pthread.pthread_getname_np
    libc.src.pthread.pthread_setname_np
    libc.src.pthread.pthread_getstack_np
    libc.src.threads.thrd_current
    libc.src.threads.thrd_create
    libc.src.threads.thrd_equal
    libc.src.threads.thrd_yield
    libc.src.pthread.pthread_attr_init
    libc.src.pthread.pthread_attr_destroy
    libc.src.pthread.pthread_attr_getdetachstate
    libc.src.pthread.pthread_attr_setdetachstate
    libc.src.pthread.pthread_attr_getguardsize
    libc.src.pthread.pthread_attr_setguardsize
    libc.src.pthread.pthread_attr_getstack
    libc.src.pthread.pthread_attr_setstack
    libc.src.pthread.pthread_attr_getstacksize
    libc.src.pthread.pthread_attr_setstacksize)
endif()
if(LIBC_MMIX_BUILD_PTHREAD_LIFECYCLE)
  if(LIBC_MMIX_BUILD_FORCED_EXIT)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.threads.thrd_exit)
  endif()
  if(LIBC_MMIX_BUILD_CANCELLATION_WINDOWS)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.threads.thrd_join)
  endif()
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.pthread.pthread_join
    libc.src.pthread.pthread_detach
    libc.src.threads.thrd_detach
    libc.src.pthread.pthread_exit)
endif()
if(LIBC_MMIX_BUILD_PTHREAD_MUTEX)
  foreach(operation init destroy lock trylock unlock)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.threads.mtx_${operation})
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_mutex_${operation})
  endforeach()
  foreach(operation init destroy gettype settype getrobust setrobust getpshared setpshared)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_mutexattr_${operation})
  endforeach()
endif()
if(LIBC_MMIX_BUILD_ROBUST_MUTEX)
  list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_mutex_consistent)
endif()
if(LIBC_MMIX_BUILD_PI_MUTEX)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.pthread.pthread_mutexattr_getprotocol
    libc.src.pthread.pthread_mutexattr_setprotocol)
endif()
if(LIBC_MMIX_BUILD_PROTECT_MUTEX)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.pthread.pthread_mutexattr_getprioceiling
    libc.src.pthread.pthread_mutexattr_setprioceiling
    libc.src.pthread.pthread_mutex_getprioceiling
    libc.src.pthread.pthread_mutex_setprioceiling)
endif()
if(LIBC_MMIX_BUILD_PTHREAD_COND)
  if(LIBC_MMIX_BUILD_CANCELLATION_WINDOWS)
    foreach(operation init destroy wait signal broadcast timedwait)
      list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.threads.cnd_${operation})
    endforeach()
  endif()
  foreach(operation init destroy wait signal broadcast timedwait clockwait)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_cond_${operation})
  endforeach()
  foreach(operation init destroy getclock setclock getpshared setpshared)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_condattr_${operation})
  endforeach()
endif()
if(LIBC_MMIX_BUILD_TIMED_MUTEX)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.threads.mtx_timedlock
    libc.src.pthread.pthread_mutex_timedlock
    libc.src.pthread.pthread_mutex_clocklock)
endif()
if(LIBC_MMIX_BUILD_PTHREAD_RWLOCK)
  foreach(operation init destroy rdlock wrlock tryrdlock trywrlock
                    timedrdlock timedwrlock clockrdlock clockwrlock unlock)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_rwlock_${operation})
  endforeach()
  foreach(operation init destroy getpshared setpshared getkind_np setkind_np)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_rwlockattr_${operation})
  endforeach()
endif()
if(LIBC_MMIX_BUILD_PTHREAD_BARRIER)
  foreach(operation init destroy wait)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_barrier_${operation})
  endforeach()
  foreach(operation init destroy getpshared setpshared)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_barrierattr_${operation})
  endforeach()
endif()
if(LIBC_MMIX_BUILD_PTHREAD_SPIN)
  foreach(operation init destroy lock trylock unlock)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_spin_${operation})
  endforeach()
endif()
if(LIBC_MMIX_BUILD_PTHREAD_ONCE)
  list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.threads.call_once)
  list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_once)
endif()
if(LIBC_MMIX_BUILD_PTHREAD_TSS)
  foreach(operation create delete get set)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.threads.tss_${operation})
  endforeach()
  foreach(operation key_create key_delete getspecific setspecific)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_${operation})
  endforeach()
endif()
if(LIBC_MMIX_BUILD_PTHREAD_SIGNALS)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.signal.pthread_kill
    libc.src.signal.pthread_sigmask)
endif()
if(LIBC_MMIX_BUILD_CONCURRENT_STDIO)
  set(mmix_concurrent_stdio_generic fopen fclose fread fwrite fflush fseek ftell
    ferror feof clearerr fputc fgetc fputs fgets ungetc
    fread_unlocked fwrite_unlocked)
  foreach(operation IN LISTS mmix_concurrent_stdio_generic)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.stdio.${operation})
  endforeach()
  foreach(operation stdin stdout stderr fdopen setvbuf setbuf flockfile funlockfile)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.stdio.${operation})
  endforeach()
endif()
set(TARGET_LLVMLIBC_ENTRYPOINTS ${TARGET_LIBC_ENTRYPOINTS})
if(NOT LLVM_LIBC_FULL_BUILD OR NOT CMAKE_CROSSCOMPILING OR
   NOT CMAKE_BUILD_TYPE STREQUAL "Release" OR LLVM_LIBC_INCLUDE_SCUDO OR
   LIBC_CONF_TIMEOUT_ENSURE_MONOTONICITY OR
   NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR
   NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "mmix")
  message(FATAL_ERROR "MMIX internal lifecycle requires cross Linux Release, full libc and untimed storage without Scudo")
endif()

# Deliberately not libc.a: select real upstream internal fixed-capacity callback
# storage, excluding the public packaging allocator and unqualified consumers.
function(mmix_configure_thread_lifecycle)
  set(mmix_lifecycle_objects
    libc.src.__support.threads.thread
    libc.src.errno.errno
    libc.src.__support.OSUtil.linux.linux_util
    libc.src.__support.OSUtil.linux.mmix.syscall_asm
    libc.src.stdlib.atexit.__internal__
    libc.src.stdlib.exit.__internal__
    libc.src.unistd.environ
    libc.src.errno.program_invocation_name
    libc.src.errno.program_invocation_short_name
    libc.src.compiler.generic.__stack_chk_fail
    libc.src.string.memcpy
    libc.src.string.memmove
    libc.src.string.memset
    libc.src.string.memcmp
    libc.src.signal.linux.mmix.signal_trampoline
    libc.src.setjmp.mmix.jump_fail)
  # Thread creation and teardown participate in credential rendezvous even
  # when the public credential-changing interfaces are not selected.
  foreach(provider main_thread tls lifecycle credentials resources thread_entry
                   thread_start thread_create thread_finish thread_reclaim thread_join
                   thread_detach thread_signal thread_reaper_service)
    list(APPEND mmix_lifecycle_objects
      libc.src.__support.threads.linux.mmix.${provider})
  endforeach()
  if(LIBC_MMIX_BUILD_PTHREAD_CREATION)
    list(APPEND mmix_lifecycle_objects
      libc.src.__support.threads.linux.mmix.thread_adapter
      libc.src.pthread.pthread_create
      libc.src.pthread.pthread_self
      libc.src.pthread.pthread_equal)
    foreach(provider pthread_attr_init pthread_attr_destroy
                     pthread_attr_getdetachstate pthread_attr_setdetachstate
                     pthread_attr_getguardsize pthread_attr_setguardsize
                     pthread_attr_getstack pthread_attr_setstack
                     pthread_attr_getstacksize pthread_attr_setstacksize)
      list(APPEND mmix_lifecycle_objects libc.src.pthread.${provider})
    endforeach()
    set(mmix_lifecycle_excluded
      "pthread_join;pthread_detach;pthread_exit;concurrent-libc;malloc;stdio;TSS;nontrivial-TLS;cancellation;fork;dynamic-linking")
  else()
    set(mmix_lifecycle_excluded
      "pthread;concurrent-libc;malloc;stdio;TSS;nontrivial-TLS;cancellation;fork;dynamic-linking")
  endif()
  if(LIBC_MMIX_BUILD_PTHREAD_LIFECYCLE)
    list(APPEND mmix_lifecycle_objects
      libc.src.pthread.pthread_join
      libc.src.pthread.pthread_detach
      libc.src.pthread.pthread_exit)
    set(mmix_lifecycle_excluded
      "concurrent-libc;malloc;stdio;TSS;nontrivial-TLS;cancellation;fork;dynamic-linking")
  endif()
  if(LIBC_MMIX_BUILD_PTHREAD_MUTEX)
    foreach(operation init destroy lock trylock unlock)
      list(APPEND mmix_lifecycle_objects libc.src.pthread.pthread_mutex_${operation})
    endforeach()
    foreach(operation init destroy gettype settype getrobust setrobust getpshared setpshared)
      list(APPEND mmix_lifecycle_objects libc.src.pthread.pthread_mutexattr_${operation})
    endforeach()
  endif()
  if(LIBC_MMIX_BUILD_PTHREAD_COND)
    foreach(operation init destroy wait signal broadcast timedwait clockwait)
      list(APPEND mmix_lifecycle_objects libc.src.pthread.pthread_cond_${operation})
    endforeach()
    foreach(operation init destroy getclock setclock getpshared setpshared)
      list(APPEND mmix_lifecycle_objects libc.src.pthread.pthread_condattr_${operation})
    endforeach()
  endif()
  if(LIBC_MMIX_BUILD_PTHREAD_ONCE)
    list(APPEND mmix_lifecycle_objects
      libc.src.pthread.pthread_once
      libc.src.__support.threads.linux.mmix.once)
  endif()
  if(LIBC_MMIX_BUILD_PTHREAD_TSS)
    foreach(operation key_create key_delete getspecific setspecific)
      list(APPEND mmix_lifecycle_objects libc.src.pthread.pthread_${operation})
    endforeach()
    list(REMOVE_ITEM mmix_lifecycle_excluded TSS)
  endif()
  if(LIBC_MMIX_BUILD_PTHREAD_SIGNALS)
    list(APPEND mmix_lifecycle_objects
      libc.src.signal.linux.pthread_kill
      libc.src.signal.linux.pthread_sigmask)
  endif()
  if(LIBC_MMIX_BUILD_CONCURRENT_ALLOCATION)
    list(APPEND mmix_lifecycle_objects
      libc.src.stdlib.linux.mmix.allocator
      libc.src.__support.OSUtil.linux.mmix.heap
      libc.src.__support.freelist
      libc.src.__support.freetrie
      libc.src.__support.CPP.new)
    foreach(operation malloc free calloc realloc aligned_alloc posix_memalign)
      list(APPEND mmix_lifecycle_objects libc.src.stdlib.linux.mmix.${operation})
    endforeach()
    list(REMOVE_ITEM mmix_lifecycle_excluded malloc)
  endif()
  if(LIBC_MMIX_BUILD_CONCURRENT_STDIO)
    list(APPEND mmix_lifecycle_objects
      libc.src.__support.File.file
      libc.src.__support.File.linux.file)
    foreach(operation IN LISTS mmix_concurrent_stdio_generic)
      if(operation STREQUAL "fclose" AND LIBC_MMIX_BUILD_CANCELLATION_RUNTIME_LOCKS)
        list(APPEND mmix_lifecycle_objects libc.src.stdio.linux.fclose)
      else()
        list(APPEND mmix_lifecycle_objects libc.src.stdio.generic.${operation})
      endif()
    endforeach()
    foreach(operation stdin stdout stderr fdopen)
      list(APPEND mmix_lifecycle_objects libc.src.stdio.linux.${operation})
    endforeach()
    foreach(operation setvbuf setbuf flockfile funlockfile)
      list(APPEND mmix_lifecycle_objects libc.src.stdio.${operation})
    endforeach()
    list(REMOVE_ITEM mmix_lifecycle_excluded stdio)
  endif()
  set_property(DIRECTORY PROPERTY MMIX_THREAD_SUPPORT_OBJECTS
    "${mmix_lifecycle_objects}")
  if(LIBC_MMIX_BUILD_THREADED_LIBC)
    # Public libc uses its own entrypoint variants and CRT ownership. Do not
    # produce a competing internal archive in the public configuration.
    return()
  endif()
  add_library(mmix_libc_thread_lifecycle STATIC)
  foreach(provider IN LISTS mmix_lifecycle_objects)
    if(NOT TARGET ${provider})
      message(FATAL_ERROR "MMIX internal lifecycle is missing provider ${provider}")
    endif()
    target_sources(mmix_libc_thread_lifecycle PRIVATE $<TARGET_OBJECTS:${provider}>)
  endforeach()
  set_target_properties(mmix_libc_thread_lifecycle PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/mmix-thread-lifecycle"
    MMIX_LIFECYCLE_OBJECT_TARGETS "${mmix_lifecycle_objects}")
  add_dependencies(mmix_libc_thread_lifecycle libc.startup.linux.mmix.crt1)
  file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/mmix-thread-lifecycle/Inputs.cmake" CONTENT
  "set(MMIX_LIFECYCLE_ARCHIVE \"$<TARGET_FILE:mmix_libc_thread_lifecycle>\")
  set(MMIX_LIFECYCLE_CRT1 \"$<TARGET_OBJECTS:libc.startup.linux.mmix.crt1>\")
  set(MMIX_LIFECYCLE_PROVIDERS \"${mmix_lifecycle_objects}\")
  set(MMIX_LIFECYCLE_NAMESPACE \"${LIBC_NAMESPACE}\")
  set(MMIX_LIFECYCLE_HEADERS \"${LIBC_INCLUDE_DIR}\")
  set(MMIX_LIFECYCLE_THREAD_MODE \"${LIBC_CONF_THREAD_MODE}\")
  set(MMIX_LIFECYCLE_ERRNO_MODE \"${LIBC_CONF_ERRNO_MODE}\")
  set(MMIX_LIFECYCLE_CALLBACK_CAPACITY 1024)
  set(MMIX_LIFECYCLE_EXCLUDED \"${mmix_lifecycle_excluded}\")
  ")
  set(manifest "{}")
  foreach(pair "archive|$<TARGET_FILE:mmix_libc_thread_lifecycle>"
               "crt|$<TARGET_OBJECTS:libc.startup.linux.mmix.crt1>"
               "headers|${LIBC_INCLUDE_DIR}" "uapi|${LIBC_KERNEL_HEADERS}"
               "sysroot|${CMAKE_SYSROOT}"
               "namespace|${LIBC_NAMESPACE}")
    string(REPLACE "|" ";" pair "${pair}")
    list(GET pair 0 key)
    list(GET pair 1 value)
    string(JSON manifest SET "${manifest}" "${key}" "\"${value}\"")
  endforeach()
  file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/mmix-thread-lifecycle/inputs.json"
    CONTENT "${manifest}\n")
endfunction()
cmake_language(DEFER CALL mmix_configure_thread_lifecycle)
