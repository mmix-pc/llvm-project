#!/usr/bin/env python3
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Cross-build LLVM, Clang and LLD for an MMIX Linux root filesystem."""
import argparse
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import struct
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import linux_toolchain_state as state
from linux_toolchain_build import BuildBase, run, output

SOURCE = Path(__file__).resolve().parents[3]
TRIPLE = 'mmix-unknown-linux'
BUILTINS = 'lib/' + TRIPLE + '/libclang_rt.builtins.a'
PRODUCT = 'mmix-linux-native-tools'
MANIFEST = 'usr/share/mmix/linux-native-tools.json'
GENERATORS = ('llvm-tblgen', 'clang-tblgen', 'llvm-config')
TOOLS = ('clang', 'clang++', 'llc', 'opt', 'llvm-as', 'llvm-dis', 'llvm-link',
         'ld.lld', 'llvm-ar', 'llvm-ranlib', 'llvm-nm', 'llvm-objcopy',
         'llvm-objdump', 'llvm-readobj', 'llvm-size', 'llvm-strings',
         'llvm-cxxfilt', 'llvm-symbolizer', 'llvm-config')


def validate_paths(work, sdk, prefix):
    for path in (work, sdk, prefix):
        if path.is_symlink():
            raise ValueError('root path is a symlink: ' + str(path))
    for a, b in ((work, sdk), (work, prefix), (prefix, sdk)):
        if a == b or a in b.parents or b in a.parents:
            raise ValueError('overlapping SDK/build/package paths')
    for path in (work, prefix):
        if path == SOURCE or path in SOURCE.parents:
            raise ValueError('output contains the source checkout')


def sdk_inputs(sdk):
    root = sdk / 'sysroots' / TRIPLE
    for name in ('clang', 'clang++', 'ld.lld', 'llvm-ar', 'llvm-ranlib',
                 'llvm-nm', 'llvm-readobj', 'opt', 'llvm-as', 'llvm-link'):
        if not (sdk / 'bin' / name).is_file():
            raise ValueError('missing SDK executable: ' + name)
    if not (root / 'usr/include/stdio.h').is_file():
        raise ValueError('SDK has no MMIX Linux development sysroot')
    resource = Path(output(sdk / 'bin/clang', '--no-default-config', '-print-resource-dir')).resolve()
    resource.relative_to(sdk)
    if not (resource / 'lib' / TRIPLE / 'libclang_rt.builtins.a').is_file():
        raise ValueError('SDK has no MMIX Linux compiler-rt builtins')
    symbols = output(sdk / 'bin/llvm-nm', '--defined-only', resource / BUILTINS)
    if not re.search(r'\b__emutls_get_address$', symbols, re.MULTILINE):
        raise ValueError('SDK builtins lack __emutls_get_address; update the SDK with '
                         'build-linux-toolchain.py before building native tools')
    provenance = (json.loads((sdk / state.MANIFEST).read_text()).get('provenance')
                  if (sdk / state.MANIFEST).is_file() else None)
    return {'sdk_provenance': provenance,
            'sdk_manifest': state.record(sdk / state.MANIFEST)
            if (sdk / state.MANIFEST).is_file() else None,
            'tools': {n: state.digest(sdk / 'bin' / n) for n in
                      ('clang', 'clang++', 'ld.lld', 'llvm-ar', 'llvm-ranlib',
                       'llvm-nm', 'llvm-readobj', 'opt', 'llvm-as', 'llvm-link')},
            'sysroot': state.inventory(root), 'resource': state.inventory(resource),
            'resource_path': str(resource)}


def mirror(source, target, files, old):
    """Keep input paths stable, but give changed bytes fresh dependency times."""
    if target.is_symlink():
        raise ValueError('input mirror root is a symlink: ' + str(target))
    # This is an exclusively owned input mirror. Include partial writes from
    # an interrupted first synchronization when reconciling removed inputs.
    for name in (old.keys() | state.inventory(target).keys()) - files.keys():
        path = state.safe_path(target, name)
        if path.exists() or path.is_symlink():
            path.unlink()
    for name in files:
        destination = state.safe_path(target, name)
        if state.copy_changed(source / name, destination) and not destination.is_symlink():
            os.utime(destination, None)


class NativeBuild(BuildBase):
    def __init__(self, work, sdk, session, jobs):
        self.work, self.sdk, self.session, self.jobs = work, sdk, session, str(jobs)
        self.stage = session.sdk
        self.root = work / 'inputs/sysroot'
        self.resource = work / 'inputs/resource'
        self.generators = work / 'generators'
        self.target = work / 'target'

    def configure(self, directory, flags, tools=None, providers=None, project='llvm'):
        common = [
                   '-DCMAKE_BUILD_TYPE=Release', '-DLLVM_TARGETS_TO_BUILD=MMIX',
                   '-DLLVM_ENABLE_ASSERTIONS=ON', '-DLLVM_APPEND_VC_REV=OFF',
                   '-DLLVM_PARALLEL_LINK_JOBS=1', '-DLLVM_INCLUDE_TESTS=OFF',
                   '-DLLVM_INCLUDE_BENCHMARKS=OFF', '-DLLVM_INCLUDE_EXAMPLES=OFF',
                   '-DLLVM_INCLUDE_DOCS=OFF'] if project == 'llvm' else ['-DCMAKE_BUILD_TYPE=Release']
        command = ['cmake', '-G', 'Ninja', '-S', SOURCE / project, '-B', directory,
                   *common, *flags]
        current, required = self.session.configure(directory, command, tools or {}, providers or {})
        if required:
            run(*command)
            self.session.data['configurations'][directory.name] = current
            self.session.save()
        else:
            print('configure unchanged:', directory.name, flush=True)

    def host_generators(self):
        self.configure(self.generators, [*self.session.host_flags(), '-DLLVM_ENABLE_PROJECTS=clang',
                       f'-DLLVM_DEFAULT_TARGET_TRIPLE={TRIPLE}'])
        self.build(self.generators, *GENERATORS)

    def prepare_inputs(self, inputs):
        old = self.session.data.get('sdk_inputs', {})
        mirror(self.sdk / 'sysroots' / TRIPLE, self.root, inputs['sysroot'], old.get('sysroot', {}))
        mirror(Path(inputs['resource_path']), self.resource, inputs['resource'],
               old.get('resource', {}))
        # Header changes must also re-run configuration feature/link probes.
        if old and old != inputs:
            cache = self.target / 'CMakeCache.txt'
            if cache.exists():
                cache.unlink()
        self.session.data['sdk_inputs'] = inputs
        self.session.save()

    def target_flags(self):
        tools = self.sdk / 'bin'
        flags = ['-DLLVM_ENABLE_PROJECTS=clang;lld', '-DCMAKE_SYSTEM_NAME=Linux',
                 '-DCMAKE_SYSTEM_PROCESSOR=mmix', '-DCMAKE_TRY_COMPILE_TARGET_TYPE=EXECUTABLE',
                 '-DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER',
                 '-DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY',
                 '-DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY',
                 '-DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY',
                 f'-DCMAKE_SYSROOT={self.root}', '-DCMAKE_INSTALL_PREFIX=/usr',
                 '-DCMAKE_INSTALL_LIBDIR=lib', '-DCMAKE_SKIP_RPATH=ON',
                 '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON',
                 f'-DLLVM_HOST_TRIPLE={TRIPLE}', f'-DLLVM_DEFAULT_TARGET_TRIPLE={TRIPLE}',
                 '-DLLVM_ENABLE_THREADS=ON', '-DLLVM_ENABLE_EH=ON', '-DLLVM_ENABLE_RTTI=ON',
                 '-DLLVM_INSTALL_UTILS=ON', '-DLLVM_TOOL_LLVM_EXEGESIS_BUILD=OFF',
                 '-DLLVM_BUILD_LLVM_DYLIB=OFF',
                 '-DLLVM_LINK_LLVM_DYLIB=OFF', '-DBUILD_SHARED_LIBS=OFF',
                 '-DCLANG_CONFIG_FILE_SYSTEM_DIR=/etc/clang',
                 '-DCLANG_DEFAULT_LINKER=lld', '-DCLANG_DEFAULT_RTLIB=compiler-rt',
                 '-DCLANG_DEFAULT_CXX_STDLIB=libc++', '-DCLANG_DEFAULT_UNWINDLIB=libunwind',
                 f'-DLLVM_NATIVE_TOOL_DIR={self.generators}/bin',
                 f'-DLLVM_TABLEGEN={self.generators}/bin/llvm-tblgen',
                 f'-DCLANG_TABLEGEN={self.generators}/bin/clang-tblgen',
                 f'-DLLVM_CONFIG_PATH={self.generators}/bin/llvm-config',
                 f'-DLLVM_NM={tools}/llvm-nm', f'-DLLVM_READOBJ={tools}/llvm-readobj']
        for name in ('ZLIB', 'ZSTD', 'LIBXML2', 'LIBEDIT', 'CURL', 'HTTPLIB',
                     'LIBPFM', 'Z3_SOLVER', 'FFI', 'BINDINGS', 'ICU', 'ICONV'):
            flags.append(f'-DLLVM_ENABLE_{name}=OFF')
        for language, compiler in (('C', 'clang'), ('CXX', 'clang++'), ('ASM', 'clang')):
            flags += [f'-DCMAKE_{language}_COMPILER={tools / compiler}',
                      f'-DCMAKE_{language}_COMPILER_ARG1=--no-default-config',
                      f'-DCMAKE_{language}_COMPILER_TARGET={TRIPLE}',
                      f'-DCMAKE_{language}_FLAGS=-resource-dir={self.resource} -pthread']
        for key, name in (('AR', 'llvm-ar'), ('RANLIB', 'llvm-ranlib'),
                          ('LINKER', 'ld.lld'), ('NM', 'llvm-nm')):
            flags.append(f'-DCMAKE_{key}={tools / name}')
        for key, name in (('CLANG', 'clang'), ('OPT', 'opt'),
                          ('LLVM_AS', 'llvm-as'), ('LLVM_LINK', 'llvm-link')):
            flags.append(f'-D{key}={tools / name}')
        return flags

    def target_tools(self, inputs):
        tools = {key: inputs['tools'][name] for key, name in
                 (('compiler', 'clang'), ('linker', 'ld.lld'), ('archiver', 'llvm-ar'),
                  ('ranlib', 'llvm-ranlib'))}
        tools.update({name: state.digest(self.generators / 'bin' / name) for name in GENERATORS})
        providers = {name: value for name, value in inputs['sysroot'].items()
                     if name.startswith(('usr/lib/', 'lib/'))}
        providers.update({'resource/' + n: v for n, v in inputs['resource'].items()
                          if n.startswith('lib/')})
        self.configure(self.target, self.target_flags(), tools, providers)
        self.build(self.target)
        # Native CMake install destinations are /usr, staged into a rootfs tree.
        with tempfile.TemporaryDirectory(dir=self.work, prefix='install-') as temp:
            run('cmake', '-E', 'env', 'DESTDIR=' + temp, 'cmake', '--install', self.target)
            self.session.install('target', Path(temp))
        # Clang's resource headers come from this checkout; runtime objects
        # (including hosted builtins) come from the selected SDK. libc/C++ and Linux UAPI remain rootfs providers.
        version = Path(inputs['resource_path']).name
        installed = self.stage / 'usr/lib/clang' / version / 'include'
        if not installed.is_dir():
            raise ValueError('SDK and target Clang resource versions differ; refresh the SDK')
        with tempfile.TemporaryDirectory(dir=self.work, prefix='resource-') as temp:
            root = Path(temp)
            dest = root / 'usr/lib/clang' / version / 'lib' / TRIPLE
            shutil.copytree(self.resource / 'lib' / TRIPLE, dest, symlinks=True)
            self.session.install('compiler-rt', root)
        self.generated('driver-config', {
            f'etc/clang/{TRIPLE}.cfg': b'--sysroot=/\n-pthread\n',
            f'etc/clang/{TRIPLE}-unknown.cfg': f'@{TRIPLE}.cfg\n'.encode()})


def elf_interpreter(path):
    """Check an ELF64 MMIX image and return its PT_INTERP, if present."""
    with path.open('rb') as f:
        header = f.read(64)
        if header[:4] != b'\x7fELF':
            return False, None
        if (len(header) != 64 or header[4:6] != b'\x02\x02' or
                int.from_bytes(header[18:20], 'big') != 80):
            raise ValueError('non-MMIX ELF in native package: ' + str(path))
        offset = struct.unpack_from('>Q', header, 32)[0]
        size, count = struct.unpack_from('>HH', header, 54)
        interpreter = None
        for i in range(count):
            f.seek(offset + size * i)
            ph = f.read(56)
            if size != 56 or len(ph) != 56:
                raise ValueError('invalid ELF program header: ' + str(path))
            if struct.unpack_from('>I', ph)[0] == 3:
                location = struct.unpack_from('>Q', ph, 8)[0]
                length = struct.unpack_from('>Q', ph, 32)[0]
                if length > 4096:
                    raise ValueError('invalid ELF interpreter size: ' + str(path))
                f.seek(location)
                interpreter = f.read(length)
                if interpreter != b'/lib/ld-llvm-mmix.so.1\0':
                    raise ValueError('unexpected ELF interpreter: ' + str(path))
        return True, interpreter


def inspect_package(prefix, sdk):
    required = {prefix / 'usr/bin' / name for name in TOOLS}
    for path in required:
        if not path.is_file():
            raise ValueError('missing native tool: ' + path.name)
        is_elf, interpreter = elf_interpreter(path)
        if not is_elf or interpreter is None:
            raise ValueError('expected a dynamically linked MMIX tool: ' + path.name)
    images = []
    for path in prefix.rglob('*'):
        if path.is_file() and not path.is_symlink():
            is_elf, _ = elf_interpreter(path)
            if is_elf:
                images.append(path)
    needed = json.loads(output(sdk / 'bin/llvm-readobj', '--elf-output-style=JSON',
                               '--needed-libs', *images))
    for item in needed:
        for library in item['NeededLibraries']:
            if Path(library).name != library or not any((root / library).is_file() for root in
                    (prefix / 'usr/lib', sdk / 'sysroots' / TRIPLE / 'usr/lib',
                     sdk / 'sysroots' / TRIPLE / 'lib')):
                raise ValueError('unresolved target runtime dependency: ' + library)
    report = output(sdk / 'bin/llvm-readobj', '--file-headers', '--program-headers',
                    '--dynamic-table', *images)
    if re.search(r'\b(?:RPATH|RUNPATH)\b', report):
        raise ValueError('native package contains an embedded runtime search path')
    return report


def plan(work, sdk, prefix, mode, replace):
    validate_paths(work, sdk, prefix)
    if mode == 'full' and work.exists() and any(work.iterdir()):
        raise ValueError('full mode requires an empty build directory')
    if mode == 'incremental':
        compilers = state.State(work, SOURCE, sdk, mode, product=PRODUCT).compilers
    else:
        compilers = state.host_compilers()
    if prefix.exists():
        if not replace:
            raise ValueError('prefix exists; use --replace-managed or a new prefix')
        state.read_install(prefix, MANIFEST)
    if not (sdk / 'sysroots' / TRIPLE / 'usr/include/stdio.h').is_file():
        raise ValueError('missing SDK sysroot')
    return {'mode': mode, 'source': str(SOURCE), 'sdk': str(sdk),
            'host_compilers': compilers,
            'projects': ['llvm', 'clang', 'lld'], 'required_tools': TOOLS,
            'excluded_tools': {'llvm-exegesis': 'no MMIX measurement backend'},
            'stages': ['host-generators', 'sdk-inputs', 'target-tools', 'package'],
            'publication': 'replace-managed' if prefix.exists() else 'create',
            'validation': 'host ELF inspection; guest execution is a separate gate'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('sdk', 'build-dir', 'prefix'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--mode', choices=('full', 'incremental'), default='full')
    parser.add_argument('--plan', action='store_true')
    parser.add_argument('--replace-managed', action='store_true')
    parser.add_argument('--discard-previous', action='store_true')
    parser.add_argument('--recover-publication', action='store_true')
    parser.add_argument('-j', '--jobs', type=int, default=4)
    args = parser.parse_args()
    try:
        for p in (args.sdk, args.build_dir, args.prefix):
            if p.is_symlink():
                raise ValueError('root path is a symlink: ' + str(p))
        work, sdk, prefix = args.build_dir.resolve(), args.sdk.resolve(), args.prefix.resolve()
        if not 1 <= args.jobs <= 4:
            raise ValueError('use one to four build workers')
        validate_paths(work, sdk, prefix)
        if args.recover_publication:
            if args.plan or args.discard_previous:
                raise ValueError('recovery uses the recorded policy; cannot combine with plan/discard')
            print(json.dumps(state.recover_publication(prefix, MANIFEST), indent=2))
            return
        for key in ('CPATH', 'C_INCLUDE_PATH', 'CPLUS_INCLUDE_PATH', 'LIBRARY_PATH',
                    'COMPILER_PATH', 'CFLAGS', 'CXXFLAGS', 'LDFLAGS', 'SDKROOT',
                    'CMAKE_PREFIX_PATH', 'PKG_CONFIG_PATH'):
            os.environ.pop(key, None)
        proposed = plan(work, sdk, prefix, args.mode, args.replace_managed)
        proposed['previous_installation'] = 'discard' if args.discard_previous else 'retain'
        if args.plan:
            print(json.dumps(proposed, indent=2))
            return
        with state.lock(work.with_name('.' + work.name + '.lock')), \
                state.lock(sdk.with_name('.' + sdk.name + '.lock')):
            plan(work, sdk, prefix, args.mode, args.replace_managed)
            session = state.State(work, SOURCE, sdk, args.mode, product=PRODUCT)
            session.verify()
            initial = {'llvm': state.source_state(SOURCE), 'sdk': sdk_inputs(sdk)}
            session.data.update(status='building', inputs=initial)
            session.save()
            try:
                b = NativeBuild(work, sdk, session, args.jobs)
                b.host_generators()
                b.prepare_inputs(initial['sdk'])
                b.target_tools(initial['sdk'])
                def validate(candidate, directory):
                    if initial != {'llvm': state.source_state(SOURCE), 'sdk': sdk_inputs(sdk)}:
                        raise ValueError('source or SDK changed during build; rerun incremental mode')
                    report = inspect_package(candidate, sdk)
                    (work / 'elf-inspection.txt').write_text(report)
                result = state.publish(session.sdk, prefix, args.replace_managed, validate,
                                       work, {'product': PRODUCT, 'inputs': initial,
                                              'configurations': session.data['configurations'],
                                              'components': session.data['components']},
                                       args.discard_previous, manifest_path=MANIFEST)
                session.data.update(status='complete', last_publication=result, events=session.events)
                session.save()
            except BaseException:
                session.data.update(status='failed', events=session.events)
                session.save()
                raise
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
