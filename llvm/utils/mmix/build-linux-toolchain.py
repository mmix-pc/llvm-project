#!/usr/bin/env python3
"""Build or incrementally update a complete MMIX Linux cross-toolchain."""
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import linux_toolchain_state as state
from linux_toolchain_build import BuildBase, hosted_builtin_options, run, output

SOURCE = Path(__file__).resolve().parents[3]
LINUX = "mmix-unknown-linux"
GENERIC = "mmix-unknown-unknown"


class Build(BuildBase):
    def __init__(self, work, stage, jobs, session=None):
        self.session = session
        self.work = work
        self.stage = stage
        self.jobs = str(jobs)
        self.host = work / "host"
        self.tools = stage / "bin"
        self.root = stage / "sysroots" / LINUX

    def configure(self, directory, project, *flags):
        command = ["cmake", "-G", "Ninja", "-S", SOURCE / project, "-B", directory,
                   "-DCMAKE_BUILD_TYPE=Release", *flags]
        if self.session is None:
            run(*command)
            return
        tools, providers = {}, {}
        if directory == self.host:
            command.extend(self.session.host_flags())
        else:
            tools = {key: state.digest(self.tools / name) for key, name in
                     (("compiler", "clang"), ("linker", "ld.lld"),
                      ("archiver", "llvm-ar"), ("ranlib", "llvm-ranlib"))}
            # Explicit cross-build providers complement the build's depfiles.
            for parent in (self.root / 'usr/lib', self.work / 'builtins-linux/lib',
                           self.work / 'static-libc/libc/lib',
                           self.work / 'shared-libc/mmix-shared-libc'):
                for path in sorted(parent.glob('**/*')):
                    if path.is_file() and not path.is_symlink() and (
                            path.suffix in ('.a', '.o') or '.so' in path.name):
                        # Only earlier stages may invalidate a consumer.
                        if self.provider_input(directory.name, path):
                            providers[str(path)] = state.record(path)
            if directory.name == 'builtins-hosted':
                # Header changes can invalidate cached profile feature checks
                # even when the compiler and the sysroot path stay the same.
                for owner in ('linux-uapi', 'static-libc:libc-headers'):
                    headers = self.session.data['components'][owner]
                    providers[owner] = hashlib.sha256(
                        json.dumps(headers, sort_keys=True).encode()).hexdigest()
                command.append('-UCOMPILER_RT_TARGET_HAS_*')
        current, required = self.session.configure(directory, command, tools, providers)
        if required:
            run(*command)
            self.session.data['configurations'][directory.name] = current
            self.session.save()
        else:
            print('configure unchanged:', directory.name, flush=True)

    def provider_input(self, name, path):
        text = str(path)
        if name == 'builtins-hosted':
            return path == self.work / 'builtins-linux/lib' / LINUX / 'libclang_rt.builtins.a'
        if name.startswith('builtins') or name == 'static-libc':
            return False
        if name == 'static-cxx':
            return '/static-libc/' in text or '/builtins-linux/' in text
        if name == 'shared-libc':
            return '/builtins-linux/' in text
        if name == 'shared-cxx':
            return '/shared-libc/' in text or '/builtins-linux/' in text
        if name == 'resident':
            return ('/shared-libc/' in text or '/builtins-linux/' in text or
                    path.name.startswith(('libc++', 'libunwind')))
        return False

    def host_tools(self):
        self.configure(self.host, "llvm", "-DLLVM_ENABLE_PROJECTS=clang;lld;lldb",
                       "-DLLVM_TARGETS_TO_BUILD=MMIX", "-DLLVM_ENABLE_ASSERTIONS=ON",
                       "-DLLVM_INSTALL_UTILS=ON", "-DLLVM_PARALLEL_LINK_JOBS=1",
                       "-DLLVM_APPEND_VC_REV=OFF",
                       "-DCLANG_CONFIG_FILE_SYSTEM_DIR=../etc/clang",
                       f"-DLLVM_DEFAULT_TARGET_TRIPLE={LINUX}",
                       f"-DCMAKE_INSTALL_PREFIX={self.stage}")
        self.build(self.host)
        self.install(self.host, self.stage)

    def compilers(self, triple):
        flags = ["-DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY"]
        for language, tool in (("C", "clang"), ("CXX", "clang++"), ("ASM", "clang")):
            flags += [f"-DCMAKE_{language}_COMPILER={self.tools / tool}",
                      f"-DCMAKE_{language}_COMPILER_ARG1=--no-default-config",
                      f"-DCMAKE_{language}_COMPILER_TARGET={triple}"]
        for name, tool in (("AR", "llvm-ar"), ("RANLIB", "llvm-ranlib"),
                           ("LINKER", "ld.lld"), ("NM", "llvm-nm")):
            flags.append(f"-DCMAKE_{name}={self.tools / tool}")
        return flags

    def builtins(self, directory, triple, resource, hosted=False):
        generic = triple == GENERIC
        options = ["-C", SOURCE / "compiler-rt/cmake/caches/MMIX.cmake"] if generic else [
            "-DCMAKE_SYSTEM_NAME=Generic", "-DCMAKE_C_FLAGS=-ffreestanding -ffp-contract=off -O2 -fPIC",
            "-DCMAKE_CXX_FLAGS=-ffreestanding -fPIC", "-DCOMPILER_RT_BAREMETAL_BUILD=ON",
            "-DLLVM_ENABLE_PER_TARGET_RUNTIME_DIR=ON", "-DCOMPILER_RT_DEFAULT_TARGET_ONLY=ON"]
        if hosted:
            options = hosted_builtin_options(self.root)
        else:
            options += [f"-DCOMPILER_RT_BUILD_{key}=OFF" for key in (
                "SANITIZERS", "GWP_ASAN", "XRAY", "LIBFUZZER", "PROFILE", "MEMPROF", "CTX_PROFILE", "ORC")]
        self.configure(directory, "compiler-rt", *self.compilers(triple), *options,
                       f"-DLLVM_CONFIG_PATH={self.host}/bin/llvm-config",
                       "-DCOMPILER_RT_INCLUDE_TESTS=OFF")
        targets = ["builtins"]
        components = ["clang_rt.builtins-mmix"]
        if not generic and not hosted:
            targets.append("mmix-crt")
            components += ["clang_rt.crtbegin-mmix", "clang_rt.crtend-mmix"]
        if hosted:
            targets.append("profile")
        self.build(directory, *targets)
        if not generic and not hosted and self.session:
            archive = directory / 'lib' / LINUX / 'libclang_rt.builtins.a'
            identity = state.record(archive)
            # Keep the completed hosted archive in the development resource
            # directory when bootstrap bytes did not change. Reverting it on
            # every update would unnecessarily relink all runtime consumers.
            if (self.session.data.get('hosted_builtins_ready') and
                    self.session.data.get('bootstrap_builtins') == identity):
                components.remove('clang_rt.builtins-mmix')
            else:
                self.session.data['hosted_builtins_ready'] = False
            self.session.data['bootstrap_builtins'] = identity
            self.session.save()
        self.install(directory, resource, *components,
                     owner_stage='builtins-linux' if hosted else None)
        if hosted:
            self.install(directory, resource, "clang_rt.profile-mmix")
        if hosted and self.session:
            self.session.data['hosted_builtins_ready'] = True
            self.session.save()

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
        self.generated("profile", {f"sysroots/{LINUX}/usr/lib/mmix-libc-profile":
                                   b"mmix-linux-static-pthread-cxx-v1\n"})

        shared = self.runtime("shared-libc", sdk, headers, "-DLIBC_MMIX_BUILD_SHARED_LIBC=ON",
                              f"-DLIBC_MMIX_SHARED_BUILTINS={builtins}", "-DLIBC_BUILD_LOADER=ON")
        self.build(shared, "mmix_libc_shared", "mmix_dynamic_crt", "libc-loader")
        self.install(shared, usr, "mmix-dynamic-crt")
        self.generated("resolv-script", {f"sysroots/{LINUX}/usr/lib/libresolv.so":
                                         (shared / "libc/lib/libresolv.so").read_bytes()})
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
        self.builtins(self.work / "builtins-hosted", LINUX, resource, hosted=True)
        self.generated("driver-config", {
            f"etc/clang/{LINUX}.cfg": f"--sysroot=<CFGDIR>/../../sysroots/{LINUX}\n-pthread\n".encode(),
            f"etc/clang/{LINUX}-unknown.cfg": f"@{LINUX}.cfg\n".encode()})


