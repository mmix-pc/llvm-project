add_custom_target(libc_stdio_unittests)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    input_flush_test
    SUITE libc_stdio_unittests
    SRCS input_flush_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.stdio_macros
      libc.src.__support.File.file
      libc.src.errno.errno
      libc.src.stdio.fflush
  )
  add_libc_test(
    ctermid_test
    SUITE libc_stdio_unittests
    SRCS ctermid_test.cpp ${LIBC_SOURCE_DIR}/src/stdio/linux/ctermid.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.stdio_macros
      libc.src.__support.common
      libc.src.string.memory_utils.inline_memcpy
      libc.test.UnitTest.ErrnoCheckingTest
  )
endif()

set(memory_stream_test_deps
  libc.hdr.errno_macros
  libc.hdr.stdio_macros
  libc.hdr.func.free
  libc.src.__support.File.file
  libc.src.__support.File.memory_file
  libc.src.errno.errno
  libc.src.stdio.clearerr
  libc.src.stdio.fclose
  libc.src.stdio.feof
  libc.src.stdio.ferror
  libc.src.stdio.fflush
  libc.src.stdio.fgetc
  libc.src.stdio.fgets
  libc.src.stdio.fileno
  libc.src.stdio.fputc
  libc.src.stdio.fputs
  libc.src.stdio.fread
  libc.src.stdio.fseek
  libc.src.stdio.fseeko
  libc.src.stdio.ftell
  libc.src.stdio.fwrite
  libc.src.stdio.setvbuf
  libc.test.UnitTest.ErrnoCheckingTest
)
foreach(memory_stream fmemopen open_memstream)
  add_libc_test(
    ${memory_stream}_test
    SUITE libc_stdio_unittests
    SRCS ${memory_stream}_test.cpp
    DEPENDS ${memory_stream_test_deps} libc.src.stdio.${memory_stream}
      libc.src.wchar.fwide
      libc.src.wchar.fgetwc
      libc.src.wchar.fputwc
      libc.test.src.locale_guard
  )
endforeach()

# Only the allocator boundary is injected; the production stream and File
# implementation perform all positioning, buffering, flushing and cleanup.
set(memory_stream_overlay_sources
  ${LIBC_SOURCE_DIR}/src/stdio/setvbuf.cpp
  ${LIBC_SOURCE_DIR}/src/stdio/generic/clearerr.cpp
  ${LIBC_SOURCE_DIR}/src/stdio/generic/fclose.cpp
  ${LIBC_SOURCE_DIR}/src/stdio/generic/ferror.cpp
  ${LIBC_SOURCE_DIR}/src/stdio/generic/fflush.cpp
  ${LIBC_SOURCE_DIR}/src/stdio/generic/ftell.cpp
  ${LIBC_SOURCE_DIR}/src/stdio/generic/fwrite.cpp
)
set(memory_stream_overlay_deps
  libc.hdr.errno_macros
  libc.hdr.stdio_macros
  libc.hdr.func.free
  libc.hdr.func.malloc
  libc.hdr.func.realloc
  libc.src.__support.File.file
  libc.src.__support.File.memory_file
  libc.src.__support.alloc_checker
  libc.src.__support.libc_errno
  libc.src.string.memory_utils.inline_memcpy
  libc.src.string.memory_utils.inline_memset
  libc.test.UnitTest.ErrnoCheckingTest
)
add_libc_test(
  open_memstream_alloc_test
  OVERLAY_BUILD_ONLY
  SUITE libc_stdio_unittests
  SRCS open_memstream_alloc_test.cpp
    ${memory_stream_overlay_sources}
    ${LIBC_SOURCE_DIR}/src/wchar/fputwc.cpp
  DEPENDS ${memory_stream_overlay_deps}
    libc.hdr.wchar_macros
    libc.src.__support.libc_assert
)

