//===- MMIXLLVMlibcTest.cpp - MMIX LLVM libc policy tests ----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "SimpleDiagnosticConsumer.h"
#include "clang/Basic/DiagnosticIDs.h"
#include "clang/Basic/DiagnosticOptions.h"
#include "clang/Driver/Compilation.h"
#include "clang/Driver/Driver.h"
#include "clang/Driver/Job.h"
#include "clang/Driver/ToolChain.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/VirtualFileSystem.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include <memory>
#include <string>
#include <vector>

using namespace clang::driver;
using testing::Contains;
using testing::IsEmpty;
using testing::Not;

namespace {

class MMIXLLVMlibcTest : public testing::Test {
protected:
  static constexpr const char *Script =
      "/sysroot/lib/mmix-unknown-unknown/mmix-qemu.ld";
  static constexpr const char *CRT = "/sysroot/lib/mmix-unknown-unknown/crt1.o";
  static constexpr const char *LibC =
      "/sysroot/lib/mmix-unknown-unknown/libc.a";
  static constexpr const char *LibM =
      "/sysroot/lib/mmix-unknown-unknown/libm.a";
  static constexpr const char *Platform =
      "/sysroot/lib/mmix-unknown-unknown/libmmixplatform.a";

  struct Result {
    ToolChain::CStdlibType Library = ToolChain::CST_System;
    std::vector<std::string> Args;
    std::vector<std::string> Errors;
  };

