# The Linux context UAPI headers must be supplied by the builder.
option(LIBC_MMIX_BUILD_USER_CONTEXT "Build Linux user context operations" OFF)
if(NOT LIBC_MMIX_BUILD_USER_CONTEXT)
  return()
endif()
if(NOT LIBC_MMIX_BUILD_UNWIND_ROOTS OR NOT LIBC_MMIX_BUILD_THREADED_LIBC OR
   NOT LIBC_MMIX_BUILD_CANCELLATION_WINDOWS OR NOT LIBC_MMIX_BUILD_FORCED_EXIT)
  message(FATAL_ERROR "MMIX user contexts require threaded libc, unwind roots, forced exit and cancellation windows")
endif()
list(APPEND TARGET_LIBC_ENTRYPOINTS
  libc.src.ucontext.getcontext libc.src.ucontext.setcontext
  libc.src.ucontext.makecontext libc.src.ucontext.swapcontext)