# Provider exceptions need the native host C++ runtime, not a target probe.
if(NOT LLVM_LIBC_FULL_BUILD AND LIBC_TARGET_OS_IS_LINUX AND NOT CMAKE_CROSSCOMPILING)
  add_libc_test(
    rewind_lock_test
    OVERLAY_BUILD_ONLY
    SUITE libc_stdio_unittests
    SRCS rewind_lock_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.stdio_macros
      libc.src.__support.File.file
      libc.src.errno.errno
    COMPILE_OPTIONS -ULIBC_COPT_STDIO_USE_SYSTEM_FILE
    LINK_LIBRARIES pthread
  )

  add_libc_test(
    perror_unwind_test
    OVERLAY_BUILD_ONLY
    SUITE libc_stdio_unittests
    SRCS perror_unwind_test.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/generic/perror.cpp
      ${LIBC_SOURCE_DIR}/src/__support/File/file.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.stdio_macros
      libc.src.__support.File.file
      libc.src.__support.StringUtil.error_to_string
      libc.src.errno.errno
    COMPILE_OPTIONS -fexceptions -funwind-tables -ULIBC_COPT_STDIO_USE_SYSTEM_FILE
      -DFile=PerrorUnwindFile
    LINK_LIBRARIES pthread
  )

  add_libc_test(
    memory_stream_lock_test
    OVERLAY_BUILD_ONLY
    SUITE libc_stdio_unittests
    SRCS memory_stream_lock_test.cpp
      ${memory_stream_overlay_sources}
      ${LIBC_SOURCE_DIR}/src/stdio/open_memstream.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/flockfile.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/ftrylockfile.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/funlockfile.cpp
    DEPENDS ${memory_stream_overlay_deps}
    LINK_LIBRARIES pthread
  )

  add_libc_test(
    unwind_lock_test
    OVERLAY_BUILD_ONLY
    SUITE libc_stdio_unittests
    SRCS unwind_lock_test.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/generic/vfprintf.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/generic/vfscanf.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/generic/fflush.cpp
      ${LIBC_SOURCE_DIR}/src/stdio_ext/_flushlbf.cpp
      ${LIBC_SOURCE_DIR}/src/__support/File/file.cpp
    DEPENDS
      libc.test.src.locale_guard
      libc.src.__support.File.file
      libc.src.__support.printf_core.vfprintf_internal
      libc.src.stdio.scanf_core.vfscanf_internal
      libc.src.__support.CPP.atomic
      libc.src.__support.CPP.scope
      libc.src.errno.errno
    # Compile the production File with unwind metadata without changing the
    # normal no-exceptions support object or colliding with its symbols.
    COMPILE_OPTIONS -fexceptions -funwind-tables -ULIBC_COPT_STDIO_USE_SYSTEM_FILE
      -DFile=UnwindFile
    LINK_LIBRARIES pthread
  )
endif()

add_libc_test(
  fpos_test
  SUITE libc_stdio_unittests
  FULL_BUILD_ONLY
  SRCS fpos_test.cpp
  DEPENDS
    libc.src.stdio.fopen
    libc.src.stdio.fclose
    libc.src.stdio.fdopen
    libc.src.stdio.fgetpos
    libc.src.stdio.fsetpos
    libc.src.stdio.fseek
    libc.src.stdio.feof
    libc.src.wchar.fputwc
    libc.src.wchar.fgetwc
    libc.src.wchar.ungetwc
    libc.src.__support.File.file
    libc.src.unistd.pipe
    libc.src.unistd.close
)

add_libc_test(
  freopen_test
  SUITE
    libc_stdio_unittests
  SRCS
    freopen_test.cpp
  DEPENDS
    libc.include.stdio
    libc.hdr.fcntl_macros
    libc.hdr.stdio_macros
    libc.src.__support.macros.properties.os
    libc.src.errno.errno
    libc.src.fcntl.fcntl
    libc.src.stdio.clearerr
    libc.src.stdio.fclose
    libc.src.stdio.feof
    libc.src.stdio.ferror
    libc.src.stdio.fflush
    libc.src.stdio.fileno
    libc.src.stdio.fopen
    libc.src.stdio.fread
    libc.src.stdio.freopen
    libc.src.stdio.fwrite
    libc.src.stdio.fdopen
    libc.src.stdio.ftell
    libc.src.stdio.stdout
    libc.src.unistd.close
    libc.src.unistd.dup
    libc.src.unistd.lseek
    libc.src.unistd.pipe
    libc.src.wchar.fwide
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    memory_reopen_test
    SUITE libc_stdio_unittests
    SRCS memory_reopen_test.cpp ${LIBC_SOURCE_DIR}/src/wchar/open_wmemstream.cpp
    DEPENDS
      libc.hdr.func.free
      libc.hdr.func.malloc
      libc.hdr.func.realloc
      libc.src.__support.File.file
      libc.src.__support.File.memory_file
      libc.src.__support.alloc_checker
      libc.src.__support.common
      libc.src.stdio.fclose
      libc.src.stdio.fflush
      libc.src.stdio.fileno
      libc.src.stdio.flockfile
      libc.src.stdio.fmemopen
      libc.src.stdio.fread
      libc.src.stdio.freopen
      libc.src.stdio.ftell
      libc.src.stdio.funlockfile
      libc.src.stdio.fwrite
      libc.src.stdio.open_memstream
      libc.src.wchar.fputws
      libc.src.wchar.fwide
      libc.test.UnitTest.ErrnoCheckingTest
  )
