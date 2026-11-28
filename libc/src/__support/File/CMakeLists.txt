if(NOT (TARGET libc.src.__support.threads.mutex)
  OR LIBC_TARGET_OS_IS_GPU)
  # Not all platforms have a mutex implementation. If mutex is unvailable,
  # we just skip everything about files.
  return()
endif()

set(file_locale_deps)
if(LLVM_LIBC_FULL_BUILD)
  list(APPEND file_locale_deps libc.src.locale.locale_storage)
endif()

add_object_library(
  file
  SRCS
    file.cpp
  HDRS
    file.h
  DEPENDS
    ${file_locale_deps}
    libc.src.__support.libc_errno
    libc.hdr.stdio_macros
    libc.hdr.stdint_proxy
    libc.hdr.func.realloc
    libc.hdr.types.off_t
    libc.hdr.types.wchar_t
    libc.hdr.types.wint_t
    libc.hdr.wchar_macros
    libc.src.__support.CPP.new
    libc.src.__support.CPP.atomic
    libc.src.__support.CPP.scope
    libc.src.__support.CPP.span
    libc.src.__support.threads.mutex
    libc.src.__support.error_or
    libc.src.__support.macros.config
    libc.src.__support.macros.properties.architectures
    libc.src.__support.wchar.mbstate
    libc.src.__support.wchar.wcrtomb
    libc.src.__support.wchar.character_converter
    libc.src.__support.wchar.restartable_converter
    libc.src.string.memory_utils.inline_memcpy
    libc.hdr.errno_macros
)

add_header_library(
  memory_file
  HDRS memory_file.h
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.stdio_macros
    libc.hdr.types.off_t
    libc.src.__support.CPP.limits
    libc.src.__support.error_or
)

add_object_library(
  dir
  SRCS
    dir.cpp
  HDRS
    dir.h
  DEPENDS
    libc.hdr.stdio_macros
    libc.hdr.types.off_t
    libc.src.__support.CPP.limits
    libc.src.string.memory_utils.inline_memcpy
    libc.src.__support.CPP.mutex
    libc.src.__support.CPP.new
    libc.src.__support.CPP.span
    libc.src.__support.threads.mutex
    libc.src.__support.error_or
    libc.src.__support.macros.config
    libc.src.__support.alloc_checker
    libc.hdr.errno_macros
    libc.hdr.types.struct_dirent
)

add_header_library(
  account_database
  HDRS account_database.h
  DEPENDS
    .file
    libc.hdr.errno_macros
    libc.hdr.func.realloc
    libc.src.__support.libc_errno
)

if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  return()
endif()

add_subdirectory(${LIBC_TARGET_OS})

set(target_file libc.src.__support.File.${LIBC_TARGET_OS}.file)

add_object_library(
  platform_file
  ALIAS
    ${target_file}
  DEPENDS
    ${target_file}
)

set(target_dir libc.src.__support.File.${LIBC_TARGET_OS}.${LIBC_TARGET_OS}_dir)
if(NOT TARGET ${target_dir})
  return()
endif()

add_object_library(
  platform_dir
  ALIAS
    ${target_dir}
  DEPENDS
    ${target_dir}
)

add_header_library(account_stream HDRS account_stream.h
  DEPENDS .account_database libc.hdr.stdio_macros libc.src.__support.char_vector
    libc.src.string.memory_utils.inline_memcpy)
add_header_library(account_output HDRS account_output.h
  DEPENDS .file libc.src.__support.char_vector libc.src.__support.integer_to_string
    libc.src.__support.libc_errno libc.hdr.errno_macros)

add_header_library(large_file HDRS large_file.h DEPENDS libc.src.__support.macros.config)
