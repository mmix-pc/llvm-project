add_subdirectory(linux)
foreach(name lckpwdf ulckpwdf)
  add_entrypoint_object(${name} ALIAS DEPENDS .linux.${name})
endforeach()

if(NOT TARGET libc.src.__support.File.file OR NOT TARGET libc.src.__support.File.platform_file)
  return()
endif()

add_object_library(
  lookup
  SRCS shadow_lookup.cpp
  HDRS lookup.h
  DEPENDS
    libc.hdr.types.struct_spwd
    libc.hdr.types.size_t
    libc.src.__support.CPP.limits
    libc.src.__support.CPP.string_view
    libc.src.__support.File.account_database
    libc.src.__support.File.platform_file
    libc.src.pwd.field_tokenizer
)

add_entrypoint_object(
  getspnam_r
  SRCS getspnam_r.cpp
  HDRS getspnam_r.h
  DEPENDS .lookup libc.src.__support.common
)

add_entrypoint_object(
  getspnam
  SRCS getspnam.cpp
  HDRS getspnam.h
  DEPENDS .lookup .getspnam_r libc.src.__support.common
)

add_object_library(stream SRCS stream.cpp HDRS stream.h
  DEPENDS .lookup libc.hdr.types.struct_spwd libc.src.__support.File.account_stream)
foreach(name fgetspent fgetspent_r)
  add_entrypoint_object(${name} SRCS ${name}.cpp HDRS ${name}.h
    DEPENDS .stream libc.hdr.types.FILE libc.hdr.types.size_t libc.src.__support.common)
endforeach()
add_entrypoint_object(putspent SRCS putspent.cpp HDRS putspent.h
  DEPENDS libc.hdr.types.FILE libc.hdr.types.struct_spwd
    libc.src.__support.File.account_output libc.src.__support.common)