endif()

add_libc_test(
  fileop_test
  SUITE
    libc_stdio_unittests
  SRCS
    fileop_test.cpp
  DEPENDS
    libc.include.stdio
    libc.src.errno.errno
    libc.src.stdio.clearerr
    libc.src.stdio.fclose
    libc.src.stdio.feof
    libc.src.stdio.ferror
    libc.src.stdio.fflush
    libc.src.stdio.fileno
    libc.src.stdio.fopen
    libc.src.stdio.fputs
    libc.src.stdio.fread
    libc.src.stdio.fseek
    libc.src.stdio.fwrite
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  rewind_test
  SUITE
    libc_stdio_unittests
  SRCS
    rewind_test.cpp
  DEPENDS
    libc.include.stdio
    libc.src.__support.CPP.scope
    libc.src.stdio.fclose
    libc.src.stdio.ferror
    libc.src.stdio.fopen
    libc.src.stdio.fwrite
    libc.src.stdio.fread
    libc.src.stdio.rewind
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  ungetc_test
  SUITE
    libc_stdio_unittests
  SRCS
    ungetc_test.cpp
  DEPENDS
    libc.include.stdio
    libc.src.stdio.fclose
    libc.src.stdio.fopen
    libc.src.stdio.fread
    libc.src.stdio.fseek
    libc.src.stdio.fwrite
    libc.src.stdio.ungetc
)

add_libc_test(
  setbuf_test
  SUITE
    libc_stdio_unittests
  SRCS
    setbuf_test.cpp
  DEPENDS
    libc.include.stdio
    libc.src.stdio.fclose
    libc.src.stdio.fopen
    libc.src.stdio.fread
    libc.src.stdio.fwrite
    libc.src.stdio.setbuf
    libc.src.stdio.ungetc
)

add_libc_test(
  setvbuf_test
  SUITE
    libc_stdio_unittests
  SRCS
    setvbuf_test.cpp
  DEPENDS
    libc.include.stdio
    libc.src.errno.errno
    libc.src.stdio.fclose
    libc.src.stdio.fopen
    libc.src.stdio.fread
    libc.src.stdio.fwrite
    libc.src.stdio.setvbuf
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  unlocked_fileop_test
  SUITE
    libc_stdio_unittests
  SRCS
    unlocked_fileop_test.cpp
  DEPENDS
    libc.include.stdio
    libc.src.errno.errno
    libc.src.stdio.clearerr_unlocked
    libc.src.stdio.fclose
    libc.src.stdio.feof_unlocked
    libc.src.stdio.ferror_unlocked
    libc.src.stdio.flockfile
    libc.src.stdio.fopen
    libc.src.stdio.fread_unlocked
    libc.src.stdio.funlockfile
    libc.src.stdio.fwrite_unlocked
    libc.test.UnitTest.ErrnoCheckingTest
)

add_libc_test(
  fopencookie_test
  SUITE
    libc_stdio_unittests
  SRCS
    fopencookie_test.cpp
  DEPENDS
    libc.include.stdio
    libc.hdr.types.size_t
    libc.src.errno.errno
    libc.src.stdio.clearerr
    libc.src.stdio.fclose
    libc.src.stdio.feof
    libc.src.stdio.ferror
    libc.src.stdio.fflush
    libc.src.stdio.fopencookie
    libc.src.stdio.fread
    libc.src.stdio.fseek
    libc.src.stdio.fwrite
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.MemoryMatcher
)

