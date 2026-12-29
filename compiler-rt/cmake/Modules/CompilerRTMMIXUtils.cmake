function(compiler_rt_validate_mmix_runtime_selection)
  if(NOT COMPILER_RT_BUILD_BUILTINS)
    message(FATAL_ERROR "The MMIX compiler-rt configuration requires builtins")
  endif()

  set(unsupported_runtimes
    COMPILER_RT_BUILD_CRT
    COMPILER_RT_BUILD_SANITIZERS
    COMPILER_RT_BUILD_XRAY
    COMPILER_RT_BUILD_LIBFUZZER
    COMPILER_RT_BUILD_CTX_PROFILE
    COMPILER_RT_BUILD_MEMPROF
    COMPILER_RT_BUILD_ORC
    COMPILER_RT_BUILD_GWP_ASAN
    COMPILER_RT_BUILD_PROFILE_ROCM
    COMPILER_RT_BUILD_STANDALONE_LIBATOMIC)

  # The file-backed profile runtime needs the hosted Linux headers. Keep
  # both the Generic build and the Linux bootstrap freestanding.
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR COMPILER_RT_BAREMETAL_BUILD OR
     COMPILER_RT_PROFILE_BAREMETAL OR
     NOT CMAKE_C_COMPILER_TARGET MATCHES "^mmix-unknown-linux(-unknown)?$")
    list(APPEND unsupported_runtimes COMPILER_RT_BUILD_PROFILE)
  endif()

  foreach(runtime ${unsupported_runtimes})
    if(${runtime})
      message(FATAL_ERROR
        "${runtime} is not supported by the MMIX compiler-rt configuration")
    endif()
  endforeach()
endfunction()
