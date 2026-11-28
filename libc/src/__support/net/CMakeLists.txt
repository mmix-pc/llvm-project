add_object_library(
  address
  HDRS
    address.h
  SRCS
    address.cpp
  DEPENDS
    libc.hdr.types.in_addr_t
    libc.hdr.types.struct_in_addr
    libc.hdr.types.struct_in6_addr
    libc.hdr.inet_address_macros
    libc.src.__support.common
    libc.src.__support.ctype_utils
    libc.src.__support.CPP.optional
    libc.src.__support.CPP.span
    libc.src.__support.CPP.string_view
    libc.src.__support.libc_assert
    libc.src.__support.str_to_integer
    libc.src.string.memory_utils.inline_memcpy
)

add_header_library(text_database HDRS text_database.h
 DEPENDS libc.hdr.errno_macros libc.hdr.fcntl_macros libc.hdr.func.free
 libc.hdr.func.realloc libc.src.__support.OSUtil.osutil libc.src.__support.libc_errno libc.include.sys_syscall)

add_header_library(host_error HDRS host_error.h DEPENDS libc.src.__support.macros.config)
