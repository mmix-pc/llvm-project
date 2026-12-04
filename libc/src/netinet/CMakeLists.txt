add_entrypoint_object(
  in6addr_any
  SRCS
    in6addr_any.cpp
  HDRS
    in6addr_any.h
  DEPENDS
    libc.hdr.netinet_in_macros
    libc.hdr.types.struct_in6_addr
    libc.src.__support.common
    libc.src.__support.macros.config
)

add_entrypoint_object(
  in6addr_loopback
  SRCS
    in6addr_loopback.cpp
  HDRS
    in6addr_loopback.h
  DEPENDS
    libc.hdr.netinet_in_macros
    libc.hdr.types.struct_in6_addr
    libc.src.__support.common
    libc.src.__support.macros.config
)

add_entrypoint_object(ether_aton_r SRCS ether_aton_r.cpp HDRS ether_aton_r.h DEPENDS libc.hdr.types.struct_ether_addr libc.src.__support.common)

add_entrypoint_object(ether_aton SRCS ether_aton.cpp HDRS ether_aton.h DEPENDS libc.hdr.types.struct_ether_addr libc.src.__support.common .ether_aton_r)

add_entrypoint_object(ether_ntoa_r SRCS ether_ntoa_r.cpp HDRS ether_ntoa_r.h DEPENDS libc.hdr.types.struct_ether_addr libc.src.__support.common)

add_entrypoint_object(ether_ntoa SRCS ether_ntoa.cpp HDRS ether_ntoa.h DEPENDS libc.hdr.types.struct_ether_addr libc.src.__support.common .ether_ntoa_r)

if(LIBC_TARGET_OS_IS_LINUX)
add_entrypoint_object(ether_hostton SRCS ether_hostton.cpp HDRS ether_hostton.h DEPENDS libc.hdr.types.struct_ether_addr libc.src.__support.common .ether_aton_r libc.src.__support.OSUtil.linux.syscall_wrappers.open libc.src.__support.OSUtil.linux.syscall_wrappers.read libc.src.__support.OSUtil.linux.syscall_wrappers.close libc.src.errno.errno libc.hdr.errno_macros libc.hdr.fcntl_macros)
endif()

add_header_library(ipv6_options HDRS ipv6_options.h DEPENDS libc.include.netinet_in libc.include.netinet_ip6 libc.include.sys_socket libc.src.__support.macros.config)
add_header_library(ipv6_routing HDRS ipv6_routing.h DEPENDS libc.include.netinet_in libc.include.netinet_ip6 libc.src.__support.macros.config)
add_entrypoint_object(inet6_option_space SRCS inet6_option_space.cpp HDRS inet6_option_space.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_option_init SRCS inet6_option_init.cpp HDRS inet6_option_init.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_option_append SRCS inet6_option_append.cpp HDRS inet6_option_append.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_option_alloc SRCS inet6_option_alloc.cpp HDRS inet6_option_alloc.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_option_next SRCS inet6_option_next.cpp HDRS inet6_option_next.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_option_find SRCS inet6_option_find.cpp HDRS inet6_option_find.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_opt_init SRCS inet6_opt_init.cpp HDRS inet6_opt_init.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_opt_append SRCS inet6_opt_append.cpp HDRS inet6_opt_append.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_opt_finish SRCS inet6_opt_finish.cpp HDRS inet6_opt_finish.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_opt_set_val SRCS inet6_opt_set_val.cpp HDRS inet6_opt_set_val.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_opt_next SRCS inet6_opt_next.cpp HDRS inet6_opt_next.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_opt_find SRCS inet6_opt_find.cpp HDRS inet6_opt_find.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_opt_get_val SRCS inet6_opt_get_val.cpp HDRS inet6_opt_get_val.h DEPENDS .ipv6_options libc.src.__support.common)
add_entrypoint_object(inet6_rth_space SRCS inet6_rth_space.cpp HDRS inet6_rth_space.h DEPENDS .ipv6_routing libc.src.__support.common)
add_entrypoint_object(inet6_rth_init SRCS inet6_rth_init.cpp HDRS inet6_rth_init.h DEPENDS .ipv6_routing libc.src.__support.common)
add_entrypoint_object(inet6_rth_add SRCS inet6_rth_add.cpp HDRS inet6_rth_add.h DEPENDS .ipv6_routing libc.src.__support.common)
add_entrypoint_object(inet6_rth_reverse SRCS inet6_rth_reverse.cpp HDRS inet6_rth_reverse.h DEPENDS .ipv6_routing libc.src.__support.common)
add_entrypoint_object(inet6_rth_segments SRCS inet6_rth_segments.cpp HDRS inet6_rth_segments.h DEPENDS .ipv6_routing libc.src.__support.common)
add_entrypoint_object(inet6_rth_getaddr SRCS inet6_rth_getaddr.cpp HDRS inet6_rth_getaddr.h DEPENDS .ipv6_routing libc.src.__support.common)

if(LIBC_TARGET_OS_IS_LINUX)
add_header_library(reserved_port HDRS reserved_port.h DEPENDS libc.include.netinet_in libc.src.sys.socket.bind libc.src.unistd.getpid libc.src.__support.CPP.atomic libc.src.__support.libc_errno libc.hdr.errno_macros)
add_header_library(source_filter HDRS source_filter.h DEPENDS libc.include.netinet_in libc.src.sys.socket.getsockopt libc.src.sys.socket.setsockopt libc.src.stdlib.malloc libc.src.stdlib.free libc.src.__support.libc_errno libc.hdr.errno_macros)
add_header_library(ether_database HDRS ether_database.h DEPENDS libc.include.netinet_ether libc.src.__support.net.text_database .ether_aton_r libc.src.__support.libc_errno)
add_entrypoint_object(bindresvport SRCS bindresvport.cpp HDRS bindresvport.h DEPENDS .reserved_port libc.src.__support.common)
add_entrypoint_object(bindresvport6 SRCS bindresvport6.cpp HDRS bindresvport6.h DEPENDS .reserved_port libc.src.__support.common)
add_entrypoint_object(getipv4sourcefilter SRCS getipv4sourcefilter.cpp HDRS getipv4sourcefilter.h DEPENDS .source_filter libc.src.__support.common)
add_entrypoint_object(setipv4sourcefilter SRCS setipv4sourcefilter.cpp HDRS setipv4sourcefilter.h DEPENDS .source_filter libc.src.__support.common)
add_entrypoint_object(getsourcefilter SRCS getsourcefilter.cpp HDRS getsourcefilter.h DEPENDS .source_filter libc.src.__support.common)
add_entrypoint_object(setsourcefilter SRCS setsourcefilter.cpp HDRS setsourcefilter.h DEPENDS .source_filter libc.src.__support.common)
add_entrypoint_object(ether_ntohost SRCS ether_ntohost.cpp HDRS ether_ntohost.h DEPENDS .ether_database libc.src.__support.common)
add_entrypoint_object(ether_line SRCS ether_line.cpp HDRS ether_line.h DEPENDS .ether_database libc.src.__support.common)
endif()
