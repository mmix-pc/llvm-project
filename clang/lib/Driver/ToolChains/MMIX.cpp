//===--- MMIX.cpp - MMIX ToolChain Implementations ----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MMIX.h"
#include "clang/Basic/DiagnosticDriver.h"
#include "clang/Driver/CommonArgs.h"
#include "clang/Driver/Compilation.h"
#include "clang/Driver/Driver.h"
#include "clang/Driver/Job.h"
#include "clang/Driver/Tool.h"
#include "clang/Options/Options.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Option/ArgList.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/VirtualFileSystem.h"

using namespace clang;
using namespace clang::driver;
using namespace clang::driver::toolchains;
using namespace llvm::opt;

const char *toolchains::getMMIXLinker(const ToolChain &TC,
                                      const ArgList &Args) {
  const Driver &D = TC.getDriver();
  if (D.getDiags().hasErrorOccurred())
    return nullptr;

  std::string Path = TC.GetLinkerPath();
  if (D.getDiags().hasErrorOccurred())
    return nullptr;

  // An alternate name or wrapper needs an explicit LLD flavor. Both
  // toolchains already reject any other -fuse-ld= value.
  if (Args.hasArg(options::OPT_ld_path_EQ)) {
    StringRef Name = llvm::sys::path::filename(Path);
    if (Name != "ld.lld" && Name != "ld.lld.exe" &&
        !Args.hasArg(options::OPT_fuse_ld_EQ)) {
      D.Diag(diag::err_drv_clang_unsupported)
          << "an alternate MMIX linker name without -fuse-ld=lld";
      return nullptr;
    }
  }
  return Args.MakeArgString(Path);
}

static bool isRegularFile(const ToolChain &TC, StringRef Path) {
  auto Status = TC.getVFS().status(Path);
  return Status && Status->isRegularFile();
}

bool mmix::requireFile(const ToolChain &TC, StringRef Path) {
  if (isRegularFile(TC, Path))
    return true;
  TC.getDriver().Diag(diag::err_drv_no_such_file) << Path;
  return false;
}

static bool isDirectory(const ToolChain &TC, StringRef Path) {
  auto Status = TC.getVFS().status(Path);
  return Status && Status->isDirectory();
}

bool mmix::requireDirectory(const ToolChain &TC, StringRef Path) {
  if (isDirectory(TC, Path))
    return true;
  TC.getDriver().Diag(diag::err_drv_no_such_file) << Path;
  return false;
}

namespace {

class UnsupportedAssembler final : public Tool {
public:
  UnsupportedAssembler(const ToolChain &TC)
      : Tool(TC.getTriple().isOSLinux() ? "MMIXLinux::Unavailable"
                                        : "MMIX::UnsupportedAssembler",
             TC.getTriple().isOSLinux() ? "external assembly for MMIX Linux"
                                        : "MMIX external assembler",
             TC) {}

  bool hasIntegratedCPP() const override { return false; }

