#!/usr/bin/env python3
"""Build an MMIX Linux cross-toolchain into a fresh installation prefix."""
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

SOURCE = Path(__file__).resolve().parents[3]
LINUX = "mmix-unknown-linux"
GENERIC = "mmix-unknown-unknown"


def run(*argv):
    print("+", shlex.join(map(str, argv)), flush=True)
    subprocess.run(argv, check=True)


def output(*argv):
    return subprocess.check_output(argv, text=True).strip()


class Build:
    def __init__(self, work, stage, jobs):
        self.work = work
        self.stage = stage
        self.jobs = str(jobs)
        self.host = work / "host"
        self.tools = stage / "bin"
        self.root = stage / "sysroots" / LINUX

    def configure(self, directory, project, *flags):
        run("cmake", "-G", "Ninja", "-S", SOURCE / project, "-B", directory,
            "-DCMAKE_BUILD_TYPE=Release", *flags)

    def build(self, directory, *targets):
        run("cmake", "--build", directory, "--parallel", self.jobs,
            *(("--target", *targets) if targets else ()))

    def install(self, directory, prefix, *components):
        for component in components:
            run("cmake", "--install", directory, "--prefix", prefix,
                "--component", component)

    def host_tools(self):
        self.configure(self.host, "llvm", "-DLLVM_ENABLE_PROJECTS=clang;lld;lldb",
                       "-DLLVM_TARGETS_TO_BUILD=MMIX", "-DLLVM_ENABLE_ASSERTIONS=ON",
                       "-DLLVM_INSTALL_UTILS=ON", "-DLLVM_PARALLEL_LINK_JOBS=1",
                       f"-DLLVM_DEFAULT_TARGET_TRIPLE={LINUX}",
                       f"-DCMAKE_INSTALL_PREFIX={self.stage}")
        self.build(self.host)
        run("cmake", "--install", self.host)

    def compilers(self, triple):
        flags = ["-DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY"]
        for language, tool in (("C", "clang"), ("CXX", "clang++"), ("ASM", "clang")):
            flags += [f"-DCMAKE_{language}_COMPILER={self.tools / tool}",
                      f"-DCMAKE_{language}_COMPILER_TARGET={triple}"]
        for name, tool in (("AR", "llvm-ar"), ("RANLIB", "llvm-ranlib"),
                           ("LINKER", "ld.lld"), ("NM", "llvm-nm")):
            flags.append(f"-DCMAKE_{name}={self.tools / tool}")
        return flags

    def builtins(self, directory, triple, resource):
        generic = triple == GENERIC
        options = ["-C", SOURCE / "compiler-rt/cmake/caches/MMIX.cmake"] if generic else [
            "-DCMAKE_SYSTEM_NAME=Generic", "-DCMAKE_C_FLAGS=-ffreestanding -ffp-contract=off -O2 -fPIC",
            "-DCMAKE_CXX_FLAGS=-ffreestanding -fPIC", "-DCOMPILER_RT_BAREMETAL_BUILD=ON",
            "-DLLVM_ENABLE_PER_TARGET_RUNTIME_DIR=ON", "-DCOMPILER_RT_DEFAULT_TARGET_ONLY=ON"]
        options += [f"-DCOMPILER_RT_BUILD_{key}=OFF" for key in (
            "SANITIZERS", "GWP_ASAN", "XRAY", "LIBFUZZER", "PROFILE", "MEMPROF", "CTX_PROFILE", "ORC")]
        self.configure(directory, "compiler-rt", *self.compilers(triple), *options,
                       f"-DLLVM_CONFIG_PATH={self.host}/bin/llvm-config",
                       "-DCOMPILER_RT_INCLUDE_TESTS=OFF")
        targets = ["builtins"]
        components = ["clang_rt.builtins-mmix"]
        if not generic:
            targets.append("mmix-crt")
            components += ["clang_rt.crtbegin-mmix", "clang_rt.crtend-mmix"]
        self.build(directory, *targets)
        self.install(directory, resource, *components)

    def runtime(self, name, cache, *options):
        directory = self.work / name
        self.configure(directory, "runtimes", *self.compilers(LINUX),
                       f"-DCMAKE_SYSROOT={self.root}", *options, "-C", SOURCE / cache)
        return directory

    def runtimes(self):
        resource = Path(output(self.tools / "clang", "-print-resource-dir"))
        resource.relative_to(self.stage)
        rt = self.work / "builtins-linux"
        self.builtins(self.work / "builtins-generic", GENERIC, resource)
        self.builtins(rt, LINUX, resource)
        builtins = rt / "lib" / LINUX / "libclang_rt.builtins.a"
        usr = self.root / "usr"
        sdk = "libc/cmake/caches/mmix-linux-sdk.cmake"
        headers = "-DLIBC_KERNEL_HEADERS=/usr/include"
        libc = self.runtime("static-libc", sdk, headers)
        self.build(libc, "mmix_libc_threaded")
        self.install(libc, usr, "libc-headers", "mmix-libc-threaded-runtime")

        caches = "libcxx/cmake/caches/"
        static_options = ["-DLLVM_ENABLE_PER_TARGET_RUNTIME_DIR=OFF",
                          "-DLIBUNWIND_MMIX_SIGNAL_CANCELLATION=ON",
                          "-DLIBCXX_MMIX_LINUX_INSTALL_RUNTIME=ON",
                          "-DLIBCXXABI_MMIX_LINUX_TLS_DESTRUCTORS=ON",
                          "-DLIBCXXABI_MMIX_LINUX_CANCELLATION_SAFE_GUARDS=ON"]
        for library in ("LIBCXX", "LIBCXXABI", "LIBUNWIND"):
            static_options += [f"-D{library}_INSTALL_HEADERS=ON", f"-D{library}_INSTALL_LIBRARY=ON",
                               f"-D{library}_INSTALL_LIBRARY_DIR=lib"]
        providers = f"-DLIBCXX_MMIX_LINUX_COMPILER_RT_BUILD={rt}"
        static = self.runtime("static-cxx", caches + "MMIXLinuxThreaded.cmake",
                              f"-DLIBCXX_MMIX_LINUX_LIBC_BUILD={libc}", providers, *static_options)
        self.build(static, "cxx_static", "cxxabi_static", "unwind_static", "cxx_experimental")
        self.install(static, usr, "cxx-headers", "cxxabi-headers", "unwind-headers",
                     "cxx", "cxxabi", "unwind")
        (usr / "lib/mmix-libc-profile").write_text("mmix-linux-static-pthread-cxx-v1\n")

        shared = self.runtime("shared-libc", sdk, headers, "-DLIBC_MMIX_BUILD_SHARED_LIBC=ON",
                              f"-DLIBC_MMIX_SHARED_BUILTINS={builtins}", "-DLIBC_BUILD_LOADER=ON")
        self.build(shared, "mmix_libc_shared", "mmix_dynamic_crt", "libc-loader")
        self.install(shared, usr, "mmix-dynamic-crt")
        shutil.copyfile(shared / "libc/lib/libresolv.so", usr / "lib/libresolv.so")
        self.install(shared, self.root, "libc-loader")
        full = self.runtime("shared-cxx", caches + "MMIXLinuxShared.cmake",
                            f"-DLIBCXX_MMIX_LINUX_BUILTINS={builtins}",
                            f"-DLIBCXX_MMIX_LINUX_SHARED_LIBC_BUILD={shared}",
                            "-DLIBUNWIND_MMIX_SIGNAL_CANCELLATION=ON")
        self.build(full, "cxx_shared", "cxxabi_shared", "unwind_shared")
        self.install(full, usr, "mmix-shared-cxx")
        # Resolve the intermediate libc's unwind imports against the full
        # providers just built from this checkout before publishing libc.
        resident = self.runtime("resident", caches + "MMIXLinuxResident.cmake",
                                f"-DLIBCXX_MMIX_LINUX_LIBC_BUILD={shared}", providers,
                                f"-DLIBCXX_MMIX_LINUX_SHARED_PROVIDER_DIR={usr}/lib")
        self.build(resident, "mmix_resident_runtime")
        self.install(resident, usr, "mmix-shared-libc")
        (self.tools / (LINUX + ".cfg")).write_text(
            f"--sysroot=<CFGDIR>/../sysroots/{LINUX}\n-pthread\n")
        (self.tools / (LINUX + "-unknown.cfg")).write_text(f"@{LINUX}.cfg\n")


