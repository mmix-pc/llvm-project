//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// Linux implementation of major.
///
//===----------------------------------------------------------------------===//

#include "src/sys/sysmacros/gnu_dev_major.h"
#include "src/sys/sysmacros/major.h"
#include "src/__support/common.h"

namespace LIBC_NAMESPACE_DECL {

LLVM_LIBC_FUNCTION(unsigned int, gnu_dev_major, (dev_t dev)) {
  return LIBC_NAMESPACE::major(dev);
}

} // namespace LIBC_NAMESPACE_DECL
