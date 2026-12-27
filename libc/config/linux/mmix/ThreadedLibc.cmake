option(LIBC_MMIX_INSTALL_THREADED_RUNTIME
  "Install the static MMIX Linux pthread libc and startup objects" OFF)
if(NOT LIBC_MMIX_BUILD_THREADED_LIBC)
  if(LIBC_MMIX_INSTALL_THREADED_RUNTIME)
    message(FATAL_ERROR "MMIX pthread installation requires the public threaded libc")
  endif()
  return()
endif()
mmix_check_runtime_mode()
include(${CMAKE_CURRENT_LIST_DIR}/AtomicFallback.cmake)

# The Linux CRT owns the AT_RANDOM guard and its failure entrypoint. The
# internal archive's fixed-guard fallback must not enter this composition.
list(REMOVE_ITEM TARGET_LIBC_ENTRYPOINTS libc.src.compiler.__stack_chk_fail)

# Supplement the optional Unix families with required pthread providers.
# Fork and credential wrappers retain their target-owned coordination rules.
list(APPEND TARGET_LIBC_ENTRYPOINTS
  libc.src.fmtmsg.fmtmsg
  libc.src.unistd.fork
  libc.src.unistd._Fork
  libc.src.stdlib.system
  libc.src.unistd.vfork
  libc.src.spawn.posix_spawn
  libc.src.spawn.posix_spawnp
  libc.src.stdio.popen
  libc.src.stdio.pclose
  libc.src.unistd.setuid
  libc.src.unistd.setgid
  libc.src.unistd.seteuid
  libc.src.unistd.setegid
  libc.src.unistd.getresuid
  libc.src.unistd.getresgid
  libc.src.unistd.setreuid
  libc.src.unistd.setregid
  libc.src.unistd.setresuid
  libc.src.unistd.setresgid
  libc.src.stdlib.getenv
  libc.src.stdlib.secure_getenv
  libc.src.unistd.gethostid
  libc.src.unistd.fexecve
  libc.src.unistd.execlp
  libc.src.unistd.nice
  libc.src.sys.resource.getpriority
  libc.src.sys.resource.setpriority
  libc.src.stdlib.rand
  libc.src.stdlib.srand
  libc.src.string.strtok
  libc.src.string.strtok_r
  libc.src.string.strerror
  libc.src.string.strsignal
  libc.src.locale.setlocale
  libc.src.locale.localeconv
  libc.src.time.localtime
  libc.src.time.localtime_r
  libc.src.time.ctime_r
  libc.src.time.asctime_r
  libc.src.signal.sigaction
  libc.src.signal.sigaltstack
  libc.src.signal.sigemptyset
  libc.src.signal.sigaddset
)
list(REMOVE_DUPLICATES TARGET_LIBC_ENTRYPOINTS)
foreach(operation init destroy addopen adddup2 addclose addchdir addfchdir)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.spawn.posix_spawn_file_actions_${operation})
endforeach()
foreach(operation init destroy getflags setflags getpgroup setpgroup
    getschedparam setschedparam getschedpolicy setschedpolicy
    getsigdefault setsigdefault getsigmask setsigmask)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.spawn.posix_spawnattr_${operation})
endforeach()
if(LIBC_MMIX_BUILD_DEFERRED_CANCELLATION)
  foreach(operation cancel setcancelstate setcanceltype testcancel)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.pthread.pthread_${operation})
  endforeach()
endif()
if(LIBC_MMIX_BUILD_UNWIND_DIAGNOSTICS)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.stdlib.abort
    libc.src.stdio.fprintf)
endif()
include(${CMAKE_CURRENT_LIST_DIR}/CxxRuntimeDependencies.cmake)
if(LIBC_MMIX_BUILD_AIO)
  foreach(operation read write fsync error return cancel suspend)
    list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.aio.aio_${operation})
  endforeach()
  list(APPEND TARGET_LIBC_ENTRYPOINTS libc.src.aio.lio_listio)
endif()
if(LIBC_MMIX_BUILD_SHARED_LIBC)
  # Dynamic-loading entrypoints live in libc; keep explicit -ldl linkable.
  list(APPEND libc_empty_archive_names dl)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.dlfcn.dlopen libc.src.dlfcn.dlsym libc.src.dlfcn.dlerror
    libc.src.dlfcn.dlclose libc.src.dlfcn.dladdr libc.src.dlfcn.dlinfo
    libc.src.link.dl_iterate_phdr)
endif()

if(LIBC_MMIX_BUILD_CANCELLATION_WINDOWS AND LIBC_MMIX_BUILD_UNWIND_ROOTS)
  list(APPEND TARGET_LIBC_ENTRYPOINTS
    libc.src.llvm-libc.__llvm_libc_thread_sync_query_v1
    libc.src.llvm-libc.__llvm_libc_thread_sync_syscall6_v1)
