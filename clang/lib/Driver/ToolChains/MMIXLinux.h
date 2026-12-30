//===--- MMIXLinux.h - MMIX Linux ToolChain --------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_MMIXLINUX_H
#define LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_MMIXLINUX_H

#include "MMIX.h"

namespace clang::driver::toolchains {

class LLVM_LIBRARY_VISIBILITY MMIXLinuxToolChain final
    : public MMIXToolChainBase {
  bool ThreadedCXX = false;
  bool SharedC = false;

public:
  bool hasThreadedCXXProfile() const { return ThreadedCXX; }
  bool hasSharedCProfile() const { return SharedC; }
  bool validateSharedCProfile() const;
  bool validateSharedCXXProfile() const;
  MMIXLinuxToolChain(const Driver &D, const llvm::Triple &Triple,
                     const llvm::opt::ArgList &Args);

  bool isPIEDefault(const llvm::opt::ArgList &Args) const override;
  // Native Linux system and environment search is not implemented yet.
  bool isCrossCompiling() const override { return true; }
  RuntimeLibType GetRuntimeLibType(const llvm::opt::ArgList &) const override {
    return RLT_CompilerRT;
  }
  CStdlibType GetCStdlibType(const llvm::opt::ArgList &) const override {
    return CST_LLVMLibC;
  }
  UnwindLibType GetUnwindLibType(const llvm::opt::ArgList &Args) const override;
  std::string getSysrootFile(StringRef Name,
                             StringRef Directory = "usr/lib") const;
  void
  addClangTargetOptions(const llvm::opt::ArgList &Args,
                        llvm::opt::ArgStringList &CC1Args, BoundArch BA,
                        Action::OffloadKind DeviceOffloadKind) const override;
  void AddCXXStdlibLibArgs(const llvm::opt::ArgList &Args,
                           llvm::opt::ArgStringList &CmdArgs) const override;
  void
  AddClangSystemIncludeArgs(const llvm::opt::ArgList &Args,
                            llvm::opt::ArgStringList &CC1Args) const override;
  void AddClangCXXStdlibIncludeArgs(
      const llvm::opt::ArgList &Args,
      llvm::opt::ArgStringList &CC1Args) const override;

protected:
  Tool *buildLinker() const override;
};

} // namespace clang::driver::toolchains

#endif
