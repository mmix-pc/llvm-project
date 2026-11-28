add_header_library(
  dns_utils
  HDRS
    dns_utils.h
  DEPENDS
    libc.hdr.arpa_nameser_macros
    libc.hdr.errno_macros
    libc.hdr.types.ns_sect
    libc.hdr.types.size_t
    libc.src.__support.libc_errno
    libc.src.__support.macros.config
)

add_header_library(
  query
  HDRS
    query.h
  DEPENDS
    .dns_utils
    libc.hdr.types.ns_opcode
)

add_entrypoint_object(
  ns_get16
  SRCS
    ns_get16.cpp
  HDRS
    ns_get16.h
  DEPENDS
    .dns_utils
    libc.include.arpa_nameser
    libc.src.__support.common
)

add_entrypoint_object(
  ns_get32
  SRCS
    ns_get32.cpp
  HDRS
    ns_get32.h
  DEPENDS
    .dns_utils
    libc.include.arpa_nameser
    libc.src.__support.common
)

add_entrypoint_object(
  ns_name_uncompress
  SRCS
    ns_name_uncompress.cpp
  HDRS
    ns_name_uncompress.h
  DEPENDS
    .dns_utils
    libc.include.arpa_nameser
    libc.src.__support.common
    libc.hdr.types.size_t
)

add_entrypoint_object(
  dn_skipname
  SRCS
    dn_skipname.cpp
  HDRS
    dn_skipname.h
  DEPENDS
    .dns_utils
    libc.include.resolv
    libc.src.__support.common
)

add_entrypoint_object(
  dn_expand
  SRCS
    dn_expand.cpp
  HDRS
    dn_expand.h
  DEPENDS
    .dns_utils
    libc.include.resolv
    libc.src.__support.common
)

add_entrypoint_object(
  ns_skiprr
  SRCS
    ns_skiprr.cpp
  HDRS
    ns_skiprr.h
  DEPENDS
    .dns_utils
    libc.include.arpa_nameser
    libc.src.__support.common
    libc.hdr.types.ns_sect
)

add_entrypoint_object(
  ns_initparse
  SRCS
    ns_initparse.cpp
  HDRS
    ns_initparse.h
  DEPENDS
    .dns_utils
    libc.include.arpa_nameser
    libc.src.__support.common
    libc.hdr.types.ns_msg
)

add_entrypoint_object(
  ns_parserr
  SRCS
    ns_parserr.cpp
  HDRS
    ns_parserr.h
  DEPENDS
    .dns_utils
    libc.include.arpa_nameser
    libc.src.__support.common
    libc.hdr.types.ns_msg
    libc.hdr.types.ns_rr
    libc.hdr.types.ns_sect
)

if(LIBC_TARGET_OS STREQUAL "linux")
  add_entrypoint_object(
    res_mkquery
    SRCS
      res_mkquery.cpp
    HDRS
      res_mkquery.h
    DEPENDS
      .client
      libc.include.resolv
      libc.src.__support.common
      libc.src.__support.OSUtil.linux.syscall_wrappers.getrandom
  )
endif()

if(NOT LIBC_TARGET_OS STREQUAL "linux")
  return()
endif()

add_header_library(state_types HDRS state_types.h
 DEPENDS libc.hdr.types.res_state libc.hdr.types.struct_sockaddr_in
 libc.hdr.types.struct_sockaddr_storage libc.hdr.resolv_macros
 libc.include.llvm-libc-types.__res_state_data)
add_object_library(config SRCS config.cpp HDRS config.h
 DEPENDS .state_types libc.src.__support.net.text_database
 libc.src.__support.common libc.src.arpa.inet.inet_pton
 libc.hdr.netdb_macros libc.hdr.sys_socket_macros libc.hdr.types.struct_sockaddr_in6)
add_object_library(state SRCS state.cpp HDRS state.h
 DEPENDS .config .state_types libc.src.__support.libc_errno
 libc.src.__support.CPP.limits libc.hdr.errno_macros libc.hdr.netdb_macros libc.hdr.sys_socket_macros)