  void ConstructJob(Compilation &C, const JobAction &, const InputInfo &,
                    const InputInfoList &, const ArgList &,
                    const char *) const override {
    C.getDriver().Diag(diag::err_drv_clang_unsupported)
        << (getToolChain().getTriple().isOSLinux()
                ? "external assembly for MMIX Linux"
                : "external assembly for MMIX");
  }
};

static bool isLinkerPluginOption(StringRef Value) {
  return Value == "-plugin" || Value == "--plugin" ||
         Value.starts_with("-plugin=") || Value.starts_with("--plugin=");
}

static bool diagnoseUnsupportedLinkMode(Compilation &C, const ToolChain &TC,
                                        const ArgList &Args) {
  const Driver &D = C.getDriver();
  const bool IsHosted = !D.SysRoot.empty();
  const bool IsRelocatable = Args.hasArg(options::OPT_r);
  auto Diagnose = [&](StringRef Mode) {
    D.Diag(diag::err_drv_clang_unsupported) << Mode;
    return true;
  };

  if (Args.hasArg(options::OPT_shared))
    return Diagnose("shared linking for MMIX");
  if (Args.hasArg(options::OPT_dynamic, options::OPT_rdynamic))
    return Diagnose("dynamic linking for MMIX");
  if (Args.hasArg(options::OPT_pie, options::OPT_static_pie))
    return Diagnose("PIE linking for MMIX");
  if (const Arg *A = Args.getLastArg(
          options::OPT_fPIC, options::OPT_fno_PIC, options::OPT_fpic,
          options::OPT_fno_pic, options::OPT_fPIE, options::OPT_fno_PIE,
          options::OPT_fpie, options::OPT_fno_pie)) {
    if (A->getOption().matches(options::OPT_fPIC) ||
        A->getOption().matches(options::OPT_fpic) ||
        A->getOption().matches(options::OPT_fPIE) ||
        A->getOption().matches(options::OPT_fpie))
      return Diagnose("position-independent linking for MMIX");
  }
  if (IsRelocatable && TC.getLTOMode(Args) != LTOK_None)
    return Diagnose("LTO relocatable linking for MMIX");
  for (const Arg *A : Args.filtered(options::OPT_Wl_COMMA))
    for (StringRef Value : A->getValues())
      if (isLinkerPluginOption(Value))
        return Diagnose("linker plugin loading for MMIX");
  for (StringRef Value : Args.getAllArgValues(options::OPT_Xlinker))
    if (isLinkerPluginOption(Value))
      return Diagnose("linker plugin loading for MMIX");
  if (const Arg *A = Args.getLastArg(options::OPT_fuse_ld_EQ)) {
    if (StringRef(A->getValue()) != "lld")
      return Diagnose("non-lld linker selection for MMIX");
  }
  if (IsRelocatable) {
    if (Args.hasArg(options::OPT_rtlib_EQ, options::OPT_unwindlib_EQ))
      return Diagnose("runtime library selection for MMIX relocatable linking");
    return false;
  }
  if (IsHosted) {
    if (const Arg *A = Args.getLastArg(options::OPT_rtlib_EQ)) {
      Args.claimAllArgs(options::OPT_rtlib_EQ);
      if (StringRef(A->getValue()) != "compiler-rt")
        return Diagnose("non-compiler-rt runtime selection for MMIX");
    }
    if (const Arg *A = Args.getLastArg(options::OPT_unwindlib_EQ)) {
      Args.claimAllArgs(options::OPT_unwindlib_EQ);
      if (StringRef(A->getValue()) != "none" &&
          StringRef(A->getValue()) != "libunwind")
        return Diagnose("unwind library selection for MMIX");
    }
    return false;
  }
  if (Args.hasArg(options::OPT_rtlib_EQ, options::OPT_unwindlib_EQ))
    return Diagnose("runtime library selection for MMIX freestanding linking");
  if (!Args.hasArg(options::OPT_ffreestanding))
    return Diagnose("implicit hosted linking for MMIX");
  if (!Args.hasArg(options::OPT_nostdlib) ||
      !Args.hasArg(options::OPT_nostartfiles) ||
      !Args.hasArg(options::OPT_nodefaultlibs))
    return Diagnose("implicit runtime files for MMIX freestanding linking");

  return false;
}

// The two bare-metal C libraries use different sysroot layouts and supply
// their own startup objects and QEMU service archives.
struct HostedLinkInputs {
  SmallString<128> LibraryPath;
  std::string DefaultLinkerScript;
  SmallVector<std::string, 3> StartFiles;
  std::string TerminationFile;
  std::string LibC;
  std::string ServiceLibrary;
};

static std::string libraryFile(StringRef Directory, StringRef Name) {
  SmallString<128> Path(Directory);
  llvm::sys::path::append(Path, Name);
  return std::string(Path);
}

// An explicit -lm may already be satisfied by a user search directory.
static bool needsSysrootLibM(const ToolChain &TC, const ArgList &Args) {
  if (!llvm::is_contained(Args.getAllArgValues(options::OPT_l), "m"))
    return false;
  for (StringRef SearchPath : Args.getAllArgValues(options::OPT_L))
    if (isRegularFile(TC, libraryFile(SearchPath, "libm.a")))
      return false;
  return true;
}

static bool collectHostedInputs(const ToolChain &TC, const ArgList &Args,
                                bool Newlib, bool AddDefaultLibraries,
                                HostedLinkInputs &Inputs) {
  const bool AddScript = !Args.hasArg(options::OPT_T_Group);
  const bool AddStartFiles =
      !Args.hasArg(options::OPT_nostdlib, options::OPT_nostartfiles);
  const bool AddLibM = needsSysrootLibM(TC, Args);

  // LLVM libc allows a fully manual link without an installed library tree.
  if (!Newlib && !AddScript && !AddStartFiles && !AddDefaultLibraries &&
      !AddLibM)
    return true;
  if (!Newlib && !mmix::requireDirectory(TC, Inputs.LibraryPath))
    return false;

  bool Valid = true;
  auto Required = [&](StringRef Name) {
    std::string Path = libraryFile(Inputs.LibraryPath, Name);
    Valid &= mmix::requireFile(TC, Path);
    return Path;
  };
  if (AddScript)
    Inputs.DefaultLinkerScript = Required("mmix-qemu.ld");
  if (AddStartFiles) {
    Inputs.StartFiles.push_back(Required(Newlib ? "crt0.o" : "crt1.o"));
    if (Newlib) {
      Inputs.StartFiles.push_back(Required("trip-vectors.o"));
      std::string CRTI = libraryFile(Inputs.LibraryPath, "crti.o");
      if (TC.getVFS().exists(CRTI))
        Inputs.StartFiles.push_back(std::move(CRTI));
      std::string CRTN = libraryFile(Inputs.LibraryPath, "crtn.o");
      if (TC.getVFS().exists(CRTN))
        Inputs.TerminationFile = std::move(CRTN);
    }
  }
  if (AddDefaultLibraries) {
    // Preserve the diagnostic order for incomplete installations.
    if (Newlib)
      Inputs.ServiceLibrary = Required("libgloss.a");
    Inputs.LibC = Required("libc.a");
    if (!Newlib)
      Inputs.ServiceLibrary = Required("libmmixplatform.a");
  }
  if (AddLibM)
    Required("libm.a");
  return Valid;
}

class StaticLinker final : public Tool {
public:
  StaticLinker(const ToolChain &TC)
      : Tool("MMIX::StaticLinker", "MMIX static linker", TC) {}