if(LIBC_CONF_PRINTF_DISABLE_FLOAT)
  libc_add_definition(sprintf_test_copts "LIBC_COPT_PRINTF_DISABLE_FLOAT")
endif()
if(LIBC_CONF_PRINTF_FLOAT_TO_STR_USE_DYADIC_FLOAT OR
  LIBC_CONF_PRINTF_FLOAT_TO_STR_USE_FLOAT320)
  libc_add_definition(sprintf_test_copts "LIBC_COPT_FLOAT_TO_STR_REDUCED_PRECISION")
endif()
if(LIBC_CONF_PRINTF_DISABLE_INDEX_MODE)
  libc_add_definition(sprintf_test_copts "LIBC_COPT_PRINTF_DISABLE_INDEX_MODE")
endif()
if(LIBC_CONF_PRINTF_DISABLE_WRITE_INT)
  libc_add_definition(sprintf_test_copts "LIBC_COPT_PRINTF_DISABLE_WRITE_INT")
endif()
if(LIBC_CONF_PRINTF_DISABLE_FIXED_POINT)
  libc_add_definition(sprintf_test_copts "LIBC_COPT_PRINTF_DISABLE_FIXED_POINT")
endif()
if(LIBC_CONF_PRINTF_DISABLE_STRERROR)
  libc_add_definition(sprintf_test_copts "LIBC_COPT_PRINTF_DISABLE_STRERROR")
endif()

if(LIBC_CONF_PRINTF_DISABLE_WIDE)
  set(wchar_deps "")
else()
  set(wchar_deps
    libc.hdr.types.wint_t
    libc.hdr.wchar_macros
  )
endif()

add_fp_unittest(
  sprintf_test
  SUITE
    libc_stdio_unittests
  SRCS
    sprintf_test.cpp
  DEPENDS
    libc.src.stdio.sprintf
    libc.src.__support.FPUtil.fp_bits
    libc.src.__support.printf_core.printf_config
    libc.include.inttypes
    ${wchar_deps}
  COMPILE_OPTIONS
    ${sprintf_test_copts}
)

add_libc_test(
  snprintf_test
  SUITE
    libc_stdio_unittests
  SRCS
    snprintf_test.cpp
  DEPENDS
    libc.src.stdio.snprintf
)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    printf_precision_test
    SUITE libc_stdio_unittests
    SRCS printf_precision_test.cpp
    DEPENDS
      libc.hdr.sys_mman_macros
      libc.hdr.unistd_macros
      libc.src.stdio.snprintf
      libc.src.sys.mman.mmap
      libc.src.sys.mman.mprotect
      libc.src.sys.mman.munmap
      libc.src.unistd.sysconf
  )
endif()

if(NOT LIBC_CONF_PRINTF_DISABLE_WIDE)
  add_libc_test(
    printf_encoding_test
    SUITE libc_stdio_unittests
    SRCS printf_encoding_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.src.stdio.snprintf
      libc.test.src.locale_guard
      libc.test.UnitTest.ErrnoCheckingTest
  )
  add_libc_test(
    printf_extensions_test
    SUITE libc_stdio_unittests
    SRCS printf_extensions_test.cpp
    DEPENDS
      libc.hdr.types.wint_t
      libc.src.stdio.snprintf
      libc.test.src.locale_guard
    COMPILE_OPTIONS ${sprintf_test_copts}
  )
endif()

if(LLVM_LIBC_FULL_BUILD)
  # In fullbuild mode, fprintf's tests use the internal FILE for other functions.
  list(APPEND fprintf_test_deps
    libc.src.stdio.fclose
    libc.src.stdio.ferror
    libc.src.stdio.fopen
    libc.src.stdio.fread
  )
else()
  # Else in overlay mode they use the system's FILE.
  libc_set_definition(use_system_file "LIBC_COPT_STDIO_USE_SYSTEM_FILE")
endif()

add_libc_test(
  fprintf_test
  SUITE
    libc_stdio_unittests
  SRCS
    fprintf_test.cpp
  DEPENDS
    libc.src.stdio.fprintf
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
    libc.src.__support.macros.properties.architectures
    ${fprintf_test_deps}
  COMPILE_OPTIONS
    ${use_system_file}
)