def smoke_profile(prefix, work, resource):
    tools = prefix / "bin"
    run(tools / "llvm-profdata", "--version")
    archive = resource / "lib" / LINUX / "libclang_rt.profile.a"
    members = output(tools / "llvm-ar", "t", archive).splitlines()
    objects = json.loads(output(tools / "llvm-readobj", "--elf-output-style=JSON",
                                "--file-headers", archive))
    if (not members or len(objects) != len(members) or
            any(obj["FileSummary"]["Format"] != "elf64-mmix" or
                obj["ElfHeader"]["Ident"]["DataEncoding"]["Value"] != 2 for obj in objects)):
        raise ValueError("unexpected MMIX Linux profile archive")
    source = work / "profile.c"
    source.write_text("int main(void) { return 0; }\n")
    for mode, flag in (("-static", "-fprofile-instr-generate"), ("-pie", "-fprofile-generate")):
        image = work / "profile.elf"
        run(tools / "clang", "-O2", mode, flag, "-Wl,--gc-sections", source, "-o", image)
        symbols = output(tools / "llvm-nm", "--defined-only", image)
        for symbol in ("__llvm_profile_runtime", "__llvm_profile_initialize", "__llvm_profile_write_file"):
            if not any(line.endswith(" " + symbol) for line in symbols.splitlines()):
                raise ValueError(f"missing {symbol} in {mode} profile link")


