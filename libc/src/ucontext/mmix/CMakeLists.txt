if(NOT LIBC_TARGET_OS STREQUAL "linux" OR NOT LIBC_MMIX_BUILD_USER_CONTEXT OR
   NOT LIBC_MMIX_BUILD_UNWIND_ROOTS OR NOT LIBC_MMIX_BUILD_THREADED_LIBC)
  return()
endif()
add_object_library(
  runtime
  SRCS runtime.cpp bridge.S
  HDRS runtime.h entrypoints.h
  DEPENDS
    libc.include.llvm-libc-types.ucontext_t
    libc.hdr.types.jmp_buf
    libc.src.__support.threads.linux.mmix.unwind_root
    libc.src.__support.threads.linux.mmix.cancellation_point
    libc.src.__support.threads.linux.mmix.cleanup
    libc.src.setjmp.mmix.jump_cleanup
    libc.src.setjmp.mmix.jump_restore
    libc.src.__support.OSUtil.linux.linux_util
    libc.src.__support.FPUtil.fenv_impl
    libc.src.__support.CPP.new
    libc.src.__support.libc_errno
    libc.src.stdlib.abort libc.src.pthread.pthread_exit
    libc.include.sys_syscall
  COMPILE_OPTIONS -fno-lto -funwind-tables
)
foreach(entry getcontext setcontext makecontext swapcontext)
  add_entrypoint_object(${entry}
    SRCS ${entry}.cpp
    HDRS ../${entry}.h
    DEPENDS .runtime libc.src.__support.common
    COMPILE_OPTIONS -fno-lto -funwind-tables)
endforeach()
