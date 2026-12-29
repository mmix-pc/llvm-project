# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Shared build and staged installation operations for MMIX Linux tools."""
import shlex
import subprocess
import tempfile
from pathlib import Path
import linux_toolchain_state as state

def run(*argv):
    print("+", shlex.join(map(str, argv)), flush=True)
    subprocess.run(argv, check=True)


def output(*argv):
    return subprocess.check_output(argv, text=True).strip()


def hosted_builtin_options(sysroot):
    """Build the pthread-backed Linux providers after libc headers exist."""
    flags = ['-DCMAKE_SYSTEM_NAME=Linux', '-DCMAKE_SYSTEM_PROCESSOR=mmix',
             f'-DCMAKE_SYSROOT={sysroot}',
             '-DCMAKE_C_FLAGS=-ffreestanding -ffp-contract=off -O2 -fPIC',
             '-DCMAKE_CXX_FLAGS=-ffreestanding -fPIC',
             '-DLLVM_ENABLE_PER_TARGET_RUNTIME_DIR=ON', '-DCOMPILER_RT_DEFAULT_TARGET_ONLY=ON',
             '-DCOMPILER_RT_BUILD_BUILTINS=ON', '-DCOMPILER_RT_INCLUDE_TESTS=OFF',
             '-DCOMPILER_RT_BUILD_PROFILE=ON', '-DCOMPILER_RT_PROFILE_BAREMETAL=OFF',
             '-DCOMPILER_RT_BAREMETAL_BUILD=OFF', '-DCOMPILER_RT_MMIX_BUILD_HOSTED_BUILTINS=ON']
    for name in ('CRT', 'SANITIZERS', 'GWP_ASAN', 'XRAY', 'LIBFUZZER',
                 'PROFILE_ROCM', 'MEMPROF', 'CTX_PROFILE', 'ORC', 'STANDALONE_LIBATOMIC'):
        flags.append(f'-DCOMPILER_RT_BUILD_{name}=OFF')
    return flags


class BuildBase:
    def build(self, directory, *targets):
        log = directory / '.ninja_log'
        before = state.digest(log) if log.exists() else None
        run("cmake", "--build", directory, "--parallel", self.jobs,
            *(("--target", *targets) if targets else ()))
        if self.session:
            after = state.digest(log) if log.exists() else None
            self.session.changed[directory.name] = before != after
            self.session.events.append({'stage': directory.name, 'action': 'build',
                                        'work': before != after})

    def install(self, directory, prefix, *components, owner_stage=None):
        for component in components or (None,):
            if self.session is None:
                run("cmake", "--install", directory, "--prefix", prefix,
                    *(("--component", component) if component else ()))
                continue
            owner = (owner_stage or directory.name) + ':' + (component or 'all')
            # Install rules and header-only inputs can change without any
            # compiled object changing. Always reconcile the complete export.
            with tempfile.TemporaryDirectory(dir=self.work, prefix='install-') as temp:
                # DESTDIR stages the exact native install rules without changing
                # compiler/sysroot paths or touching the previous installation.
                run('cmake', '-E', 'env', 'DESTDIR=' + temp, 'cmake', '--install',
                    directory, '--prefix', prefix,
                    *(("--component", component) if component else ()))
                exported = Path(temp) / self.stage.relative_to('/')
                exported.mkdir(parents=True, exist_ok=True)
                self.session.install(owner, exported)

    def generated(self, owner, files):
        if self.session is None:
            for name, content in files.items():
                target = self.stage / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(content)
            return
        with tempfile.TemporaryDirectory(dir=self.work, prefix='generated-') as temp:
            root = Path(temp)
            for name, content in files.items():
                target = root / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(content)
            self.session.install(owner, root)