add_entrypoint_object(__res_state SRCS __res_state.cpp HDRS __res_state.h DEPENDS .state libc.hdr.types.res_state libc.src.__support.net.host_error libc.src.__support.common libc.hdr.errno_macros libc.hdr.netdb_macros)

add_entrypoint_object(res_init SRCS res_init.cpp HDRS res_init.h DEPENDS .state libc.hdr.types.res_state libc.src.__support.net.host_error libc.src.__support.common libc.hdr.errno_macros libc.hdr.netdb_macros)

add_entrypoint_object(res_ninit SRCS res_ninit.cpp HDRS res_ninit.h DEPENDS .state libc.hdr.types.res_state libc.src.__support.net.host_error libc.src.__support.common libc.hdr.errno_macros libc.hdr.netdb_macros)

add_entrypoint_object(res_close SRCS res_close.cpp HDRS res_close.h DEPENDS .state libc.hdr.types.res_state libc.src.__support.net.host_error libc.src.__support.common libc.hdr.errno_macros libc.hdr.netdb_macros)

add_entrypoint_object(res_nclose SRCS res_nclose.cpp HDRS res_nclose.h DEPENDS .state libc.hdr.types.res_state libc.src.__support.net.host_error libc.src.__support.common libc.hdr.errno_macros libc.hdr.netdb_macros)

set(resolver_wait_source linux/wait.cpp)
set(resolver_wait_deps libc.src.__support.OSUtil.osutil)
if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix" AND LIBC_MMIX_BUILD_CANCELLATION_WINDOWS)
  set(resolver_wait_source linux/mmix/wait.cpp)
  list(APPEND resolver_wait_deps libc.src.__support.threads.linux.mmix.cancellation_point)
endif()
add_object_library(transport SRCS transport.cpp ${resolver_wait_source}
 HDRS transport.h DEPENDS .config .dns_utils ${resolver_wait_deps}
 libc.hdr.stdint_proxy libc.hdr.types.struct_pollfd libc.hdr.types.struct_timespec
 libc.hdr.netdb_macros libc.hdr.poll_macros libc.hdr.sys_socket_macros libc.hdr.time_macros)

add_object_library(client SRCS client.cpp HDRS client.h
 DEPENDS .state .transport .query libc.hdr.func.malloc libc.hdr.func.free
 libc.hdr.netdb_macros libc.src.__support.net.host_error
 libc.src.__support.OSUtil.linux.syscall_wrappers.getrandom)

add_entrypoint_object(res_query SRCS res_query.cpp HDRS res_query.h DEPENDS .client libc.include.resolv libc.src.__support.common)

add_entrypoint_object(res_nquery SRCS res_nquery.cpp HDRS res_nquery.h DEPENDS .client libc.include.resolv libc.src.__support.common)

add_entrypoint_object(res_search SRCS res_search.cpp HDRS res_search.h DEPENDS .client libc.include.resolv libc.src.__support.common)

add_entrypoint_object(res_nsearch SRCS res_nsearch.cpp HDRS res_nsearch.h DEPENDS .client libc.include.resolv libc.src.__support.common)

add_entrypoint_object(res_querydomain SRCS res_querydomain.cpp HDRS res_querydomain.h DEPENDS .client libc.include.resolv libc.src.__support.common)

add_entrypoint_object(res_nquerydomain SRCS res_nquerydomain.cpp HDRS res_nquerydomain.h DEPENDS .client libc.include.resolv libc.src.__support.common)

add_entrypoint_object(res_send SRCS res_send.cpp HDRS res_send.h DEPENDS .client libc.include.resolv libc.src.__support.common)

add_entrypoint_object(res_nsend SRCS res_nsend.cpp HDRS res_nsend.h DEPENDS .client libc.include.resolv libc.src.__support.common)

add_entrypoint_object(res_nmkquery SRCS res_nmkquery.cpp HDRS res_nmkquery.h DEPENDS .client libc.include.resolv libc.src.__support.common)
