if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/${LIBC_TARGET_OS})
endif()

add_entrypoint_object(
  utimes
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.utimes
)

add_entrypoint_object(
  setitimer
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.setitimer
)

add_entrypoint_object(
  getitimer
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.getitimer
)

add_entrypoint_object(
  gettimeofday
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.gettimeofday
)

add_entrypoint_object(
  settimeofday
  ALIAS
  DEPENDS
    .${LIBC_TARGET_OS}.settimeofday
)

if(LIBC_TARGET_OS_IS_LINUX AND LIBC_TARGET_ARCHITECTURE MATCHES "^(mmix|x86_64)$")
  add_entrypoint_object(adjtime ALIAS DEPENDS .linux.adjtime)
endif()
