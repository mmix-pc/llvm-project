option(LIBC_MMIX_BUILD_NDBM "Build the optional NDBM database interfaces" OFF)
if(NOT LIBC_MMIX_BUILD_NDBM)
  return()
endif()
if(NOT LIBC_MMIX_BUILD_CORE)
  message(FATAL_ERROR "MMIX NDBM requires core string services")
endif()

set(MMIX_NDBM_ENTRYPOINTS
  libc.src.ndbm.dbm_clearerr
  libc.src.ndbm.dbm_close
  libc.src.ndbm.dbm_delete
  libc.src.ndbm.dbm_error
  libc.src.ndbm.dbm_fetch
  libc.src.ndbm.dbm_firstkey
  libc.src.ndbm.dbm_nextkey
  libc.src.ndbm.dbm_open
  libc.src.ndbm.dbm_store
)
list(APPEND TARGET_LIBC_ENTRYPOINTS ${MMIX_NDBM_ENTRYPOINTS})