add_libc_test(
  printf_test
  SUITE
    libc_stdio_unittests
  SRCS
    printf_test.cpp
  DEPENDS
    libc.src.stdio.printf
)

add_libc_test(
  asprintf_test
  SUITE
    libc_stdio_unittests
  SRCS
    asprintf_test.cpp
  DEPENDS
    libc.src.stdio.asprintf
    libc.src.string.memset
    libc.include.stdlib
    libc.src.stdio.sprintf
)

add_fp_unittest(
  vsprintf_test
  SUITE
    libc_stdio_unittests
  SRCS
    vsprintf_test.cpp
  DEPENDS
    libc.src.stdio.vsprintf
)

add_libc_test(
  vsnprintf_test
  SUITE
    libc_stdio_unittests
  SRCS
    vsnprintf_test.cpp
  DEPENDS
    libc.src.stdio.vsnprintf
)

add_libc_test(
  vfprintf_test
  SUITE
    libc_stdio_unittests
  SRCS
    vfprintf_test.cpp
  DEPENDS
    libc.src.stdio.vfprintf
    ${fprintf_test_deps}
  COMPILE_OPTIONS
    ${use_system_file}
)

add_libc_test(
  vprintf_test
  SUITE
    libc_stdio_unittests
  SRCS
    vprintf_test.cpp
  DEPENDS
    libc.src.stdio.vprintf
)

add_libc_test(
  vasprintf_test
  SUITE
    libc_stdio_unittests
  SRCS
    vasprintf_test.cpp
  DEPENDS
    libc.src.stdio.vasprintf
    libc.src.string.memset
    libc.include.stdlib
)

if(LLVM_LIBC_FULL_BUILD)
  # In fullbuild mode, fscanf's tests use the internal FILE for other functions.
  list(APPEND fscanf_test_deps
    libc.src.stdio.fclose
    libc.src.stdio.feof
    libc.src.stdio.ferror
    libc.src.stdio.fopen
    libc.src.stdio.fwrite
  )
endif()

# FIXME: These tests currently fail on AMDGPU due to an optimization bug in the
#        `amdgpu-attributor` pass. Disable until that's fixed.
if(NOT LIBC_TARGET_ARCHITECTURE_IS_AMDGPU)
  add_libc_test(
    fscanf_test
    SUITE
      libc_stdio_unittests
    SRCS
      fscanf_test.cpp
    DEPENDS
      libc.hdr.stdio_macros
      libc.src.__support.libc_errno
      libc.src.stdio.fscanf
      ${fscanf_test_deps}
      libc.src.__support.CPP.string_view
    COMPILE_OPTIONS
      ${use_system_file}
  )

  add_libc_test(
    vfscanf_test
    SUITE
      libc_stdio_unittests
    SRCS
      vfscanf_test.cpp
    DEPENDS
      libc.src.stdio.vfscanf
      libc.src.__support.libc_errno
      ${fscanf_test_deps}
      libc.src.__support.CPP.string_view
    COMPILE_OPTIONS
      ${use_system_file}
  )
endif()

if(LIBC_CONF_SCANF_DISABLE_FLOAT)
  libc_add_definition(sscanf_test_copts "LIBC_COPT_SCANF_DISABLE_FLOAT")
endif()
if(LIBC_CONF_SCANF_DISABLE_INDEX_MODE)
  libc_add_definition(sscanf_test_copts "LIBC_COPT_SCANF_DISABLE_INDEX_MODE")
endif()

add_libc_test(
  sscanf_test
  SUITE
    libc_stdio_unittests
  SRCS
    sscanf_test.cpp
  DEPENDS
    libc.src.stdio.sscanf
    libc.test.UnitTest.FPTestHelpers
  COMPILE_OPTIONS
    ${sscanf_test_copts}
)

add_libc_test(
  vsscanf_test
  SUITE
    libc_stdio_unittests
  SRCS
    vsscanf_test.cpp
  DEPENDS
    libc.src.stdio.vsscanf
    libc.test.UnitTest.FPTestHelpers
  COMPILE_OPTIONS
    ${sscanf_test_copts}
)

