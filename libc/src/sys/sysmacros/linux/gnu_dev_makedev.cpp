//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// Linux implementation of makedev.
///
//===----------------------------------------------------------------------===//

#include "src/sys/sysmacros/gnu_dev_makedev.h"
#include "src/sys/sysmacros/makedev.h"
#include "src/__support/common.h"

namespace LIBC_NAMESPACE_DECL {

LLVM_LIBC_FUNCTION(dev_t, gnu_dev_makedev, (unsigned int major, unsigned int minor)) {
  return LIBC_NAMESPACE::makedev(major, minor);
}

} // namespace LIBC_NAMESPACE_DECL