  bool hasIntegratedCPP() const override { return false; }
  bool isLinkJob() const override { return true; }

  void ConstructJob(Compilation &C, const JobAction &JA,
                    const InputInfo &Output, const InputInfoList &Inputs,
                    const ArgList &Args, const char *) const override {
    const ToolChain &TC = getToolChain();
    if (diagnoseUnsupportedLinkMode(C, TC, Args))
      return;

    const Driver &D = TC.getDriver();
    const bool IsRelocatable = Args.hasArg(options::OPT_r);
    const bool IsHosted = !IsRelocatable && !D.SysRoot.empty();
    const bool AddDefaultLibraries =
        IsHosted &&
        !Args.hasArg(options::OPT_nostdlib, options::OPT_nodefaultlibs);
    const bool AddCXXRuntime =
        AddDefaultLibraries && TC.ShouldLinkCXXStdlib(Args);
    ToolChain::CStdlibType CStdlib = TC.GetCStdlibType(Args);

    if (IsHosted && !isDirectory(TC, D.SysRoot)) {
      D.Diag(diag::err_missing_sysroot) << D.SysRoot;
      return;
    }

    HostedLinkInputs Hosted;
    std::string CXXStdlib;
    std::string CXXRuntime;
    std::string CRTBegin;
    std::string CRTEnd;
    std::string UnwindRuntime;
    std::string Builtins;
    std::string Atomic;
    std::string StackProtector;
    bool InputsValid = true;

    if (IsHosted) {
      const bool Newlib = CStdlib == ToolChain::CST_Newlib;
      Hosted.LibraryPath = D.SysRoot;
      if (Newlib) {
        llvm::sys::path::append(Hosted.LibraryPath, "usr", "lib", "mmix");
        if (!mmix::requireDirectory(TC, Hosted.LibraryPath))
          return;
      } else {
        llvm::sys::path::append(Hosted.LibraryPath, "lib",
                                "mmix-unknown-unknown");
      }
      InputsValid =
          collectHostedInputs(TC, Args, Newlib, AddDefaultLibraries, Hosted);

      if (AddDefaultLibraries) {
        if (AddCXXRuntime) {
          auto GetArchive = [&](StringRef Name) {
            SmallString<128> Path(TC.getCompilerRTPath());
            llvm::sys::path::append(Path, Name);
            InputsValid &= mmix::requireFile(TC, Path);
            return std::string(Path);
          };
          CXXStdlib = GetArchive("libc++.a");
          CXXRuntime = GetArchive("libc++abi.a");
          if (Args.getLastArgValue(options::OPT_unwindlib_EQ) != "none")
            UnwindRuntime = GetArchive("libunwind.a");
          // CRT lifecycle follows C++ default-runtime and startup suppression.
          if (!Args.hasArg(options::OPT_nostartfiles)) {
            CRTBegin = TC.getCompilerRT(Args, "crtbegin", ToolChain::FT_Object);
            CRTEnd = TC.getCompilerRT(Args, "crtend", ToolChain::FT_Object);
            InputsValid &= isRegularFile(TC, CRTBegin);
            InputsValid &= isRegularFile(TC, CRTEnd);
          }
        }
        Builtins = TC.getCompilerRT(Args, "builtins", ToolChain::FT_Static);
        Atomic = TC.getCompilerRT(Args, "atomic", ToolChain::FT_Static);
        StackProtector =
            TC.getCompilerRT(Args, "stack_protector", ToolChain::FT_Static);
        InputsValid &= isRegularFile(TC, Builtins);
        InputsValid &= isRegularFile(TC, Atomic);
        InputsValid &= isRegularFile(TC, StackProtector);
      }
    }

    if (!InputsValid)
      return;

    ArgStringList CmdArgs;
    CmdArgs.push_back("-m");
    CmdArgs.push_back("elf64mmix");
    if (IsRelocatable) {
      Args.claimAllArgs(options::OPT_r);
      CmdArgs.push_back("-r");
    } else {
      CmdArgs.push_back("-static");
    }
    Args.addAllArgs(CmdArgs, {options::OPT_L, options::OPT_s, options::OPT_t,
                              options::OPT_u_Group});
    if (IsHosted)
      CmdArgs.push_back(
          Args.MakeArgString(llvm::Twine("-L") + Hosted.LibraryPath));
    if (!Hosted.DefaultLinkerScript.empty()) {
      CmdArgs.push_back("-T");
      CmdArgs.push_back(Args.MakeArgString(Hosted.DefaultLinkerScript));
    } else {
      Args.addAllArgs(CmdArgs, {options::OPT_T_Group});
    }
    for (const std::string &StartFile : Hosted.StartFiles)
      CmdArgs.push_back(Args.MakeArgString(StartFile));
    if (!CRTBegin.empty())
      CmdArgs.push_back(Args.MakeArgString(CRTBegin));
    if (auto LTO = TC.getLTOMode(Args); LTO != LTOK_None)
      tools::addLTOOptions(TC, Args, CmdArgs, Output, Inputs,
                           LTO == LTOK_Thin);
    tools::AddLinkerInputs(TC, Inputs, Args, CmdArgs, JA);
    if (AddDefaultLibraries) {
      CmdArgs.push_back("--start-group");
      if (AddCXXRuntime) {
        CmdArgs.push_back(Args.MakeArgString(CXXStdlib));
        CmdArgs.push_back(Args.MakeArgString(CXXRuntime));
      }
      if (!UnwindRuntime.empty())
        CmdArgs.push_back(Args.MakeArgString(UnwindRuntime));
      CmdArgs.push_back(Args.MakeArgString(Hosted.LibC));
      CmdArgs.push_back(Args.MakeArgString(Hosted.ServiceLibrary));
      CmdArgs.push_back(Args.MakeArgString(Builtins));
      CmdArgs.push_back(Args.MakeArgString(Atomic));
      CmdArgs.push_back(Args.MakeArgString(StackProtector));
      CmdArgs.push_back("--end-group");
    }
    if (!CRTEnd.empty())
      CmdArgs.push_back(Args.MakeArgString(CRTEnd));
    if (!Hosted.TerminationFile.empty())
      CmdArgs.push_back(Args.MakeArgString(Hosted.TerminationFile));
    CmdArgs.push_back("-o");
    CmdArgs.push_back(Output.getFilename());

    const char *Exec = getMMIXLinker(TC, Args);
    if (!Exec)
      return;
    C.addCommand(std::make_unique<Command>(
        JA, *this, ResponseFileSupport::AtFileCurCP(), Exec, CmdArgs, Inputs,
        Output));
  }
};

} // namespace

