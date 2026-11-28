add_entrypoint_object(
  makedev
  SRCS
    makedev.cpp
  HDRS
    ../makedev.h
  DEPENDS
    libc.hdr.types.dev_t
    libc.src.__support.common
    libc.src.__support.macros.config
)

add_entrypoint_object(
  major
  SRCS
    major.cpp
  HDRS
    ../major.h
  DEPENDS
    libc.hdr.types.dev_t
    libc.src.__support.common
    libc.src.__support.macros.config
)

add_entrypoint_object(
  minor
  SRCS
    minor.cpp
  HDRS
    ../minor.h
  DEPENDS
    libc.hdr.types.dev_t
    libc.src.__support.common
    libc.src.__support.macros.config
)

add_entrypoint_object(
  gnu_dev_major
  SRCS gnu_dev_major.cpp
  HDRS ../gnu_dev_major.h
  DEPENDS
    .major
    libc.hdr.types.dev_t
    libc.src.__support.common
)

add_entrypoint_object(
  gnu_dev_minor
  SRCS gnu_dev_minor.cpp
  HDRS ../gnu_dev_minor.h
  DEPENDS
    .minor
    libc.hdr.types.dev_t
    libc.src.__support.common
)

add_entrypoint_object(
  gnu_dev_makedev
  SRCS gnu_dev_makedev.cpp
  HDRS ../gnu_dev_makedev.h
  DEPENDS
    .makedev
    libc.hdr.types.dev_t
    libc.src.__support.common
)
