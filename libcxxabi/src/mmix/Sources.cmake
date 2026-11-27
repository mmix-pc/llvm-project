# Shared and static pthread providers use the same noncanceling guard waits
# and fail-closed TLS registration. Image lifetime belongs to the libc bridge.
if(MMIX_LINUX_SHARED_RUNTIME_VALIDATED)
  if(NOT LIBCXXABI_ENABLE_SHARED OR LIBCXXABI_ENABLE_STATIC OR
     NOT LIBCXXABI_ENABLE_THREADS OR NOT LIBCXXABI_HAS_CXA_THREAD_ATEXIT_IMPL)
    message(FATAL_ERROR "MMIX shared ABI requires native pthread and libc TLS registration")
  endif()
  list(REMOVE_ITEM LIBCXXABI_SOURCES cxa_thread_atexit.cpp)
  list(APPEND LIBCXXABI_SOURCES mmix/cxa_thread_atexit.cpp mmix/loader_callbacks.cpp)
  list(APPEND LIBCXXABI_SOURCES mmix/ExceptionStorage.cpp)
  list(APPEND LIBCXXABI_SOURCES mmix/ForcedCatch.cpp mmix/ContextState.cpp mmix/CatchEntry.cpp)
  list(REMOVE_ITEM LIBCXXABI_SOURCES cxa_exception_storage.cpp)
  set_property(SOURCE cxa_exception.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS _LIBCXXABI_MMIX_FORCED_CATCH
    _LIBCXXABI_BEGIN_CATCH_NAME=__cxa_mmix_begin_catch_impl
    _LIBCXXABI_END_CATCH_NAME=__cxa_mmix_end_catch_impl
    _LIBCXXABI_DESTROY_EXCEPTION=mmix::destroy_context_exception)
  set_property(SOURCE cxa_exception.cpp mmix/ContextState.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS _LIBCXXABI_MMIX_EXCEPTION_OWNERS)
  set_source_files_properties(mmix/cxa_thread_atexit.cpp mmix/CatchEntry.cpp PROPERTIES
    COMPILE_OPTIONS -fno-exceptions)
  set_property(SOURCE cxa_guard.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS _LIBCXXABI_USE_FUTEX)
  return()
endif()

# Keep the retained SINGLE and Generic profiles on their existing source lists.
option(LIBCXXABI_MMIX_LINUX_CANCELLATION_SAFE_GUARDS
  "Use noncanceling futex waits for MMIX Linux C++ initialization guards" OFF)
if(LIBCXXABI_MMIX_LINUX_CANCELLATION_SAFE_GUARDS AND
   NOT LIBCXXABI_MMIX_LINUX_TLS_DESTRUCTORS)
  message(FATAL_ERROR "MMIX cancellation-safe guards require the threaded Linux runtime")
endif()
if(NOT LIBCXXABI_MMIX_LINUX_TLS_DESTRUCTORS)
  return()
endif()
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR
   NOT LIBCXXABI_ENABLE_THREADS OR NOT LIBCXXABI_HAS_CXA_THREAD_ATEXIT_IMPL OR
   LIBCXXABI_ENABLE_SHARED OR
   NOT MMIX_LINUX_THREADED_TLS_DESTRUCTORS_VALIDATED)
  message(FATAL_ERROR "MMIX TLS registration requires matched static threaded libc providers")
endif()
list(REMOVE_ITEM LIBCXXABI_SOURCES cxa_thread_atexit.cpp)
list(APPEND LIBCXXABI_SOURCES mmix/cxa_thread_atexit.cpp)
list(APPEND LIBCXXABI_SOURCES mmix/ForcedCatch.cpp mmix/ContextState.cpp mmix/CatchEntry.cpp)
list(REMOVE_ITEM LIBCXXABI_SOURCES cxa_exception_storage.cpp)
# The optional context registrar may be absent from a static C++ program.
# Resolve its weak address through the GOT instead of a direct GETA.
set_property(SOURCE mmix/ContextState.cpp APPEND PROPERTY COMPILE_OPTIONS -fPIC)
set_property(SOURCE cxa_exception.cpp APPEND PROPERTY
  COMPILE_DEFINITIONS _LIBCXXABI_MMIX_FORCED_CATCH
    _LIBCXXABI_BEGIN_CATCH_NAME=__cxa_mmix_begin_catch_impl
    _LIBCXXABI_END_CATCH_NAME=__cxa_mmix_end_catch_impl
    _LIBCXXABI_DESTROY_EXCEPTION=mmix::destroy_context_exception)
# Registration calls only the nonthrowing libc provider, never user callbacks.
# Do not pull exception globals or a personality into this C ABI leaf.
set_source_files_properties(mmix/cxa_thread_atexit.cpp mmix/CatchEntry.cpp PROPERTIES
  COMPILE_OPTIONS -fno-exceptions)
if(LIBCXXABI_MMIX_LINUX_CANCELLATION_SAFE_GUARDS)
  # Clang's guard-acquire calls cannot unwind. The existing raw futex backend
  # preserves pending cancellation without entering a public condition wait.
  set_property(SOURCE cxa_guard.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS _LIBCXXABI_USE_FUTEX)
endif()