llvm::ExceptionHandling
MMIXToolChainBase::GetExceptionModel(const ArgList &) const {
  return llvm::ExceptionHandling::DwarfCFI;
}

MMIXToolChainBase::MMIXToolChainBase(const Driver &D,
                                     const llvm::Triple &Triple,
                                     const ArgList &Args)
    : ToolChain(D, Triple, Args) {
  getProgramPaths().push_back(D.Dir);
}

MMIXToolChain::MMIXToolChain(const Driver &D, const llvm::Triple &Triple,
                             const ArgList &Args)
    : MMIXToolChainBase(D, Triple, Args) {
  (void)GetCStdlibType(Args);
  if (const Arg *A = Args.getLastArg(options::OPT_stdlib_EQ)) {
    StringRef Name = A->getValue();
    if (Name == "libstdc++")
      getDriver().Diag(diag::err_drv_unsupported_opt_for_target)
          << A->getAsString(Args) << getTripleString();
    else if (Name != "libc++" && Name != "platform")
      getDriver().Diag(diag::err_drv_invalid_stdlib_name)
          << A->getAsString(Args);
  }
}

ToolChain::RuntimeLibType
MMIXToolChain::GetRuntimeLibType(const ArgList &Args) const {
  if (const Arg *A = Args.getLastArg(options::OPT_rtlib_EQ)) {
    if (StringRef(A->getValue()) != "compiler-rt")
      getDriver().Diag(diag::err_drv_clang_unsupported)
          << "non-compiler-rt runtime selection for MMIX";
  }
  return ToolChain::RLT_CompilerRT;
}

