//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIBC_TYPES_GLOB_T_H
#define LLVM_LIBC_TYPES_GLOB_T_H

#include "size_t.h"

struct dirent;
struct stat;

typedef struct {
  size_t gl_pathc;
  char **gl_pathv;
  size_t gl_offs;
  // Keep the layout identical regardless of the requested public namespace.
  int gl_flags; // Input flags, augmented with GLOB_MAGCHAR when appropriate.
  // Applications initialize all five callbacks when using GLOB_ALTDIRFUNC.
  void (*gl_closedir)(void *);
  struct dirent *(*gl_readdir)(void *);
  void *(*gl_opendir)(const char *);
  int (*gl_lstat)(const char *, struct stat *);
  int (*gl_stat)(const char *, struct stat *);
} glob_t;

#endif
