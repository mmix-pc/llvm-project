set(readv_source readv.cpp)
set(writev_source writev.cpp)
if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  include(${LIBC_SOURCE_DIR}/config/linux/mmix/CancellationPoints.cmake)
  mmix_select_cancellation_points(readv writev)
endif()

add_entrypoint_object(
  writev
  SRCS
    ${writev_source}
  HDRS
    ../writev.h
  DEPENDS
    libc.hdr.types.ssize_t
    libc.hdr.types.struct_iovec
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.__support.common
    libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options}
)

add_entrypoint_object(
  readv
  SRCS
    ${readv_source}
  HDRS
    ../readv.h
  DEPENDS
    libc.hdr.types.ssize_t
    libc.hdr.types.struct_iovec
    libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil
    libc.src.__support.common
    libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options}
)

set(preadv_source preadv.cpp)
set(pwritev_source pwritev.cpp)
set(preadv2_source preadv2.cpp)
set(pwritev2_source pwritev2.cpp)
if(LIBC_TARGET_ARCHITECTURE STREQUAL "mmix")
  include(${LIBC_SOURCE_DIR}/config/linux/mmix/CancellationPoints.cmake)
  mmix_select_cancellation_points(preadv pwritev preadv2 pwritev2)
endif()
add_entrypoint_object(preadv SRCS ${preadv_source} HDRS ../preadv.h
  DEPENDS libc.hdr.types.ssize_t libc.hdr.types.size_t libc.hdr.types.off_t
    libc.hdr.types.struct_iovec libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil libc.src.__support.common libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options})
add_entrypoint_object(pwritev SRCS ${pwritev_source} HDRS ../pwritev.h
  DEPENDS libc.hdr.types.ssize_t libc.hdr.types.size_t libc.hdr.types.off_t
    libc.hdr.types.struct_iovec libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil libc.src.__support.common libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options})
add_entrypoint_object(preadv2 SRCS ${preadv2_source} HDRS ../preadv2.h
  DEPENDS libc.hdr.types.ssize_t libc.hdr.types.size_t libc.hdr.types.off_t
    libc.hdr.types.struct_iovec libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil libc.src.__support.common libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options})
add_entrypoint_object(pwritev2 SRCS ${pwritev2_source} HDRS ../pwritev2.h
  DEPENDS libc.hdr.types.ssize_t libc.hdr.types.size_t libc.hdr.types.off_t
    libc.hdr.types.struct_iovec libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil libc.src.__support.common libc.src.errno.errno
    ${mmix_cancellation_dependency}
  COMPILE_OPTIONS ${mmix_cancellation_options})

add_entrypoint_object(process_vm_readv SRCS process_vm_readv.cpp HDRS ../process_vm_readv.h
  DEPENDS libc.hdr.types.pid_t libc.hdr.types.ssize_t
    libc.hdr.types.struct_iovec libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil libc.src.__support.common libc.src.errno.errno)

add_entrypoint_object(process_vm_writev SRCS process_vm_writev.cpp HDRS ../process_vm_writev.h
  DEPENDS libc.hdr.types.pid_t libc.hdr.types.ssize_t
    libc.hdr.types.struct_iovec libc.include.sys_syscall
    libc.src.__support.OSUtil.osutil libc.src.__support.common libc.src.errno.errno)