  static Result build(llvm::ArrayRef<const char *> Options,
                      llvm::StringRef Missing = {}) {
    auto FS = llvm::makeIntrusiveRefCnt<llvm::vfs::InMemoryFileSystem>();
    for (const char *Path :
         {"/input.c", "/input.o", "/custom.ld", "/other/libm.a",
          "/manual/.keep", "/sysroot/include/mmix-unknown-unknown/stdio.h",
          Script, CRT, LibC, LibM, Platform,
          "/resource/lib/mmix-unknown-unknown/libclang_rt.builtins.a",
          "/resource/lib/mmix-unknown-unknown/libclang_rt.atomic.a",
          "/resource/lib/mmix-unknown-unknown/libclang_rt.stack_protector.a"})
      if (Missing != Path)
        FS->addFile(Path, 0, llvm::MemoryBuffer::getMemBuffer(""));

    auto *Consumer = new SimpleDiagnosticConsumer;
    clang::DiagnosticOptions DiagOpts;
    clang::DiagnosticsEngine Diags(clang::DiagnosticIDs::create(), DiagOpts,
                                   Consumer);
    Driver D("/bin/clang", "mmix-unknown-unknown", Diags, "clang LLVM compiler",
             FS);
    llvm::SmallVector<const char *, 8> Args = {
        "/bin/clang", "--sysroot=/sysroot", "-resource-dir", "/resource"};
    Args.append(Options.begin(), Options.end());
    std::unique_ptr<Compilation> C(D.BuildCompilation(Args));
    EXPECT_TRUE(C);
    Result R;
    if (!C)
      return R;
    R.Library = C->getDefaultToolChain().GetCStdlibType(C->getArgs());
    for (const auto &Error : Consumer->Errors)
      R.Errors.push_back(llvm::sys::path::convert_to_slash(Error));
    if (R.Errors.empty()) {
      EXPECT_EQ(C->getJobs().size(), 1u);
    }
    for (const Command &Job : C->getJobs())
      for (const char *Arg : Job.getArguments())
        R.Args.push_back(llvm::sys::path::convert_to_slash(Arg));
    return R;
  }
};

TEST_F(MMIXLLVMlibcTest, DefaultsToLLVMlibcAndHonorsLastSelection) {
  auto Select = [](llvm::ArrayRef<const char *> Flags) {
    llvm::SmallVector<const char *, 4> Args = {"-nostdinc", "-fsyntax-only",
                                               "/input.c"};
    Args.append(Flags.begin(), Flags.end());
    auto R = build(Args);
    EXPECT_THAT(R.Errors, IsEmpty());
    return R.Library;
  };
  EXPECT_EQ(Select({}), ToolChain::CST_LLVMLibC);
  EXPECT_EQ(Select({"--cstdlib=newlib"}), ToolChain::CST_Newlib);
  EXPECT_EQ(Select({"--cstdlib=llvm-libc"}), ToolChain::CST_LLVMLibC);
  EXPECT_EQ(Select({"--cstdlib=picolibc", "--cstdlib=llvm-libc"}),
            ToolChain::CST_LLVMLibC);
  EXPECT_EQ(Select({"--cstdlib=llvm-libc", "--cstdlib=newlib"}),
            ToolChain::CST_Newlib);
}

TEST_F(MMIXLLVMlibcTest, CanonicalInstallationPaths) {
  auto Compile = build({"-fsyntax-only", "/input.c"});
  EXPECT_THAT(Compile.Errors, IsEmpty());
  EXPECT_THAT(Compile.Args, Contains("/sysroot/include/mmix-unknown-unknown"));

  auto Link = build({"/input.o", "-lm"});
  EXPECT_THAT(Link.Errors, IsEmpty());
  EXPECT_THAT(Link.Args, Contains("-L/sysroot/lib/mmix-unknown-unknown"));
  EXPECT_THAT(Link.Args, Contains(Script));
  EXPECT_THAT(Link.Args, Contains(CRT));
  EXPECT_THAT(Link.Args, Contains(LibC));
  EXPECT_THAT(Link.Args, Contains(Platform));
}

TEST_F(MMIXLLVMlibcTest, DiagnosesEachMissingResourceBeforeLinking) {
  for (const char *Path : {Script, CRT, LibC, LibM, Platform}) {
    SCOPED_TRACE(Path);
    auto R = build({"/input.o", "-lm"}, Path);
    EXPECT_THAT(R.Args, IsEmpty());
    EXPECT_THAT(R.Errors,
                testing::ElementsAre(
                    std::string("no such file or directory: '") + Path + "'"));
  }
}

TEST_F(MMIXLLVMlibcTest, SuppressesOnlyRequestedInputs) {
  auto Custom = build({"/input.o", "-T", "/custom.ld"}, Script);
  EXPECT_THAT(Custom.Errors, IsEmpty());
  EXPECT_THAT(Custom.Args, Contains("/custom.ld"));
  EXPECT_THAT(Custom.Args, Not(Contains(Script)));
  EXPECT_THAT(Custom.Args, Contains(CRT));
  EXPECT_THAT(Custom.Args, Contains(Platform));

  auto NoStart = build({"/input.o", "-nostartfiles"}, CRT);
  EXPECT_THAT(NoStart.Errors, IsEmpty());
  EXPECT_THAT(NoStart.Args, Contains(Script));
  EXPECT_THAT(NoStart.Args, Not(Contains(CRT)));
  EXPECT_THAT(NoStart.Args, Contains(Platform));

  auto NoLibs = build({"/input.o", "-nodefaultlibs"}, Platform);
  EXPECT_THAT(NoLibs.Errors, IsEmpty());
  EXPECT_THAT(NoLibs.Args, Contains(Script));
  EXPECT_THAT(NoLibs.Args, Contains(CRT));
  EXPECT_THAT(NoLibs.Args, Not(Contains(LibC)));
  EXPECT_THAT(NoLibs.Args, Not(Contains(Platform)));
}

TEST_F(MMIXLLVMlibcTest, FullyManualLinkOmitsDefaultInputs) {
  auto R =
      build({"--sysroot=/manual", "/input.o", "-nostdlib", "-T", "/custom.ld"});
  EXPECT_THAT(R.Errors, IsEmpty());
  EXPECT_THAT(R.Args, Contains("/custom.ld"));
  for (const char *Path : {Script, CRT, LibC, Platform})
    EXPECT_THAT(R.Args, Not(Contains(Path)));
}

TEST_F(MMIXLLVMlibcTest, AcceptsExplicitMathLibraryFromUserDirectory) {
  auto R = build({"/input.o", "-L/other", "-lm"}, LibM);
  EXPECT_THAT(R.Errors, IsEmpty());
  EXPECT_THAT(R.Args, Contains("-L/other"));
  EXPECT_THAT(R.Args, Contains("-lm"));
}

} // namespace
