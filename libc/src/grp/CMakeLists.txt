if(NOT TARGET libc.src.__support.File.file OR NOT TARGET libc.src.__support.File.platform_file)
  return()
endif()

add_object_library(
  lookup
  SRCS group_lookup.cpp
  HDRS lookup.h
  DEPENDS
    libc.hdr.types.struct_group
    libc.hdr.types.size_t
    libc.hdr.stdint_proxy
    libc.src.__support.CPP.new
    libc.src.__support.File.account_database
    libc.src.__support.File.platform_file
    libc.src.__support.ctype_utils
    libc.src.__support.str_to_integer
    libc.src.pwd.field_tokenizer
)
foreach(name getgrnam_r getgrgid_r)
  add_entrypoint_object(
    ${name}
    SRCS ${name}.cpp
    HDRS ${name}.h
    DEPENDS .lookup libc.src.__support.common
  )
endforeach()
foreach(name getgrnam getgrgid)
  add_entrypoint_object(
    ${name}
    SRCS ${name}.cpp
    HDRS ${name}.h
    DEPENDS .lookup .${name}_r libc.src.__support.common
  )
endforeach()
add_entrypoint_object(
  endgrent
  SRCS endgrent.cpp
  HDRS endgrent.h
  DEPENDS .lookup .stream libc.hdr.func.free libc.src.__support.common
)

add_object_library(
  stream
  SRCS stream.cpp
  HDRS stream.h
  DEPENDS .lookup libc.src.__support.File.account_stream libc.hdr.func.free libc.hdr.func.realloc
    libc.hdr.stdio_macros libc.src.__support.char_vector
    libc.src.string.memory_utils.inline_memcpy
)
foreach(name getgrent getgrent_r setgrent fgetgrent fgetgrent_r)
  add_entrypoint_object(
    ${name}
    SRCS ${name}.cpp
    HDRS ${name}.h
    DEPENDS .stream libc.hdr.types.FILE libc.src.__support.common
  )
endforeach()
add_entrypoint_object(
  putgrent
  SRCS putgrent.cpp
  HDRS putgrent.h
  DEPENDS libc.hdr.types.FILE libc.hdr.types.struct_group
    libc.src.__support.File.file libc.src.__support.char_vector
    libc.src.__support.integer_to_string libc.src.__support.libc_errno
)

add_header_library(
  supplementary_groups
  HDRS supplementary_groups.h
  DEPENDS .lookup libc.src.__support.File.account_stream libc.hdr.func.free libc.hdr.func.realloc
    libc.src.__support.libc_errno
)

add_entrypoint_object(
  getgrouplist
  SRCS getgrouplist.cpp
  HDRS getgrouplist.h
  DEPENDS .supplementary_groups libc.src.__support.CPP.limits
)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  add_subdirectory(${LIBC_TARGET_OS})
endif()

add_entrypoint_object(
  initgroups
  ALIAS
  DEPENDS .${LIBC_TARGET_OS}.initgroups
)
add_entrypoint_object(
  setgroups
  ALIAS
  DEPENDS .${LIBC_TARGET_OS}.setgroups
)