endif()

set(TARGET_LLVMLIBC_ENTRYPOINTS ${TARGET_LIBC_ENTRYPOINTS})
set(mmix_threaded_entrypoints ${TARGET_LIBC_ENTRYPOINTS})

function(mmix_configure_threaded_libc)
  mmix_configure_atomic_fallback()
  get_all_object_file_deps(public_objects "${mmix_threaded_entrypoints}")
  target_sources(libc PRIVATE $<TARGET_OBJECTS:mmix_linux_atomic>)
  list(APPEND public_objects mmix_linux_atomic)
  get_property(internal_objects DIRECTORY PROPERTY MMIX_THREAD_SUPPORT_OBJECTS)
  if(NOT LIBC_MMIX_BUILD_SHARED_LIBC)
    # PIC archive members can retain GD/LD accesses in a static executable.
    list(APPEND internal_objects libc.src.__support.OSUtil.linux.mmix.static_tls)
  endif()
  # Archive collection does not traverse header-library object dependencies.
  # Built-in UTF-8 locales need these tables as well as the public wrappers.
  if(LIBC_MMIX_BUILD_LOCALE)
    list(APPEND internal_objects
      libc.src.__support.wctype.wctype_classification_utils
      libc.src.__support.wctype.wctype_conversion_utils)
  endif()
  # Reuse the real internal support graph, never its private entrypoint variants
  # (notably the fixed-capacity atexit implementation).
  set(support_objects "")
  foreach(provider IN LISTS internal_objects)
    get_target_property(kind ${provider} TARGET_TYPE)
    if(kind STREQUAL OBJECT_LIBRARY)
      collect_object_file_deps(${provider} dependencies)
      list(APPEND support_objects ${dependencies})
    endif()
  endforeach()
  collect_object_file_deps(
    libc.src.__support.threads.linux.mmix.process_operation dependencies)
  list(APPEND support_objects ${dependencies})
  list(REMOVE_DUPLICATES support_objects)
  foreach(provider IN LISTS support_objects)
    if(NOT provider IN_LIST public_objects)
      target_sources(libc PRIVATE $<TARGET_OBJECTS:${provider}>)
      list(APPEND public_objects ${provider})
    endif()
  endforeach()
  foreach(provider IN LISTS public_objects)
    if(NOT TARGET ${provider})
      message(FATAL_ERROR "MMIX threaded libc is missing provider ${provider}")
    endif()
    if(LIBC_MMIX_BUILD_CANCELLATION_RUNTIME_LOCKS)
      # Every frame above an admitted leaf must propagate forced unwind and
      # execute its scope guards. Raw helpers still do not become points.
      foreach(variant "${provider}" "${provider}.__internal__")
        if(TARGET ${variant})
          get_target_property(aliased ${variant} ALIASED_TARGET)
          if(aliased)
            set(actual ${aliased})
          else()
            set(actual ${variant})
          endif()
          get_target_property(type ${actual} TYPE)
          if(type STREQUAL OBJECT_LIBRARY)
            target_compile_options(${actual} PRIVATE
              -fno-lto -fexceptions -funwind-tables)
          endif()
        endif()
      endforeach()
    endif()
  endforeach()
  add_custom_target(mmix_libc_threaded
    DEPENDS libc libc-headers libc.startup.linux.mmix.crt1)
  if(LIBC_MMIX_BUILD_SHARED_LIBC AND LLVM_LIBC_FULL_BUILD)
    add_dependencies(libc empty-dl)
  endif()
  if(LIBC_MMIX_INSTALL_THREADED_RUNTIME)
    # The package builder publishes a profile only after all runtime audits.
    # Do not install the internal state archive or a C++ marker from libc alone.
    install(TARGETS libc ARCHIVE DESTINATION lib${LLVM_LIBDIR_SUFFIX}
      COMPONENT mmix-libc-threaded-runtime)
    install(FILES $<TARGET_OBJECTS:libc.startup.linux.mmix.crt1>
      DESTINATION lib${LLVM_LIBDIR_SUFFIX} COMPONENT mmix-libc-threaded-runtime)
    install(FILES ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/libm.ld
      DESTINATION lib${LLVM_LIBDIR_SUFFIX} RENAME libm.a
      COMPONENT mmix-libc-threaded-runtime)
    if(LIBC_MMIX_BUILD_SHARED_LIBC AND LLVM_LIBC_FULL_BUILD)
      install(FILES ${LIBC_LIBRARY_DIR}/libdl.a
        DESTINATION lib${LLVM_LIBDIR_SUFFIX}
        COMPONENT mmix-libc-threaded-runtime)
    endif()
  endif()
  set(manifest "{}")
  foreach(pair "archive|$<TARGET_FILE:libc>"
               "crt|$<TARGET_OBJECTS:libc.startup.linux.mmix.crt1>"
               "headers|${LIBC_INCLUDE_DIR}" "uapi|${LIBC_KERNEL_HEADERS}"
               "sysroot|${CMAKE_SYSROOT}" "namespace|${LIBC_NAMESPACE}"
               "thread_mode|${LIBC_CONF_THREAD_MODE}"
               "errno_mode|${LIBC_CONF_ERRNO_MODE}"
               "unwind_diagnostics|${LIBC_MMIX_BUILD_UNWIND_DIAGNOSTICS}"
               "unwind_roots|${LIBC_MMIX_BUILD_UNWIND_ROOTS}"
               "signal_cancellation|${LIBC_MMIX_BUILD_SIGNAL_CANCELLATION}"
               "aio|${LIBC_MMIX_BUILD_AIO}"
               "forced_exit|${LIBC_MMIX_BUILD_FORCED_EXIT}"
               "deferred_cancellation|${LIBC_MMIX_BUILD_DEFERRED_CANCELLATION}"
               "cancellation_windows|${LIBC_MMIX_BUILD_CANCELLATION_WINDOWS}"
               "cancellation_runtime_locks|${LIBC_MMIX_BUILD_CANCELLATION_RUNTIME_LOCKS}"
               "asynchronous_cancellation|${LIBC_MMIX_BUILD_ASYNC_CANCELLATION}"
               "extended_pthread|${LIBC_MMIX_BUILD_EXTENDED_PTHREAD}"
               "mutex_types|${LIBC_MMIX_BUILD_MUTEX_TYPES}"
               "timed_mutex|${LIBC_MMIX_BUILD_TIMED_MUTEX}"
               "rwlocks|${LIBC_MMIX_BUILD_PTHREAD_RWLOCK}"
               "barriers|${LIBC_MMIX_BUILD_PTHREAD_BARRIER}"
               "spinlocks|${LIBC_MMIX_BUILD_PTHREAD_SPIN}"
               "process_shared|${LIBC_MMIX_BUILD_PROCESS_SHARED}"
               "robust_mutex|${LIBC_MMIX_BUILD_ROBUST_MUTEX}"
               "pi_mutex|${LIBC_MMIX_BUILD_PI_MUTEX}"
               "protect_mutex|${LIBC_MMIX_BUILD_PROTECT_MUTEX}"
               "pthread_scheduling|${LIBC_MMIX_BUILD_PTHREAD_SCHEDULING}"
               "pthread_clocks|${LIBC_MMIX_BUILD_PTHREAD_CLOCKS}"
               "concurrency_hints|${LIBC_MMIX_BUILD_CONCURRENCY_HINTS}"
               "coordinated_fork|${LIBC_MMIX_BUILD_COORDINATED_FORK}"
               "tls_destructors|${LIBC_MMIX_BUILD_TLS_DESTRUCTORS}"
               "cxx_runtime_dependencies|${LIBC_MMIX_BUILD_CXX_RUNTIME_DEPENDENCIES}")
    string(REPLACE "|" ";" pair "${pair}")
    list(GET pair 0 key)
    list(GET pair 1 value)
    string(JSON manifest SET "${manifest}" "${key}" "\"${value}\"")
  endforeach()
  foreach(kind entrypoints objects)
    if(kind STREQUAL entrypoints)
      set(values ${mmix_threaded_entrypoints})
    else()
      set(values ${public_objects})
    endif()
    set(array "[]")
    set(index 0)
    foreach(value IN LISTS values)
      string(JSON array SET "${array}" ${index} "\"${value}\"")
      math(EXPR index "${index}+1")
    endforeach()
    string(JSON manifest SET "${manifest}" "${kind}" "${array}")
  endforeach()
  file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/mmix-threaded-libc/inputs.json"
    CONTENT "${manifest}\n")
  if(LIBC_MMIX_BUILD_PTHREAD_SCHEDULING)
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/mmix-threaded-libc/scheduling-abi"
      CONTENT "mmix-linux-pthread-attributes-48\n")
  else()
    file(REMOVE "${CMAKE_BINARY_DIR}/mmix-threaded-libc/scheduling-abi")
  endif()
  # Package this alongside libc.a; internal and single-thread archives do not
  # advertise the public static pthread composition to the Clang driver.
  if(NOT LIBC_MMIX_BUILD_UNWIND_DIAGNOSTICS)
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/mmix-threaded-libc/mmix-libc-profile"
      CONTENT "mmix-linux-static-pthread-c-v1\n")
  else()
    # Preparation must not retain a stale installed-profile marker.
    file(REMOVE "${CMAKE_BINARY_DIR}/mmix-threaded-libc/mmix-libc-profile")
  endif()
endfunction()
cmake_language(DEFER CALL mmix_configure_threaded_libc)
