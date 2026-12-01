add_object_library(password_lock
  SRCS password_lock.cpp
  HDRS ../password_lock.h
  DEPENDS libc.hdr.errno_macros libc.hdr.fcntl_macros libc.hdr.time_macros libc.hdr.stdio_macros
    libc.hdr.types.struct_timespec libc.src.__support.CPP.atomic
    libc.src.__support.CPP.limits libc.src.__support.OSUtil.osutil
    libc.src.__support.OSUtil.linux.syscall_wrappers.close
    libc.src.__support.OSUtil.linux.syscall_wrappers.fcntl
    libc.src.__support.OSUtil.linux.syscall_wrappers.nanosleep
    libc.src.__support.time.clock_gettime)
foreach(name lckpwdf ulckpwdf)
  add_entrypoint_object(${name} SRCS ${name}.cpp HDRS ../${name}.h
    DEPENDS .password_lock libc.src.__support.common libc.src.errno.errno)
endforeach()
