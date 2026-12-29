#!/usr/bin/env python3
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Exercise incremental state and real filesystem publication failure paths."""
import importlib.util
import contextlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT))
import linux_toolchain_state as S
spec = importlib.util.spec_from_file_location('driver', ROOT / 'build-linux-toolchain.py')
D = importlib.util.module_from_spec(spec)
spec.loader.exec_module(D)


class SDKTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.work = self.root / 'build'
        self.source = self.root / 'source'
        self.linux = self.root / 'linux'
        (self.linux / 'arch/mmix').mkdir(parents=True)
        self.source.mkdir()
        self.session = S.State(self.work, self.source, self.linux, 'full')
        self.export = self.root / 'export'
        self.export.mkdir()

    def file(self, root, name, data=b'content'):
        p = root / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
        return p

    def publish(self, prefix, replace=False, smoke=lambda *a: None, discard=False):
        return S.publish(self.session.sdk, prefix, replace, smoke, self.work,
                         {'test': True}, discard_previous=discard)

    def test_host_driver_selection_and_explicit_overrides(self):
        tools = self.root / 'tools'
        for name in ('clang', 'clang++', 'gcc', 'g++'):
            self.file(tools, name).chmod(0o755)
        with patch.dict(os.environ, {'PATH': str(tools)}, clear=True), \
                patch.object(S, '_probe', side_effect=lambda path, lang:
                             ('clang' if 'clang' in Path(path).name else 'gcc', 1, 0)):
            self.assertEqual(S.host_compilers()['CXX'], str(tools / 'clang++'))
            with patch.dict(os.environ, {'CC': 'gcc'}):
                self.assertEqual(S.host_compilers()['CXX'], str(tools / 'g++'))
                self.assertEqual(S.host_compilers('clang')['CC'], str(tools / 'clang'))
            self.assertEqual(S.host_compilers(cxx='g++')['CC'], str(tools / 'gcc'))
            with self.assertRaisesRegex(ValueError, 'missing host compiler'):
                S.host_compilers('missing')
            with self.assertRaisesRegex(ValueError, 'incompatible host compiler'):
                S.host_compilers('clang', 'g++')
            (tools / 'clang++').unlink()
            self.assertEqual(S.host_compilers()['CC'], str(tools / 'gcc'))
            with self.assertRaisesRegex(ValueError, 'missing host compiler'):
                S.host_compilers('clang')
            (tools / 'g++').unlink()
            with self.assertRaisesRegex(ValueError, 'no usable native'):
                S.host_compilers()

    def test_cross_clang_does_not_shadow_native_pair(self):
        cross, native = self.root / 'cross', self.root / 'native'
        for folder in (cross, native):
            for name in ('clang', 'clang++'):
                self.file(folder, name).chmod(0o755)

        def output(cmd, **kwargs):
            if cmd[1] == '-dumpmachine':
                if Path(cmd[0]).parent == cross:
                    return 'mmix-unknown-linux'
                return S.platform.machine() + '-unknown-linux-gnu'
            return '#define __clang__ 1\n#define __clang_major__ 20\n#define __clang_minor__ 0\n'

        with patch.dict(os.environ, {'PATH': os.pathsep.join(map(str, (cross, native)))},
                        clear=True), patch.object(S.subprocess, 'check_output', output):
            self.assertEqual(S.host_compilers()['CXX'], str(native / 'clang++'))
            with self.assertRaisesRegex(ValueError, 'targets mmix'):
                S.host_compilers('clang', 'clang++')

    def test_existing_state_uses_cached_driver_names(self):
        host = self.work / 'host'
        cache = self.file(host, 'CMakeCache.txt')
        drivers = self.session.compilers
        cache.write_text('CMAKE_C_COMPILER:FILEPATH=' + drivers['CC'] +
                         '\nCMAKE_CXX_COMPILER:STRING=' + drivers['CXX'] + '\n')
        self.session.data.pop('host_compilers')
        self.session.data['configurations']['host'] = {'command': ['cmake']}
        self.session.save()
        with patch.object(S, '_probe', side_effect=AssertionError('unexpected re-selection')):
            loaded = S.State(self.work, self.source, self.linux, 'incremental')
        self.assertEqual(loaded.compilers, drivers)
        self.assertEqual(loaded.host_flags(), [])
        loaded.save()
        with patch.dict(os.environ, {'CC': sys.executable}):
            with self.assertRaisesRegex(ValueError, 'conflicts'):
                S.State(self.work, self.source, self.linux, 'incremental')
        cache.write_text(cache.read_text().replace(drivers['CC'], sys.executable))
        with self.assertRaisesRegex(ValueError, 'cache differs'):
            S.State(self.work, self.source, self.linux, 'incremental')

    def test_host_configuration_is_pinned_and_failure_does_not_retry(self):
        build = D.Build(self.work, self.session.sdk, 1, self.session)
        with patch.object(D, 'run', side_effect=subprocess.CalledProcessError(1, 'cmake')) as run:
            with self.assertRaises(subprocess.CalledProcessError):
                build.host_tools()
        run.assert_called_once()
        self.assertIn('-DCMAKE_C_COMPILER=' + self.session.compilers['CC'], run.call_args.args)
        self.assertIn('-DCMAKE_CXX_COMPILER=' + self.session.compilers['CXX'], run.call_args.args)

    def test_driver_configuration_migration_preserves_unowned_files(self):
        self.work.mkdir()
        build = D.Build(self.work, self.session.sdk, 1, self.session)
        old = 'bin/' + D.LINUX + '.cfg'
        new = 'etc/clang/' + D.LINUX + '.cfg'
        build.generated('driver-config', {old: b'old'})
        self.file(self.session.sdk, 'bin/local.cfg', b'local')
        build.generated('driver-config', {new: b'new'})
        self.assertFalse((self.session.sdk / old).exists())
        self.assertEqual((self.session.sdk / new).read_bytes(), b'new')
        self.assertEqual((self.session.sdk / 'bin/local.cfg').read_bytes(), b'local')
        self.session.verify()

    def test_uapi_export_uses_shared_install_state(self):
        self.work.mkdir(exist_ok=True)
        self.file(self.linux, 'Makefile',
                  b'headers_install:\n\tmkdir -p $(INSTALL_HDR_PATH)/include/linux\n'
                  b'\tprintf "uapi\\n" > $(INSTALL_HDR_PATH)/include/linux/example.h\n')
        build = D.Build(self.work, self.session.sdk, 1, self.session)
        D.linux_headers(build, self.linux, {'revision': 'test'})
        self.assertEqual((self.session.sdk / 'sysroots' / D.LINUX /
                          'usr/include/linux/example.h').read_bytes(), b'uapi\n')

    def test_profile_runtime_only_in_hosted_stage(self):
        build = D.Build(self.work, self.session.sdk, 1, self.session)
        resource = self.session.sdk / 'lib/clang/test'
        for name, triple in (('builtins-generic', D.GENERIC), ('builtins-linux', D.LINUX),
                             ('builtins-hosted', D.LINUX)):
            directory = self.work / name
            hosted = name == 'builtins-hosted'
            self.file(directory, 'lib/' + triple + '/libclang_rt.builtins.a')
            with patch.object(build, 'configure') as configure, patch.object(build, 'build') as ninja, \
                    patch.object(build, 'install') as install:
                build.builtins(directory, triple, resource, hosted=hosted)
            flags = configure.call_args.args
            self.assertEqual('-DCOMPILER_RT_BUILD_PROFILE=ON' in flags, hosted)
            self.assertEqual('-DCOMPILER_RT_BUILD_PROFILE=OFF' in flags, not hosted)
            self.assertEqual('profile' in ninja.call_args.args, hosted)
            self.assertEqual(any('clang_rt.profile-mmix' in c.args for c in install.call_args_list),
                             hosted)

    def test_profile_configuration_rechecks_changed_providers(self):
        build = D.Build(self.work, self.session.sdk, 1, self.session)
        directory = self.work / 'builtins-hosted'
        for name in ('clang', 'ld.lld', 'llvm-ar', 'llvm-ranlib'):
            self.file(build.tools, name)
        self.file(directory, 'CMakeCache.txt')
        bootstrap = self.file(self.work, 'builtins-linux/lib/' + D.LINUX + '/libclang_rt.builtins.a')
        headers = {'pthread.h': {'sha256': 'initial'}}
        self.session.data['components'].update({'static-libc:libc-headers': headers, 'linux-uapi': {}})
        with patch.object(D, 'run') as run:
            build.configure(directory, 'compiler-rt')
            build.configure(directory, 'compiler-rt')
            self.assertEqual(run.call_count, 1)
            headers['pthread.h']['sha256'] = 'updated'
            build.configure(directory, 'compiler-rt')
            self.assertEqual(run.call_count, 2)
            self.assertIn('-UCOMPILER_RT_TARGET_HAS_*', run.call_args.args)
            bootstrap.write_bytes(b'new builtins')
            build.configure(directory, 'compiler-rt')
            self.assertEqual(run.call_count, 3)

    def test_completed_sdk_does_not_restore_bootstrap_archive(self):
        build = D.Build(self.work, self.session.sdk, 1, self.session)
        bootstrap = self.work / 'builtins-linux'
        hosted = self.work / 'builtins-hosted'
        relative = 'lib/' + D.LINUX + '/libclang_rt.builtins.a'
        self.file(bootstrap, relative, b'bootstrap')
        self.file(hosted, relative, b'hosted')
        resource = self.session.sdk / 'lib/clang/test'
        installed = resource / relative
        def install(directory, prefix, *components, owner_stage=None):
            if 'clang_rt.builtins-mmix' not in components:
                return
            with tempfile.TemporaryDirectory(dir=self.work) as temp:
                export = Path(temp)
                self.file(export, str(installed.relative_to(self.session.sdk)),
                          (directory / relative).read_bytes())
                self.session.install((owner_stage or directory.name) + ':clang_rt.builtins-mmix', export)
        with patch.object(build, 'configure'), patch.object(build, 'build'), \
                patch.object(build, 'install', install):
            build.builtins(bootstrap, D.LINUX, resource)
            self.assertEqual(installed.read_bytes(), b'bootstrap')
            build.builtins(hosted, D.LINUX, resource, hosted=True)
            self.assertEqual(installed.read_bytes(), b'hosted')
            stamp = installed.stat().st_mtime_ns
            build.builtins(bootstrap, D.LINUX, resource)
            self.assertEqual(installed.read_bytes(), b'hosted')
            self.assertEqual(installed.stat().st_mtime_ns, stamp)
            self.file(bootstrap, relative, b'changed core')
            build.builtins(bootstrap, D.LINUX, resource)
            self.assertEqual(installed.read_bytes(), b'changed core')
            self.assertFalse(self.session.data['hosted_builtins_ready'])
            build.builtins(hosted, D.LINUX, resource, hosted=True)
            self.session.verify()
            self.assertEqual(installed.read_bytes(), b'hosted')

    def test_install_preserves_timestamp_removes_stale_and_protects_owners(self):
        self.file(self.export, 'usr/header.h')
        self.session.install('headers', self.export)
        target = self.session.sdk / 'usr/header.h'
        before = target.stat().st_mtime_ns
        self.file(self.export, 'usr/header.h')
        self.session.install('headers', self.export)
        self.assertEqual(before, target.stat().st_mtime_ns)
        self.file(self.export, 'usr/header.h', b'different')
        with self.assertRaisesRegex(ValueError, 'collision'):
            self.session.install('uapi', self.export)
        (self.export / 'usr/header.h').unlink()
        self.session.install('headers', self.export)
        self.assertFalse(target.exists())

    def test_missing_product_requests_reinstall_modified_product_rejected(self):
        self.file(self.export, 'lib/a')
        self.session.install('a', self.export)
        self.session.data['status'] = 'complete'
        self.session.save()
        loaded = S.State(self.work, self.source, self.linux, 'incremental')
        (loaded.sdk / 'lib/a').unlink()
        loaded.verify()
        self.assertTrue(loaded.recovering)
        self.file(loaded.sdk, 'lib/a', b'foreign')
        with self.assertRaisesRegex(ValueError, 'modified'):
            loaded.verify()

    def test_rejects_symlinked_build_roots(self):
        self.work.mkdir()
        outside = self.root / 'outside'
        outside.mkdir()
        for name in ('sdk', 'state', 'host', 'kernel', 'static-libc'):
            link = self.work / name
            link.symlink_to(outside, target_is_directory=True)
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, 'symlink'):
                S.State(self.work, self.source, self.linux, 'full')
            link.unlink()
        self.assertEqual(list(outside.iterdir()), [])

    def test_identity_and_partial_recovery(self):
        self.session.data['status'] = 'failed'
        self.session.save()
        self.assertTrue(S.State(self.work, self.source, self.linux, 'incremental').recovering)
        with self.assertRaisesRegex(ValueError, 'incompatible'):
            S.State(self.work, self.root / 'another-source', self.linux, 'incremental')
        with self.assertRaisesRegex(ValueError, 'no incremental'):
            S.State(self.root / 'other', self.source, self.linux, 'incremental')

    def test_same_path_compiler_replacement_recreates_only_target(self):
        directory = self.work / 'static-libc'
        self.file(directory, 'CMakeCache.txt')
        self.file(directory, 'object.o')
        self.file(self.work / 'host', 'object.o')
        old, _ = self.session.configure(directory, ['cmake'], {'compiler': 'old'}, {})
        self.session.data['configurations'][directory.name] = old
        current, required = self.session.configure(directory, ['cmake'], {'compiler': 'new'}, {})
        self.assertTrue(required)
        self.assertFalse(directory.exists())
        self.assertTrue((self.work / 'host/object.o').exists())

    def test_link_invalidation_preserves_objects(self):
        directory = self.work / 'shared-libc'
        self.file(directory, 'CMakeCache.txt')
        self.file(directory, 'lib.so', b'\x7fELF\x02\x02' + b'\0'*10 + b'\0\x03')
        self.file(directory, 'object.o', b'\x7fELF\x02\x02' + b'\0'*10 + b'\0\x01')
        old, _ = self.session.configure(directory, ['cmake'], {'compiler': 'same', 'linker': 'old'}, {})
        self.session.data['configurations'][directory.name] = old
        _, required = self.session.configure(directory, ['cmake'], {'compiler': 'same', 'linker': 'new'}, {})
        self.assertTrue(required)
        self.assertFalse((directory / 'lib.so').exists())
        self.assertTrue((directory / 'object.o').exists())

    def test_publish_and_replace_preserves_unowned_and_previous(self):
        self.file(self.session.sdk, 'bin/clang', b'old')
        self.file(self.session.sdk, 'obsolete')
        prefix = self.root / 'install'
        self.publish(prefix)
        self.file(prefix, 'third-party/data')
        (self.session.sdk / 'obsolete').unlink()
        self.file(self.session.sdk, 'bin/clang', b'new')
        result = self.publish(prefix, True)
        self.assertEqual((prefix / 'bin/clang').read_bytes(), b'new')
        self.assertFalse((prefix / 'obsolete').exists())
        self.assertTrue((prefix / 'third-party/data').exists())
        self.assertEqual((Path(result['previous']) / 'bin/clang').read_bytes(), b'old')
        S.read_install(prefix)

    def test_discard_previous_on_repeated_replacements(self):
        self.file(self.session.sdk, 'bin/clang', b'old')
        prefix = self.root / 'install'
        self.publish(prefix, discard=True)
        self.file(prefix, 'third-party/data', b'keep')
        unrelated = self.root / '.mmix-sdk-unrelated relocated'
        unrelated.mkdir()
        for value in (b'one', b'two', b'three'):
            self.file(self.session.sdk, 'bin/clang', value)
            result = self.publish(prefix, True, discard=True)
            self.assertIsNone(result['previous'])
            self.assertTrue(result['previous_discarded'])
            self.assertEqual((prefix / 'bin/clang').read_bytes(), value)
            self.assertEqual((prefix / 'third-party/data').read_bytes(), b'keep')
            self.assertEqual(list(self.root.glob('.mmix-sdk-*')), [unrelated])
            S.read_install(prefix)

    def interrupted_replacement(self, before_exchange=False):
        self.file(self.session.sdk, 'bin/clang', b'old')
        prefix = self.root / 'install'
        self.publish(prefix)
        self.file(self.session.sdk, 'bin/clang', b'new')
        original = S.exchange
        def interrupted(a, b):
            if not before_exchange:
                original(a, b)
            raise KeyboardInterrupt()
        with patch.object(S, 'exchange', interrupted), self.assertRaises(KeyboardInterrupt):
            self.publish(prefix, True, discard=True)
        journal = prefix.with_name('.install.transaction.json')
        return prefix, Path(json.loads(journal.read_text())['candidate'])

    def test_discard_recovery_after_exchange(self):
        prefix, previous = self.interrupted_replacement()
        result = S.recover_publication(prefix)
        self.assertEqual(result['status'], 'published')
        self.assertTrue(result['previous_discarded'])
        self.assertFalse(previous.exists())
        self.assertEqual((prefix / 'bin/clang').read_bytes(), b'new')

    def test_discard_does_not_remove_unpublished_candidate(self):
        prefix, candidate = self.interrupted_replacement(before_exchange=True)
        result = S.recover_publication(prefix)
        self.assertEqual(result['status'], 'not-published')
        self.assertTrue(candidate.exists())
        self.assertEqual((prefix / 'bin/clang').read_bytes(), b'old')

    def test_discard_partial_failure_is_retryable_without_old_manifest(self):
        self.file(self.session.sdk, 'bin/clang', b'old')
        prefix = self.root / 'install'
        self.publish(prefix)
        self.file(self.session.sdk, 'bin/clang', b'new')
        def partial(path):
            (path / S.MANIFEST).unlink()
            raise PermissionError('injected cleanup failure')
        with patch.object(S.shutil, 'rmtree', partial), self.assertRaises(PermissionError):
            self.publish(prefix, True, discard=True)
        self.assertEqual((prefix / 'bin/clang').read_bytes(), b'new')
        S.read_install(prefix)
        result = S.recover_publication(prefix)
        self.assertTrue(result['previous_discarded'])
        self.assertFalse(list(self.root.glob('.mmix-sdk-*')))
        self.assertIsNone(S.recover_publication(prefix))

    def test_discard_recovery_after_removal_before_journal_unlink(self):
        self.file(self.session.sdk, 'bin/clang', b'old')
        prefix = self.root / 'install'
        self.publish(prefix)
        original = S.remove_previous
        def interrupted(*args):
            original(*args)
            raise KeyboardInterrupt()
        with patch.object(S, 'remove_previous', interrupted), self.assertRaises(KeyboardInterrupt):
            self.publish(prefix, True, discard=True)
        self.assertTrue(S.recover_publication(prefix)['previous_discarded'])
        S.read_install(prefix)

    def test_discard_recovery_rejects_substituted_root(self):
        prefix, previous = self.interrupted_replacement()
        saved = self.root / 'saved-backup'
        previous.rename(saved)
        previous.symlink_to(saved, target_is_directory=True)
        with self.assertRaisesRegex(ValueError, 'symlink'):
            S.recover_publication(prefix)
        previous.unlink()
        previous.mkdir()
        self.file(previous, 'unrelated', b'keep')
        with self.assertRaisesRegex(ValueError, 'identity changed'):
            S.recover_publication(prefix)
        self.assertEqual((previous / 'unrelated').read_bytes(), b'keep')
        (previous / 'unrelated').unlink()
        previous.rmdir()
        saved.rename(previous)
        self.assertTrue(S.recover_publication(prefix)['previous_discarded'])

    def test_discard_validation_failure_retains_current_installation(self):
        self.file(self.session.sdk, 'bin/clang', b'old')
        prefix = self.root / 'install'
        self.publish(prefix)
        before = S.inventory(prefix)
        calls = 0
        def fail_relocation(*args):
            nonlocal calls
            calls += 1
            if calls == 2:
                raise RuntimeError('relocation failed')
        with self.assertRaises(RuntimeError):
            self.publish(prefix, True, fail_relocation, discard=True)
        self.assertEqual(S.inventory(prefix), before)
        self.assertFalse(list(self.root.glob('.mmix-sdk-*')))

    def test_cli_discard_previous_and_plan(self):
        self.session.save()
        self.file(self.session.sdk, 'bin/clang', b'old')
        prefix = self.root / 'install'
        self.publish(prefix)
        argv = ['build-linux-toolchain.py', '--linux-source', str(self.linux),
                '--build-dir', str(self.work), '--prefix', str(prefix),
                '--mode', 'incremental', '--replace-managed', '--discard-previous']
        with patch.object(D, 'SOURCE', self.source), \
                patch.object(D.state, 'source_state', return_value={'revision': 'test'}):
            before = S.inventory(self.root)
            stream = io.StringIO()
            with patch.object(sys, 'argv', argv + ['--plan']), contextlib.redirect_stdout(stream):
                D.main()
            self.assertEqual(json.loads(stream.getvalue())['previous_installation'], 'discard')
            self.assertEqual(before, S.inventory(self.root))
            with patch.object(sys, 'argv', argv), patch.object(D.Build, 'host_tools'), \
                    patch.object(D.Build, 'runtimes'), patch.object(D, 'linux_headers'), \
                    patch.object(D, 'smoke'):
                D.main()
        result = json.loads((self.work / 'state/build.json').read_text())['last_publication']
        self.assertTrue(result['previous_discarded'])
        self.assertIsNone(result['previous'])
        self.assertFalse(list(self.root.glob('.mmix-sdk-*')))

    def test_failed_validation_does_not_change_published_prefix(self):
        self.file(self.session.sdk, 'bin/clang', b'old')
        prefix = self.root / 'install'
        self.publish(prefix)
        before = S.inventory(prefix)
        self.file(self.session.sdk, 'bin/clang', b'new')
        def fail(*args):
            raise RuntimeError('validation failed')
        with self.assertRaises(RuntimeError):
            self.publish(prefix, True, fail)
        self.assertEqual(before, S.inventory(prefix))

    def test_modified_install_and_third_party_collision_rejected(self):
        self.file(self.session.sdk, 'bin/clang')
        prefix = self.root / 'install'
        self.publish(prefix)
        self.file(prefix, 'bin/clang', b'foreign')
        with self.assertRaisesRegex(ValueError, 'modified'):
            self.publish(prefix, True)
        self.file(prefix, 'bin/clang')
        self.file(prefix, 'new-owned')
        self.file(self.session.sdk, 'new-owned')
        with self.assertRaisesRegex(ValueError, 'third-party'):
            self.publish(prefix, True)

    def test_post_exchange_interrupt_recovery(self):
        self.file(self.session.sdk, 'bin/clang', b'old')
        prefix = self.root / 'install'
        self.publish(prefix)
        self.file(self.session.sdk, 'bin/clang', b'new')
        original = S.exchange
        def interrupted(a, b):
            original(a, b)
            raise KeyboardInterrupt()
        with patch.object(S, 'exchange', interrupted), self.assertRaises(KeyboardInterrupt):
            self.publish(prefix, True)
        result = S.recover_publication(prefix)
        self.assertEqual(result['status'], 'published')
        self.assertEqual((Path(result['previous']) / 'bin/clang').read_bytes(), b'old')
        self.assertEqual((prefix / 'bin/clang').read_bytes(), b'new')

    def test_symlink_parent_and_manifest_escape(self):
        root = self.root / 'sdk'
        root.mkdir()
        (root / 'escape').symlink_to(self.root, target_is_directory=True)
        for name in ['../outside', '/outside', 'escape/file']:
            with self.assertRaises(ValueError):
                S.safe_path(root, name)

    def test_plan_does_not_create_files(self):
        with patch.object(D, 'SOURCE', self.source), \
                patch.object(D.state, 'source_state', return_value={'revision': 'test'}):
            before = S.inventory(self.root)
            result = D.plan(self.work, self.linux, self.root / 'install', 'full', False)
            self.assertEqual(result['mode'], 'full')
            self.assertEqual(before, S.inventory(self.root))

    def test_lock_excludes_second_writer(self):
        with S.lock(self.root / 'lock'):
            with self.assertRaisesRegex(ValueError, 'holds'):
                with S.lock(self.root / 'lock'):
                    pass

    def test_interrupted_component_install_recovers_without_accepting_edits(self):
        self.file(self.export, 'lib/a', b'old')
        self.session.install('provider', self.export)
        self.file(self.export, 'lib/a', b'new')
        self.file(self.export, 'lib/b', b'second')
        original = S.copy_changed
        def interrupt(source, target, **kwargs):
            changed = original(source, target, **kwargs)
            raise KeyboardInterrupt()
        with patch.object(S, 'copy_changed', interrupt), self.assertRaises(KeyboardInterrupt):
            self.session.install('provider', self.export)
        loaded = S.State(self.work, self.source, self.linux, 'incremental')
        loaded.verify()
        self.assertTrue(loaded.recovering)
        self.file(self.export, 'lib/a', b'new')
        self.file(self.export, 'lib/b', b'second')
        loaded.install('provider', self.export)
        self.assertFalse(loaded.data['pending_installs'])
        self.assertEqual((loaded.sdk / 'lib/b').read_bytes(), b'second')
        self.file(loaded.sdk, 'lib/a', b'foreign')
        with self.assertRaises(ValueError):
            loaded.verify()

    def test_real_ninja_noop_source_update_and_header_removal(self):
        project = self.source / 'llvm'
        project.mkdir()
        self.file(project, 'main.c', b'int main(void) { return 0; }\n')
        self.file(project, 'header.h', b'#define ANSWER 42\n')
        cmake = '''cmake_minimum_required(VERSION 3.20)
project(Fixture C CXX)
add_executable(tool main.c)
install(TARGETS tool DESTINATION bin)
install(FILES header.h DESTINATION include)
'''
        (project / 'CMakeLists.txt').write_text(cmake)
        b = D.Build(self.work, self.session.sdk, 1, self.session)
        with patch.object(D, 'SOURCE', self.source):
            b.configure(b.host, 'llvm', '-DCMAKE_INSTALL_PREFIX=' + str(b.stage))
            self.assertEqual(S.cached_compilers(b.host / 'CMakeCache.txt'), self.session.compilers)
            restored = S.State(self.work, self.source, self.linux, 'incremental')
            self.assertEqual(restored.compilers, self.session.compilers)
            b.build(b.host)
            b.install(b.host, b.stage)
            header = b.stage / 'include/header.h'
            original_header_time = header.stat().st_mtime_ns
            original_tool = S.digest(b.stage / 'bin/tool')
            self.session.recovering = False
            b.configure(b.host, 'llvm', '-DCMAKE_INSTALL_PREFIX=' + str(b.stage))
            b.build(b.host)
            self.assertFalse(self.session.changed['host'])
            b.install(b.host, b.stage)
            self.assertEqual(header.stat().st_mtime_ns, original_header_time)
            (project / 'main.c').write_text('int main(void) { return 42; }\n')
            b.build(b.host)
            b.install(b.host, b.stage)
            self.assertNotEqual(S.digest(b.stage / 'bin/tool'), original_tool)
            self.assertEqual(header.stat().st_mtime_ns, original_header_time)
            (project / 'CMakeLists.txt').write_text(cmake.replace('install(FILES header.h DESTINATION include)\n', ''))
            b.build(b.host)
            # Build graph regenerated, but may have no object work. Installation
            # must still observe the changed install rules and delete old paths.
            b.install(b.host, b.stage)
            self.assertFalse(header.exists())



if __name__ == '__main__':
    unittest.main()
