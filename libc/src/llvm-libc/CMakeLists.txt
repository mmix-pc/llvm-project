if(NOT LIBC_TARGET_ARCHITECTURE_IS_MMIX OR
   NOT LIBC_MMIX_BUILD_THREADED_LIBC OR
   NOT LIBC_MMIX_BUILD_CANCELLATION_WINDOWS OR
   NOT LIBC_MMIX_BUILD_UNWIND_ROOTS)
  return()
endif()
foreach(entry __llvm_libc_thread_sync_query_v1 __llvm_libc_thread_sync_syscall6_v1)
  set(source thread_sync.cpp)
  if(entry STREQUAL "__llvm_libc_thread_sync_query_v1")
    set(source thread_sync_query.cpp)
  endif()
  add_entrypoint_object(${entry}
    SRCS ${source} HDRS thread_sync.h
    DEPENDS libc.include.llvm_libc_thread_sync libc.include.pthread
      libc.src.__support.common libc.src.errno.errno libc.hdr.errno_macros
      libc.src.__support.threads.linux.mmix.credentials
      libc.src.__support.threads.linux.mmix.cancellation
      libc.src.__support.threads.linux.mmix.unwind_root
      libc.src.__support.OSUtil.linux.mmix.syscall libc.include.sys_syscall
    COMPILE_OPTIONS -fno-lto -I${LIBC_SOURCE_DIR}/../libunwind/include)
endforeach()