def smoke(prefix, work):
    for driver in ("clang", "clang++"):
        for triple in (LINUX, LINUX + "-unknown"):
            command = [str(prefix / "bin" / driver), "--target=" + triple,
                       "-###", "-x", "c", "-c", "/dev/null"]
            trace = subprocess.check_output(command, stderr=subprocess.STDOUT, text=True)
            if str(prefix / "etc/clang") not in trace or "Configuration file:" not in trace:
                raise ValueError("Clang did not discover the SDK configuration")
            trace = subprocess.check_output(command + ["--no-default-config"],
                                            stderr=subprocess.STDOUT, text=True)
            if "Configuration file:" in trace:
                raise ValueError("Clang ignored --no-default-config")
    if not output(prefix / "bin/clang", "-print-target-triple").startswith(LINUX):
        raise ValueError("unexpected compiler default target")
    c = work / "consumer.c"
    c.write_text("static _Thread_local volatile int tls_value = 3;\n"
                 "#define _GNU_SOURCE\n#include <sys/syscall.h>\n"
                 "#include <linux/futex.h>\n#include <stdio.h>\n#include <link.h>\n"
                 "#ifndef SDK_STATIC\n"
                 "static int visit(struct dl_phdr_info *info, size_t size, void *data) {\n"
                 "  (void)info; (void)size; (void)data; return 0;\n}\n"
                 'int main(void) { return tls_value != 3 || dl_iterate_phdr(visit, 0) || puts("mmix") < 0; }\n'
                 '#else\nint main(void) { return tls_value != 3 || puts("mmix") < 0; }\n#endif\n')
    cxx = work / "consumer.cpp"
    cxx.write_text("#include <string>\nthread_local volatile int tls_value = 3;\nint main(int argc, char **argv) {"
                   "return tls_value != 3 || std::string(argv[0]).size() == static_cast<unsigned>(argc); }\n")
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
    emutls = work / "emutls.c"
    emutls.write_text("#include <stdint.h>\n"
                      "extern void *__emutls_get_address(void *);\n"
                      "struct control { uintptr_t size, align, index; void *value; };\n"
                      "static int initial = 7;\n"
                      "static struct control key = {sizeof(int), _Alignof(int), 0, &initial};\n"
                      "int main(void) { int *p = __emutls_get_address(&key); return *p != 7; }\n")
    for mode in ("-static", "-pie"):
        run(prefix / "bin/clang", "-O2", mode, emutls, "-o", work / "emutls.elf")
    run(prefix / "bin/lldb", "--version")
    generic = work / "generic.c"
    generic.write_text("typedef unsigned __int128 U;\nextern U __udivti3(U,U);\n"
                       "U entry(U n,U d) { return __udivti3(n,d); }\n")
    clang = prefix / "bin/clang"
    resource = Path(output(clang, "-print-resource-dir"))
    smoke_profile(prefix, work, resource)
    run(clang, "--target=" + GENERIC, "-ffreestanding", "-c", generic, "-o", work / "generic.o")
    run(prefix / "bin/ld.lld", "-m", "elf64mmix", "-e", "entry", work / "generic.o",
        resource / "lib" / GENERIC / "libclang_rt.builtins.a", "-o", work / "generic.elf")


