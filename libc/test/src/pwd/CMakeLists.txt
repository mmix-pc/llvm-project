add_custom_target(libc_pwd_unittests)

if(NOT TARGET libc.src.pwd.pwd_utils)
  return()
endif()

add_libc_test(
  query_test
  SUITE libc_pwd_unittests
  SRCS
    query_test.cpp
    ${LIBC_SOURCE_DIR}/src/pwd/getpwnam_r.cpp
    ${LIBC_SOURCE_DIR}/src/pwd/getpwuid_r.cpp
    ${LIBC_SOURCE_DIR}/src/pwd/getpwnam.cpp
    ${LIBC_SOURCE_DIR}/src/pwd/getpwuid.cpp
  DEPENDS
    libc.src.pwd.lookup
    libc.src.__support.common
    libc.src.stdio.remove
)

add_libc_test(
  lookup_test
  SUITE libc_pwd_unittests
  SRCS lookup_test.cpp
  DEPENDS
    libc.src.__support.File.file
    libc.src.__support.File.platform_file
    libc.src.__support.libc_errno
    libc.src.pwd.pwd_utils
    libc.src.pwd.lookup
    libc.src.stdio.remove
    libc.src.unistd.dup
    libc.src.unistd.close
)

add_libc_test(
  field_tokenizer_test
  SUITE
    libc_pwd_unittests
  SRCS
    field_tokenizer_test.cpp
  DEPENDS
    libc.src.__support.CPP.span
    libc.src.pwd.pwd_utils
)

add_libc_test(
  flat_file_db_test
  SUITE
    libc_pwd_unittests
  SRCS
    flat_file_db_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.src.__support.CPP.span
    libc.src.__support.File.file
    libc.src.__support.File.platform_file
    libc.src.pwd.pwd_utils
    libc.src.stdio.remove
    libc.src.string.string_utils
)

add_libc_test(
  pwd_utils_test
  SUITE
    libc_pwd_unittests
  SRCS
    pwd_utils_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.types.struct_passwd
    libc.src.pwd.pwd_utils
)

add_libc_test(
  getpwent_test
  SUITE
    libc_pwd_unittests
  SRCS
    getpwent_test.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.types.struct_passwd
    libc.src.__support.File.file
    libc.src.__support.File.platform_file
    libc.src.errno.errno
    libc.src.pwd.endpwent
    libc.src.pwd.getpwent
    libc.src.pwd.pwd_utils
    libc.src.pwd.setpwent
    libc.src.stdio.remove
    libc.src.string.string_utils
)

add_libc_test(
  getpwent_failure_test
  SUITE libc_pwd_unittests
  SRCS
    getpwent_failure_test.cpp
    ${LIBC_SOURCE_DIR}/src/pwd/getpwent.cpp
    ${LIBC_SOURCE_DIR}/src/pwd/setpwent.cpp
    ${LIBC_SOURCE_DIR}/src/pwd/endpwent.cpp
  DEPENDS
    libc.hdr.errno_macros
    libc.hdr.func.free
    libc.hdr.func.malloc
    libc.hdr.func.realloc
    libc.hdr.stdio_macros
    libc.hdr.types.struct_passwd
    libc.src.__support.CPP.functional
    libc.src.__support.File.account_database
    libc.src.__support.File.file
    libc.src.__support.char_vector
    libc.src.__support.common
    libc.src.__support.ctype_utils
    libc.src.__support.libc_errno
    libc.src.__support.str_to_integer
    libc.src.pwd.field_tokenizer
    libc.src.string.memory_utils.inline_memcpy
    libc.src.string.string_utils
)

add_libc_test(account_stream_test SUITE libc_pwd_unittests
  SRCS account_stream_test.cpp
  DEPENDS libc.src.pwd.fgetpwent libc.src.pwd.fgetpwent_r libc.src.pwd.putpwent
    libc.src.shadow.fgetspent libc.src.shadow.fgetspent_r libc.src.shadow.putspent
    libc.src.__support.File.file libc.src.__support.libc_errno libc.src.stdio.remove)

add_libc_test(account_stream_failure_test SUITE libc_pwd_unittests
  SRCS account_stream_failure_test.cpp
  DEPENDS libc.src.__support.File.account_stream libc.src.__support.File.account_output
    libc.hdr.func.malloc libc.hdr.func.realloc)