add_libc_test(
  sscanf_wide_test
  FULL_BUILD_ONLY
  SUITE libc_stdio_unittests
  SRCS sscanf_wide_test.cpp
  DEPENDS
    libc.src.stdio.sscanf
    libc.src.stdio.vsscanf
    libc.src.__support.libc_errno
    libc.hdr.func.free
)

add_libc_test(
  puts_test
  SUITE
    libc_stdio_unittests
  SRCS
    puts_test.cpp
  DEPENDS
    libc.src.stdio.puts
)

add_libc_test(
  perror_test
  FULL_BUILD_ONLY
  SUITE
    libc_stdio_unittests
  SRCS
    perror_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.stdio_macros
    libc.src.__support.CPP.string_view
    libc.src.__support.File.file
    libc.src.__support.StringUtil.error_to_string
    libc.src.stdio.perror
    libc.src.stdio.stderr
    libc.src.string.strerror
    libc.src.errno.errno
    libc.test.src.locale_guard
)

add_libc_test(
  fputs_test
  SUITE
    libc_stdio_unittests
  SRCS
    fputs_test.cpp
  DEPENDS
    libc.src.stdio.fputs
    libc.src.stdio.stdout
    libc.src.stdio.stderr
)

add_libc_test(
  fputc_test
  SUITE
    libc_stdio_unittests
  SRCS
    fputc_test.cpp
  DEPENDS
    libc.src.stdio.fclose
    libc.src.stdio.ferror
    libc.src.stdio.fopen
    libc.src.stdio.fputc
    libc.src.stdio.fread
    libc.src.stdio.putchar
    libc.src.stdio.stdout
    libc.src.stdio.stderr
)

add_libc_test(
  fopen_test
  SUITE
    libc_stdio_unittests
  SRCS
    fopen_test.cpp
  DEPENDS
    libc.src.__support.CPP.scope
    libc.src.stdio.fread
    libc.src.stdio.fwrite
    libc.src.stdio.fclose
    libc.src.stdio.fopen
)

add_libc_test(
  putc_test
  SUITE
    libc_stdio_unittests
  SRCS
    putc_test.cpp
  DEPENDS
    libc.hdr.stdio_macros
    libc.src.stdio.putc
    libc.src.stdio.fclose
    libc.src.stdio.ferror
    libc.src.stdio.fopen
    libc.src.stdio.fread
)

if(${LIBC_TARGET_OS} STREQUAL "linux")
  add_libc_test(
    remove_test
    SUITE
      libc_stdio_unittests
    SRCS
      remove_test.cpp
    DEPENDS
      libc.hdr.sys_stat_macros
      libc.include.unistd
      libc.src.errno.errno
      libc.src.fcntl.open
      libc.src.stdio.remove
      libc.src.sys.stat.mkdirat
      libc.src.unistd.access
      libc.src.unistd.close
      libc.test.UnitTest.ErrnoCheckingTest
  )

  add_libc_test(
    rename_test
    SUITE
      libc_stdio_unittests
    SRCS
      rename_test.cpp
    DEPENDS
      libc.hdr.sys_stat_macros
      libc.src.errno.errno
      libc.src.fcntl.open
      libc.src.stdio.rename
      libc.src.unistd.access
      libc.src.unistd.close
      libc.test.UnitTest.ErrnoCheckingTest
      libc.test.UnitTest.ErrnoSetterMatcher
  )

  add_libc_test(
    fdopen_test
    SUITE
      libc_stdio_unittests
    SRCS
      fdopen_test.cpp
    DEPENDS
      libc.hdr.fcntl_macros
      libc.hdr.sys_stat_macros
      libc.src.fcntl.open
      libc.src.stdio.fclose
      libc.src.stdio.fdopen
      libc.src.stdio.fgets
      libc.src.stdio.fputs
      libc.src.unistd.close
      libc.test.UnitTest.ErrnoCheckingTest
      libc.test.UnitTest.ErrnoSetterMatcher
  )
endif()