def linux_headers(build, linux, identity):
    session = build.session
    if session and session.data.get('linux_headers') == identity and not session.recovering:
        return
    # The export build is private; fresh exported files remove deleted UAPI.
    generated = build.work / 'kernel/usr/include'
    if generated.exists():
        shutil.rmtree(generated)
    with tempfile.TemporaryDirectory(dir=build.work, prefix='uapi-') as temp:
        root = Path(temp)
        run('make', '-C', linux, f'O={build.work}/kernel', 'ARCH=mmix',
            f'INSTALL_HDR_PATH={root}/sysroots/{LINUX}/usr', 'headers_install')
        session.install('linux-uapi', root)
    session.data['linux_headers'] = identity
    session.save()


def validate_paths(work, linux, prefix):
    if not (linux / 'arch/mmix').is_dir():
        raise ValueError('supply an MMIX Linux checkout')
    if prefix.is_symlink():
        raise ValueError('the destination must not be a symlink')
    for a, b in ((work, prefix), (work, SOURCE), (work, linux),
                 (prefix, SOURCE), (prefix, linux)):
        # Caller-owned build directories under the LLVM checkout are allowed,
        # but neither source tree may be nested inside an output directory.
        if a == b or a in b.parents or (b in a.parents and b not in (SOURCE,)):
            raise ValueError('overlapping source/build/destination paths')


