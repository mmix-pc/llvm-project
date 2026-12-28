#!/usr/bin/env python3
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Native-tool isolation and incremental builds using real host CMake/Ninja."""
import contextlib
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import linux_toolchain_state as S
spec = importlib.util.spec_from_file_location('native', ROOT / 'build-linux-native-tools.py')
N = importlib.util.module_from_spec(spec)
spec.loader.exec_module(N)


class NativeTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.source = self.root / 'source'
        self.work = self.root / 'work'
        self.sdk = self.root / 'sdk'
        self.prefix = self.root / 'package'
        self.write(self.sdk, 'sysroots/' + N.TRIPLE + '/usr/include/stdio.h', b'')
        self.session = S.State(self.work, self.source, self.sdk, 'full', product=N.PRODUCT)
        self.build = N.NativeBuild(self.work, self.sdk, self.session, 1)

    def write(self, root, name, data):
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return path

    def test_product_identity_cannot_reuse_sdk_state(self):
        self.session.save()
        with self.assertRaisesRegex(ValueError, 'identity'):
            S.State(self.work, self.source, self.sdk, 'incremental')
        S.State(self.work, self.source, self.sdk, 'incremental', product=N.PRODUCT)

    def test_native_manifest_and_recovery_are_separate(self):
        self.write(self.session.sdk, 'usr/bin/tool', b'old')
        publish = lambda replace=False: S.publish(self.session.sdk, self.prefix, replace,
                lambda *args: None, self.work, {}, True, manifest_path=N.MANIFEST)
        publish()
        with self.assertRaises(ValueError):
            S.read_install(self.prefix)
        S.read_install(self.prefix, N.MANIFEST)
        self.write(self.session.sdk, 'usr/bin/tool', b'new')
        exchange = S.exchange
        def stop(a, b):
            exchange(a, b)
            raise KeyboardInterrupt()
        with patch.object(S, 'exchange', stop), self.assertRaises(KeyboardInterrupt):
            publish(True)
        with self.assertRaisesRegex(ValueError, 'different product'):
            S.recover_publication(self.prefix)
        result = S.recover_publication(self.prefix, N.MANIFEST)
        self.assertTrue(result['previous_discarded'])
        self.assertEqual((self.prefix / 'usr/bin/tool').read_bytes(), b'new')

    def test_plan_does_not_write(self):
        with patch.object(N, 'SOURCE', self.source):
            before = S.inventory(self.root)
            result = N.plan(self.work, self.sdk, self.prefix, 'full', False)
            self.assertEqual(result['projects'], ['llvm', 'clang', 'lld'])
            self.assertEqual(before, S.inventory(self.root))
        for a, b, c in ((self.sdk / 'work', self.sdk, self.prefix),
                         (self.work, self.sdk, self.work / 'package'),
                         (self.work, self.sdk, self.sdk)):
            with self.assertRaises(ValueError):
                N.validate_paths(a, b, c)

    def test_owned_directory_symlinks_rejected(self):
        self.work.mkdir()
        (self.work / 'inputs').symlink_to(self.sdk)
        with self.assertRaisesRegex(ValueError, 'symlink'):
            S.State(self.work, self.source, self.sdk, 'full', product=N.PRODUCT)

    def test_mirror_preserves_timestamps_and_refreshes_changed_headers(self):
        source = self.root / 'headers'
        target = self.root / 'mirror'
        a = self.write(source, 'a.h', b'old')
        self.write(source, 'gone.h', b'gone')
        old = S.inventory(source)
        N.mirror(source, target, old, {})
        stamp = (target / 'a.h').stat().st_mtime_ns
        N.mirror(source, target, old, old)
        self.assertEqual(stamp, (target / 'a.h').stat().st_mtime_ns)
        a.write_bytes(b'new')
        os.utime(a, (1, 1))
        (source / 'gone.h').unlink()
        N.mirror(source, target, S.inventory(source), old)
        self.assertEqual((target / 'a.h').read_bytes(), b'new')
        self.assertGreater((target / 'a.h').stat().st_mtime_ns, 1000000000)
        self.assertFalse((target / 'gone.h').exists())
        self.write(target, 'interrupted.h', b'partial first sync')
        N.mirror(source, target, S.inventory(source), {})
        self.assertFalse((target / 'interrupted.h').exists())

    def test_generators_use_the_selected_host_pair(self):
        with patch.object(self.build, 'configure') as configure, patch.object(self.build, 'build'):
            self.build.host_generators()
        self.assertIn('-DCMAKE_C_COMPILER=' + self.session.compilers['CC'],
                      configure.call_args.args[1])
        self.assertIn('-DCMAKE_CXX_COMPILER=' + self.session.compilers['CXX'],
                      configure.call_args.args[1])

    def test_target_configuration_uses_host_generators_and_target_providers(self):
        flags = self.build.target_flags()
        self.assertIn('-DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY', flags)
        self.assertIn('-DCMAKE_TRY_COMPILE_TARGET_TYPE=EXECUTABLE', flags)
        self.assertIn('-DCLANG_CONFIG_FILE_SYSTEM_DIR=/etc/clang', flags)
        self.assertIn('-DLLVM_TABLEGEN=' + str(self.work / 'generators/bin/llvm-tblgen'), flags)
        self.assertIn('-DCMAKE_CXX_COMPILER=' + str(self.sdk / 'bin/clang++'), flags)
        self.assertFalse(any('EMULATOR' in f for f in flags))

    def test_driver_configuration_migration(self):
        self.work.mkdir()
        old = 'usr/bin/' + N.TRIPLE + '.cfg'
        new = 'etc/clang/' + N.TRIPLE + '.cfg'
        self.build.generated('driver-config', {old: b'old'})
        self.write(self.session.sdk, 'usr/bin/local.cfg', b'local')
        self.build.generated('driver-config', {new: b'new'})
        self.assertFalse((self.session.sdk / old).exists())
        self.assertEqual((self.session.sdk / new).read_bytes(), b'new')
        self.assertEqual((self.session.sdk / 'usr/bin/local.cfg').read_bytes(), b'local')
        self.session.verify()

    def test_compiler_and_provider_invalidation(self):
        target = self.work / 'target'
        marker = self.write(target, 'keep.o', b'object')
        self.write(target, 'CMakeCache.txt', b'cache')
        header = b'\x7fELF\x02\x02' + bytes(10) + b'\x00\x02'
        executable = self.write(target, 'tool', header)
        current, _ = self.session.configure(target, ['cmake'], {'compiler': 'a'}, {'lib': 'a'})
        self.session.data['configurations']['target'] = current
        self.session.configure(target, ['cmake'], {'compiler': 'a'}, {'lib': 'b'})
        self.assertTrue(marker.exists())
        self.assertFalse(executable.exists())
        self.session.configure(target, ['cmake'], {'compiler': 'b'}, {'lib': 'a'})
        self.assertFalse(marker.exists())

    def test_host_elf_rejected(self):
        for name in N.TOOLS:
            self.write(self.prefix, 'usr/bin/' + name,
                       b'\x7fELF\x02\x01' + bytes(12) + b'\x3e\x00')
        with self.assertRaisesRegex(ValueError, 'non-MMIX'):
            N.inspect_package(self.prefix, self.sdk)

    def image(self, interpreter=b'/lib/ld-llvm-mmix.so.1\0'):
        header = bytearray(64)
        header[:6] = b'\x7fELF\x02\x02'
        struct.pack_into('>HH', header, 16, 2, 80)
        struct.pack_into('>Q', header, 32, 64)
        struct.pack_into('>HH', header, 54, 56, 1)
        ph = bytearray(56)
        struct.pack_into('>I', ph, 0, 3)
        struct.pack_into('>Q', ph, 8, 120)
        struct.pack_into('>Q', ph, 32, len(interpreter))
        return header + ph + interpreter

    def test_interpreter_and_runtime_dependencies(self):
        for name in N.TOOLS:
            self.write(self.prefix, 'usr/bin/' + name, self.image())
        library = self.write(self.sdk, 'sysroots/' + N.TRIPLE + '/usr/lib/libc.so.1', b'provider')
        with patch.object(N, 'output', side_effect=[
                json.dumps([{'NeededLibraries': ['libc.so.1']}]), 'MMIX ELF']):
            self.assertEqual(N.inspect_package(self.prefix, self.sdk), 'MMIX ELF')
        library.unlink()
        with patch.object(N, 'output', return_value=json.dumps([{'NeededLibraries': ['libc.so.1']}])):
            with self.assertRaisesRegex(ValueError, 'unresolved target'):
                N.inspect_package(self.prefix, self.sdk)
        self.write(self.prefix, 'usr/bin/clang', self.image(b'/host/loader\0'))
        with self.assertRaisesRegex(ValueError, 'interpreter'):
            N.inspect_package(self.prefix, self.sdk)

    def test_hosted_builtin_source_selection(self):
        module = ROOT.parents[2] / 'compiler-rt/lib/builtins/mmix/builtins.cmake'
        script = self.root / 'hosted.cmake'
        common = ('set(CMAKE_C_COMPILER_TARGET mmix-unknown-linux)\n'
                  'set(HAVE_UNWIND_H ON)\n')
        script.write_text(common + 'include("' + str(module) + '")\n'
                          'list(FIND mmix_SOURCES emutls.c index)\nif(NOT index LESS 0)\n'
                          'message(FATAL_ERROR "bootstrap changed")\nendif()\n')
        subprocess.run(['cmake', '-P', str(script)], check=True)
        script.write_text(common + 'set(COMPILER_RT_MMIX_BUILD_HOSTED_BUILTINS ON CACHE BOOL "")\n'
                          'include("' + str(module) + '")\n'
                          'list(FIND mmix_SOURCES emutls.c index)\n'
                          'if(index LESS 0)\nmessage(FATAL_ERROR "missing provider")\nendif()\n')
        subprocess.run(['cmake', '-P', str(script)], check=True)
        result = subprocess.run(['cmake', '-DCOMPILER_RT_BAREMETAL_BUILD=ON', '-P', str(script)],
                                capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('non-baremetal Linux', result.stderr)

    def test_old_sdk_without_hosted_provider_is_rejected(self):
        for name in ('clang', 'clang++', 'ld.lld', 'llvm-ar', 'llvm-ranlib',
                     'llvm-nm', 'llvm-readobj', 'opt', 'llvm-as', 'llvm-link'):
            self.write(self.sdk, 'bin/' + name, b'tool')
        resource = self.sdk / 'lib/clang/test'
        self.write(resource, N.BUILTINS, b'archive')
        with patch.object(N, 'output', side_effect=[str(resource), '00000000 T __divti3']):
            with self.assertRaisesRegex(ValueError, 'update the SDK'):
                N.sdk_inputs(self.sdk)
        with patch.object(N, 'output', side_effect=[str(resource), '00000000 T __emutls_get_address']):
            self.assertIn(N.BUILTINS, N.sdk_inputs(self.sdk)['resource'])

    def test_real_ninja_noop_and_header_update(self):
        self.write(self.source, 'llvm/CMakeLists.txt', b'''cmake_minimum_required(VERSION 3.20)
project(native_driver_fixture C)
add_executable(tool main.c)
''')
        self.write(self.source, 'llvm/main.c', b'#include "value.h"\nint main(void) { return VALUE; }\n')
        header = self.write(self.source, 'llvm/value.h', b'#define VALUE 0\n')
        with patch.object(N, 'SOURCE', self.source):
            self.build.configure(self.build.generators, [])
            self.build.build(self.build.generators)
            self.build.configure(self.build.generators, [])
            self.build.build(self.build.generators)
            self.assertFalse(self.session.changed['generators'])
            self.assertEqual(subprocess.run([self.build.generators / 'tool']).returncode, 0)
            header.write_bytes(b'#define VALUE 7\n')
            self.build.build(self.build.generators)
            self.assertTrue(self.session.changed['generators'])
            self.assertEqual(subprocess.run([self.build.generators / 'tool']).returncode, 7)
            incremental = S.digest(self.build.generators / 'tool')
            clean = self.work / 'clean'
            self.build.configure(clean, [])
            self.build.build(clean)
            self.assertEqual(incremental, S.digest(clean / 'tool'))


if __name__ == '__main__':
    unittest.main()
