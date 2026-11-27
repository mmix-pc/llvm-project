//===----------------------------------------------------------------------===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//===----------------------------------------------------------------------===//

#ifndef LIBCXXABI_MMIX_FORCED_CATCH_H
#define LIBCXXABI_MMIX_FORCED_CATCH_H

#include "../cxa_exception.h"

namespace __cxxabiv1 {
// Rename only entry definitions. Internal ABI calls still traverse the public
// wrappers and retire propagation ownership just like compiler-generated calls.
extern "C" void* __cxa_mmix_begin_catch_impl(void*) noexcept;
extern "C" void __cxa_mmix_end_catch_impl();
namespace mmix {
_LIBCXXABI_HIDDEN void destroy_context_exception(void*, decltype(__cxa_exception::exceptionDestructor));
_LIBCXXABI_HIDDEN bool forced_catch_idle();
_LIBCXXABI_HIDDEN bool begin_forced_catch(_Unwind_Exception*, __cxa_eh_globals*, void*&);
_LIBCXXABI_HIDDEN bool end_forced_catch(__cxa_eh_globals*);
_LIBCXXABI_HIDDEN void rethrow_forced_catch(__cxa_eh_globals*);
} // namespace mmix
} // namespace __cxxabiv1
#endif