def plan(work, linux, prefix, mode, replace):
    validate_paths(work, linux, prefix)
    if mode == 'full':
        if work.exists() and any(work.iterdir()):
            raise ValueError('full mode requires an empty build directory')
        result = {'mode': mode, 'reason': 'cold build', 'stages': 'all',
                  'host_compilers': state.host_compilers()}
    else:
        session = state.State(work, SOURCE, linux, mode)
        stages = ['host', 'linux-uapi', 'builtins-generic', 'builtins-linux',
                  'static-libc', 'static-cxx', 'shared-libc', 'shared-cxx', 'resident', 'builtins-hosted']
        old_inputs = session.data.get('inputs', {})
        now = {'llvm': state.source_state(SOURCE), 'linux': state.source_state(linux)}
        tool_change = False
        clang = session.sdk / 'bin/clang'
        if clang.is_file():
            compiler = state.digest(clang)
            tool_change = any(c['tools'].get('compiler', compiler) != compiler
                              for c in session.data['configurations'].values())
        result = {'mode': mode, 'recovery': session.recovering,
                  'host_compilers': session.compilers,
                  'source_identity_changed': old_inputs != now,
                  'stages': [{'stage': name,
                              'configure': 'reuse matching flags; Ninja retains CMake regeneration',
                              'build': 'Ninja incremental' if name == 'host' or not tool_change
                                       else 'recreate target build for changed compiler',
                              'install': 'reconcile owned paths; preserve unchanged timestamps'}
                             for name in stages],
                  'validation': ['static/dynamic C/C++ O2 and LTO links',
                                 'Linux profile archive and instrumented links',
                                 'Generic resource isolation', 'default target',
                                 'LLDB startup', 'relocated candidate links'],
                  'reason': 'Ninja resolves source dependencies; actual tool/provider changes invalidate consumers'}
    if prefix.exists():
        if not replace:
            raise ValueError('prefix exists; use --replace-managed or a new prefix')
        state.read_install(prefix)
    result['publication'] = 'replace-managed' if prefix.exists() else 'create'
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("linux-source", "build-dir", "prefix"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument('--mode', choices=('full', 'incremental'), default='full')
    parser.add_argument('--plan', action='store_true')
    parser.add_argument('--replace-managed', action='store_true')
    parser.add_argument('--discard-previous', action='store_true',
                        help='delete the old SDK after a successful managed replacement')
    parser.add_argument('--recover-publication', action='store_true')
    parser.add_argument("-j", "--jobs", type=int, default=4)
    args = parser.parse_args()
    work, linux = args.build_dir.resolve(), args.linux_source.resolve()
    prefix = args.prefix.absolute()
    if args.prefix.is_symlink():
        parser.error('the destination must not be a symlink')
    prefix = prefix.resolve()
    if not 1 <= args.jobs <= 4:
        parser.error('use one to four build workers')
    for key in ("CPATH", "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "COMPILER_PATH"):
        os.environ.pop(key, None)
    try:
        if args.recover_publication:
            if args.discard_previous:
                raise ValueError('recovery uses the cleanup policy recorded during publication')
            if args.plan:
                raise ValueError('--plan cannot recover a publication')
            validate_paths(work, linux, prefix)
            print(json.dumps(state.recover_publication(prefix), indent=2))
            return
        proposed = plan(work, linux, prefix, args.mode, args.replace_managed)
        proposed['previous_installation'] = 'discard' if args.discard_previous else 'retain'
        if args.plan:
            print(json.dumps(proposed, indent=2))
            return
        # The lock is outside work so a full build can enforce an empty workdir.
        with state.lock(work.with_name('.' + work.name + '.lock')):
            plan(work, linux, prefix, args.mode, args.replace_managed)
            session = state.State(work, SOURCE, linux, args.mode)
            session.verify()
            initial = {'llvm': state.source_state(SOURCE), 'linux': state.source_state(linux)}
            session.data.update(status='building', inputs=initial)
            session.save()
            start = time.monotonic()
            try:
                b = Build(work, session.sdk, args.jobs, session)
                b.host_tools()
                linux_headers(b, linux, initial['linux'])
                b.runtimes()
                if initial != {'llvm': state.source_state(SOURCE), 'linux': state.source_state(linux)}:
                    raise ValueError('source changed during build; rerun incremental mode')
                provenance = {'inputs': initial, 'identity': session.identity,
                              'configurations': session.data['configurations'],
                              'component_inputs': session.data['component_inputs'],
                              'components': session.data['components']}
                def checked_smoke(candidate, directory):
                    smoke(candidate, directory)
                    if initial != {'llvm': state.source_state(SOURCE), 'linux': state.source_state(linux)}:
                        raise ValueError('source changed during validation')
                result = state.publish(session.sdk, prefix, args.replace_managed,
                                       checked_smoke, work, provenance,
                                       discard_previous=args.discard_previous)
                session.data.update(status='complete', last_publication=result,
                                    events=session.events, seconds=time.monotonic() - start)
                session.save()
            except BaseException:
                session.data.update(status='failed', events=session.events)
                session.save()
                raise
    except (ValueError, OSError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