add_libc_test(
  fgetc_test
  SUITE
    libc_stdio_unittests
  SRCS
    fgetc_test.cpp
  DEPENDS
    libc.include.stdio
    libc.src.__support.CPP.scope
    libc.src.errno.errno
    libc.src.stdio.fclose
    libc.src.stdio.feof
    libc.src.stdio.ferror
    libc.src.stdio.fgetc
    libc.src.stdio.fopen
    libc.src.stdio.fwrite
    libc.src.stdio.getc
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  fgetc_unlocked_test
  SUITE
    libc_stdio_unittests
  SRCS
    fgetc_unlocked_test.cpp
  DEPENDS
    libc.include.stdio
    libc.src.__support.CPP.scope
    libc.src.errno.errno
    libc.src.stdio.fclose
    libc.src.stdio.ferror
    libc.src.stdio.ferror_unlocked
    libc.src.stdio.feof
    libc.src.stdio.feof_unlocked
    libc.src.stdio.fgetc_unlocked
    libc.src.stdio.flockfile
    libc.src.stdio.fopen
    libc.src.stdio.funlockfile
    libc.src.stdio.fwrite
    libc.src.stdio.getc_unlocked
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

add_libc_test(
  fgets_test
  SUITE
    libc_stdio_unittests
  SRCS
    fgets_test.cpp
  DEPENDS
    libc.include.stdio
    libc.src.__support.CPP.scope
    libc.src.errno.errno
    libc.src.stdio.fclose
    libc.src.stdio.feof
    libc.src.stdio.ferror
    libc.src.stdio.fgets
    libc.src.stdio.fopen
    libc.src.stdio.ftell
    libc.src.stdio.fwrite
    libc.test.UnitTest.ErrnoCheckingTest
    libc.test.UnitTest.ErrnoSetterMatcher
)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    fgets_recovery_test
    FULL_BUILD_ONLY
    SUITE libc_stdio_unittests
    SRCS fgets_recovery_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.fcntl_macros
      libc.src.__support.CPP.scope
      libc.src.__support.libc_errno
      libc.src.stdio.fclose
      libc.src.stdio.fdopen
      libc.src.stdio.feof
      libc.src.stdio.ferror
      libc.src.stdio.fgets
      libc.src.unistd.close
      libc.src.unistd.pipe2
      libc.src.unistd.write
  )
endif()

add_libc_test(
  ftell_test
  SUITE
    libc_stdio_unittests
  SRCS
    ftell_test.cpp
  DEPENDS
    libc.include.stdio
    libc.src.stdio.fclose
    libc.src.stdio.fflush
    libc.src.stdio.fopen
    libc.src.stdio.fread
    libc.src.stdio.fseek
    libc.src.stdio.ftell
    libc.src.stdio.fseeko
    libc.src.stdio.ftello
    libc.src.stdio.fwrite
    libc.src.stdio.setvbuf
)

add_libc_test(
  tmpfile_test
  SUITE
    libc_stdio_unittests
  SRCS
    tmpfile_test.cpp
  DEPENDS
    libc.src.stdio.tmpfile
    libc.src.stdio.fclose
    libc.src.stdio.fflush
    libc.src.stdio.fread
    libc.src.stdio.fseek
    libc.src.stdio.ftell
    libc.src.stdio.fwrite
)

if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    tmpnam_test
    SUITE libc_stdio_unittests
    SRCS tmpnam_test.cpp
    DEPENDS
      libc.src.stdio.tmpnam
      libc.hdr.errno_macros
      libc.hdr.fcntl_macros
      libc.hdr.stdio_macros
      libc.src.__support.OSUtil.linux.syscall_wrappers.statx
  )
  add_libc_test(
    tmpfile_failure_test
    SUITE libc_stdio_unittests
    FULL_BUILD_ONLY
    SRCS tmpfile_failure_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.fcntl_macros
      libc.hdr.stdio_macros
      libc.src.__support.File.platform_file
      libc.src.__support.OSUtil.linux.syscall_wrappers.open
      libc.src.__support.OSUtil.linux.syscall_wrappers.close
      libc.src.__support.libc_errno
  )
  add_libc_test(
    tmpnam_failure_test
    SUITE libc_stdio_unittests
    FULL_BUILD_ONLY
    SRCS tmpnam_failure_test.cpp
    DEPENDS
      libc.hdr.errno_macros
      libc.hdr.fcntl_macros
      libc.hdr.stdio_macros
      libc.src.__support.CPP.atomic
      libc.src.__support.OSUtil.linux.syscall_wrappers.getrandom
      libc.src.__support.OSUtil.linux.syscall_wrappers.statx
      libc.src.__support.libc_errno
  )