ToolChain::CStdlibType
MMIXToolChain::GetCStdlibType(const ArgList &Args) const {
  const Arg *A = Args.getLastArg(options::OPT_cstdlib_EQ);
  if (!A)
    return ToolChain::CST_LLVMLibC;

  CStdlibType Type = ToolChain::GetCStdlibType(Args);
  if (Type == ToolChain::CST_Newlib || Type == ToolChain::CST_LLVMLibC)
    return Type;

  StringRef Name = A->getValue();
  bool IsKnownUnsupported = Type == ToolChain::CST_Picolibc ||
                            (Type == ToolChain::CST_System && Name == "system");
  if (IsKnownUnsupported && !DiagnosedUnsupportedCStdlib) {
    getDriver().Diag(diag::err_drv_unsupported_opt_for_target)
        << A->getAsString(Args) << getTripleString();
    DiagnosedUnsupportedCStdlib = true;
  }

  // Keep later target-private policy dispatch on a supported provider.
  return ToolChain::CST_LLVMLibC;
}

std::string
MMIXToolChain::ComputeEffectiveClangTriple(const ArgList &Args, BoundArch BA,
                                           types::ID InputType) const {
  StringRef RequestedTriple = getDriver().getTargetTriple();
  if (const Arg *A = Args.getLastArg(options::OPT_target))
    RequestedTriple = A->getValue();
  if (RequestedTriple == "mmix-unknown-elf")
    return "mmix-unknown-unknown";
  return ComputeLLVMTriple(Args, BA, InputType);
}

std::string MMIXToolChainBase::getCompilerRTPath() const {
  SmallString<128> Path(getDriver().ResourceDir);
  llvm::sys::path::append(Path, "lib",
                          getTriple().isOSLinux() ? "mmix-unknown-linux"
                                                  : "mmix-unknown-unknown");
  return std::string(Path);
}

std::string MMIXToolChain::getCompilerRT(const ArgList &Args,
                                         StringRef Component, FileType Type,
                                         bool IsFortran) const {
  if ((Type != ToolChain::FT_Static && Type != ToolChain::FT_Object) || IsFortran)
    return ToolChain::getCompilerRT(Args, Component, Type, IsFortran);

  return MMIXToolChainBase::getCompilerRT(Args, Component, Type, IsFortran);
}

std::string MMIXToolChainBase::getCompilerRT(const ArgList &Args,
                                             StringRef Component, FileType Type,
                                             bool IsFortran) const {
  SmallString<128> Path(getCompilerRTPath());
  llvm::sys::path::append(
      Path, buildCompilerRTBasename(Args, Component, Type,
                                    /*AddArch=*/false, IsFortran));
  mmix::requireFile(*this, Path);
  return std::string(Path);
}

void MMIXToolChain::AddClangCXXStdlibIncludeArgs(const ArgList &DriverArgs,
                                               ArgStringList &CC1Args) const {
  if (DriverArgs.hasArg(options::OPT_nostdinc, options::OPT_nostdincxx,
                       options::OPT_nostdlibinc))
    return;
  SmallString<128> Path(getDriver().ResourceDir);
  llvm::sys::path::append(Path, "include", "mmix-unknown-unknown", "c++", "v1");
  // libc++ and its provider-specific __config_site are installed together.
  // Do not fall back to host or build-tree headers for an incomplete resource.
  addSystemInclude(DriverArgs, CC1Args, Path);
}