def smoke(prefix, work):
    c = work / "consumer.c"
    c.write_text("#define _GNU_SOURCE\n#include <sys/syscall.h>\n"
                 "#include <linux/futex.h>\n#include <stdio.h>\n#include <link.h>\n"
                 "#ifndef SDK_STATIC\n"
                 "static int visit(struct dl_phdr_info *info, size_t size, void *data) {\n"
                 "  (void)info; (void)size; (void)data; return 0;\n}\n"
                 'int main(void) { return dl_iterate_phdr(visit, 0) || puts("mmix") < 0; }\n'
                 '#else\nint main(void) { return puts("mmix") < 0; }\n#endif\n')
    cxx = work / "consumer.cpp"
    cxx.write_text("#include <string>\nint main(int argc, char **argv) {"
                   "return std::string(argv[0]).size() == static_cast<unsigned>(argc); }\n")
    for compiler, source in (("clang", c), ("clang++", cxx)):
        for mode in ("-static", "-pie"):
            for optimization in ([], ["-flto=full"]):
                image = work / "consumer.elf"
                defines = ["-DSDK_STATIC"] if mode == "-static" else []
                run(prefix / "bin" / compiler, "-O2", mode, *optimization,
                    *defines, source, "-o", image)
                elf = output(prefix / "bin/llvm-readelf", "-hl", image)
                needed = json.loads(output(prefix / "bin/llvm-readobj",
                                           "--elf-output-style=JSON", "--needed-libs", image))
                libraries = needed[0]["NeededLibraries"]
                dynamic = mode == "-pie"
                if ("big endian" not in elf or "Knuth" not in elf or
                        ("/lib/ld-llvm-mmix.so.1" in elf) != dynamic or
                        (dynamic and "libc.so.1" not in libraries) or
                        (not dynamic and libraries)):
                    raise ValueError(f"unexpected ELF for {compiler} {mode}")
    run(prefix / "bin/lldb", "--version")
    generic = work / "generic.c"
    generic.write_text("typedef unsigned __int128 U;\nextern U __udivti3(U,U);\n"
                       "U entry(U n,U d) { return __udivti3(n,d); }\n")
    clang = prefix / "bin/clang"
    resource = Path(output(clang, "-print-resource-dir"))
    run(clang, "--target=" + GENERIC, "-ffreestanding", "-c", generic, "-o", work / "generic.o")
    run(prefix / "bin/ld.lld", "-m", "elf64mmix", "-e", "entry", work / "generic.o",
        resource / "lib" / GENERIC / "libclang_rt.builtins.a", "-o", work / "generic.elf")