endif()

# Create an output directory for any temporary test files.
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/testdata)

if(LIBC_TARGET_OS_IS_GPU)
  return()
endif()

add_subdirectory(scanf_core)
add_subdirectory(testdata)
add_libc_test(
  asprintf_allocation_test
  SUITE libc_stdio_unittests
  SRCS asprintf_allocation_test.cpp
  DEPENDS
    libc.test.src.locale_guard
    libc.src.__support.printf_core.vasprintf_internal
    libc.src.__support.printf_core.error_mapper
    libc.src.__support.CPP.limits
    libc.src.errno.errno
)

if(LLVM_LIBC_FULL_BUILD AND LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    vdprintf_write_test
    SUITE libc_stdio_unittests
    SRCS vdprintf_write_test.cpp
    DEPENDS
      libc.hdr.types.ssize_t
      libc.src.__support.printf_core.printf_main
      libc.src.__support.printf_core.writer
      libc.src.__support.printf_core.error_mapper
      libc.src.__support.CPP.limits
      libc.src.errno.errno
  )
  add_libc_test(
    text_extensions_test
    SUITE libc_stdio_unittests
    SRCS text_extensions_test.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/generic/getline.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/generic/fputc_unlocked.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/generic/putc_unlocked.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/generic/fputs_unlocked.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/generic/fgets_unlocked.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/generic/fileno_unlocked.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/dprintf.cpp
      ${LIBC_SOURCE_DIR}/src/stdio/vdprintf.cpp
    DEPENDS
      libc.hdr.types.FILE libc.hdr.types.ssize_t libc.hdr.func.realloc
      libc.src.__support.File.file libc.src.__support.File.platform_file
      libc.src.__support.printf_core.printf_main
      libc.src.__support.printf_core.writer
      libc.src.__support.printf_core.error_mapper
      libc.src.__support.CPP.limits
      libc.src.stdio.remove libc.src.stdio.fdopen libc.src.errno.errno
      libc.src.unistd.pipe libc.src.unistd.read libc.src.unistd.write
      libc.src.unistd.close
  )
endif()
if(LIBC_TARGET_OS_IS_LINUX)
  add_libc_test(
    renameat_syscall_test
    SUITE libc_stdio_unittests
    SRCS renameat_syscall_test.cpp
    DEPENDS
      libc.hdr.errno_macros libc.hdr.fcntl_macros libc.include.sys_syscall
      libc.src.__support.OSUtil.osutil libc.src.errno.errno
  )
  add_libc_test(
    renameat_test
    SUITE libc_stdio_unittests
    SRCS renameat_test.cpp ${LIBC_SOURCE_DIR}/src/stdio/linux/renameat.cpp
    DEPENDS
      libc.hdr.errno_macros libc.hdr.fcntl_macros libc.hdr.sys_stat_macros
      libc.include.sys_syscall libc.src.__support.OSUtil.osutil
      libc.src.fcntl.open libc.src.fcntl.openat libc.src.unistd.close
      libc.src.unistd.unlinkat libc.src.sys.stat.fstat
      libc.src.sys.stat.fstatat libc.src.errno.errno
  )
endif()

add_libc_test(
  buffering_helpers_test
  SUITE libc_stdio_unittests
  SRCS buffering_helpers_test.cpp
  DEPENDS
    libc.src.stdio.setlinebuf
    libc.src.stdio.setbuffer
    libc.src.stdio.fdopen
    libc.src.stdio.fwrite
    libc.src.stdio.fflush
    libc.src.stdio.fclose
    libc.src.unistd.pipe2
    libc.src.unistd.read
    libc.src.unistd.close
    libc.hdr.fcntl_macros
    libc.src.errno.errno
)

add_libc_test(
  renameat2_test
  SUITE libc_stdio_unittests
  SRCS renameat2_test.cpp
  DEPENDS
    libc.src.stdio.renameat2
    libc.src.fcntl.open
    libc.src.unistd.read
    libc.src.unistd.write
    libc.src.unistd.close
    libc.src.unistd.unlink
    libc.hdr.fcntl_macros
    libc.hdr.stdio_macros
    libc.src.errno.errno
)