void MMIXToolChain::AddClangSystemIncludeArgs(const ArgList &DriverArgs,
                                              ArgStringList &CC1Args) const {
  // The driver owns the target's system include paths. In particular, an
  // absent sysroot must not enable the frontend's legacy host directories.
  CC1Args.push_back("-nostdsysteminc");
  const Driver &D = getDriver();
  if (D.SysRoot.empty() || DriverArgs.hasArg(options::OPT_nostdinc))
    return;

  if (!DriverArgs.hasArg(options::OPT_nostdlibinc)) {
    SmallString<128> UnwindInclude(D.ResourceDir);
    llvm::sys::path::append(UnwindInclude, "include", "mmix-unknown-unknown");
    addSystemInclude(DriverArgs, CC1Args, UnwindInclude);
  }
  if (!isDirectory(*this, D.SysRoot)) {
    D.Diag(diag::err_missing_sysroot) << D.SysRoot;
    return;
  }

  if (!DriverArgs.hasArg(options::OPT_nobuiltininc)) {
    SmallString<128> ResourceInclude(D.ResourceDir);
    llvm::sys::path::append(ResourceInclude, "include");
    addSystemInclude(DriverArgs, CC1Args, ResourceInclude);
  }

  if (DriverArgs.hasArg(options::OPT_nostdlibinc))
    return;
  SmallString<128> IncludePath(D.SysRoot);
  if (GetCStdlibType(DriverArgs) == CST_Newlib)
    llvm::sys::path::append(IncludePath, "usr", "include");
  else
    llvm::sys::path::append(IncludePath, "include", "mmix-unknown-unknown");
  if (mmix::requireDirectory(*this, IncludePath))
    addSystemInclude(DriverArgs, CC1Args, IncludePath);
}

void MMIXToolChain::addClangTargetOptions(const ArgList &DriverArgs,
                                          ArgStringList &, BoundArch,
                                          Action::OffloadKind) const {
  auto DiagnoseUnsupported = [&](const Arg *A) {
    getDriver().Diag(diag::err_drv_unsupported_opt_for_target)
        << A->getAsString(DriverArgs) << getTripleString();
  };

  if (const Arg *A = DriverArgs.getLastArg(
          options::OPT_mstack_protector_guard_symbol_EQ))
    DiagnoseUnsupported(A);

  if (const Arg *A =
          DriverArgs.getLastArg(options::OPT_fstack_clash_protection,
                                options::OPT_fno_stack_clash_protection);
      A && A->getOption().matches(options::OPT_fstack_clash_protection))
    DiagnoseUnsupported(A);

  if (const Arg *A = DriverArgs.getLastArg(options::OPT_fsplit_stack,
                                           options::OPT_fno_split_stack);
      A && A->getOption().matches(options::OPT_fsplit_stack))
    DiagnoseUnsupported(A);

  if (const Arg *A = DriverArgs.getLastArg(
          options::OPT_fprofile_instr_generate,
          options::OPT_fprofile_instr_generate_EQ,
          options::OPT_fprofile_generate, options::OPT_fprofile_generate_EQ,
          options::OPT_fcs_profile_generate,
          options::OPT_fcs_profile_generate_EQ, options::OPT_coverage,
          options::OPT_fprofile_arcs, options::OPT_ftest_coverage))
    DiagnoseUnsupported(A);

  if (const Arg *A = DriverArgs.getLastArg(
          options::OPT_funwind_tables, options::OPT_funwind_tables_EQ,
          options::OPT_fasynchronous_unwind_tables))
    DiagnoseUnsupported(A);

  if (const Arg *A = DriverArgs.getLastArg(
          options::OPT_gsplit_dwarf, options::OPT_gsplit_dwarf_EQ,
          options::OPT_gno_split_dwarf);
      A && !A->getOption().matches(options::OPT_gno_split_dwarf))
    DiagnoseUnsupported(A);
}

Tool *MMIXToolChainBase::buildAssembler() const {
  return new UnsupportedAssembler(*this);
}

Tool *MMIXToolChain::buildLinker() const {
  return new StaticLinker(*this);
}