def header_hashes(directory):
    return {str(p.relative_to(directory)): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in sorted(directory.rglob("*.h"))}


def write_manifest(build, linux, uapi):
    include = build.root / "usr/include"
    linux_paths = {include / name for name in uapi}
    files = {}
    for root in (build.root, build.stage / "lib/clang"):
        for path in sorted(root.rglob("*")):
            if path.is_symlink():
                record = {"link": os.readlink(path)}
            elif path.is_file():
                with path.open("rb") as stream:
                    digest = hashlib.sha256()
                    for block in iter(lambda: stream.read(1024 * 1024), b""):
                        digest.update(block)
                record = {"sha256": digest.hexdigest()}
            else:
                continue
            record["mode"] = path.lstat().st_mode & 0o7777
            if path in linux_paths:
                if record.get("sha256") != uapi[str(path.relative_to(include))]:
                    raise ValueError(f"Linux UAPI header changed: {path}")
                record["owner"] = "linux"
                linux_paths.remove(path)
            else:
                record["owner"] = "llvm"
            files[str(path.relative_to(build.stage))] = record
    if linux_paths:
        raise ValueError(f"missing UAPI header: {next(iter(linux_paths))}")
    metadata = build.stage / "share/mmix"
    metadata.mkdir(parents=True, exist_ok=True)
    revisions = {name: output("git", "-C", tree, "rev-parse", "HEAD")
                 for name, tree in (("llvm", SOURCE), ("linux", linux))}
    (metadata / "linux-sdk.json").write_text(json.dumps(
        {"revisions": revisions, "target_files": files}, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("linux-source", "build-dir", "prefix"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("-j", "--jobs", type=int, default=4)
    args = parser.parse_args()
    work, linux, prefix = (p.resolve() for p in (args.build_dir, args.linux_source, args.prefix))
    if not (linux / "arch/mmix").is_dir() or args.jobs < 1:
        parser.error("supply an MMIX Linux checkout and a positive job count")
    if prefix.exists() or work == prefix or prefix in work.parents or work in prefix.parents:
        parser.error("use a fresh installation prefix separate from the build directory")
    for key in ("CPATH", "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "COMPILER_PATH"):
        os.environ.pop(key, None)
    work.mkdir(parents=True, exist_ok=True)
    if any(work.iterdir()):
        parser.error("use an empty build directory")
    prefix.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=prefix.parent, prefix=".mmix-sdk-") as temp:
        stage = Path(temp) / "stage"
        b = Build(work, stage, args.jobs)
        b.host_tools()
        run("make", "-C", linux, f"O={work}/kernel", "ARCH=mmix",
            f"INSTALL_HDR_PATH={b.root}/usr", "headers_install")
        include = b.root / "usr/include"
        uapi = header_hashes(include)
        b.runtimes()
        write_manifest(b, linux, uapi)
        smoke(stage, work)
        moved = stage.with_name("relocated sdk")
        stage.rename(moved)
        smoke(moved, work)
        if prefix.exists():
            parser.error("installation prefix appeared during build")
        moved.rename(prefix)


if __name__ == "__main__":
    main()
