# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""State, content-preserving installation and publication for the MMIX SDK."""

import contextlib
import ctypes
import fcntl
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import stat
import subprocess
import sys
import tempfile

SCHEMA = 1
MANIFEST = 'share/mmix/linux-sdk.json'


def digest(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for data in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(data)
    return h.hexdigest()


def record(path):
    mode = stat.S_IMODE(path.lstat().st_mode)
    if path.is_symlink():
        return {'link': os.readlink(path), 'mode': mode}
    if not path.is_file():
        raise ValueError('not a regular file or symlink: ' + str(path))
    return {'sha256': digest(path), 'mode': mode}


def inventory(root):
    return {str(p.relative_to(root)): record(p) for p in sorted(root.rglob('*'))
            if p.is_symlink() or p.is_file()}


def atomic_json(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + '.new')
    with temporary.open('w') as stream:
        json.dump(value, stream, indent=2, sort_keys=True)
        stream.write('\n')
        stream.flush()
        os.fsync(stream.fileno())
    os.replace(temporary, path)
    sync_dir(path.parent)


def sync_dir(path):
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def safe_path(root, name):
    part = Path(name)
    if part.is_absolute() or '..' in part.parts or not part.parts:
        raise ValueError('invalid manifest path: ' + name)
    path = root / part
    # Never follow a parent symlink when updating or removing owned files.
    for parent in path.parents:
        if parent == root:
            break
        if parent.is_symlink():
            raise ValueError('symlink parent: ' + str(parent))
    return path


def copy_changed(source, target, move=False):
    if target.is_symlink() or target.exists():
        if target.is_dir() and not target.is_symlink():
            raise ValueError('file conflicts with directory: ' + str(target))
        if record(source) == record(target):
            return False
    target.parent.mkdir(parents=True, exist_ok=True)
    if move:
        # Component exports live on the same filesystem, outside the SDK. The
        # journal records the intended bytes before this atomic replacement.
        if not source.is_symlink():
            # New bytes must invalidate depfiles even if an exported source
            # carries an older timestamp (for example after an archive restore).
            os.utime(source, None)
            with source.open('rb') as stream:
                os.fsync(stream.fileno())
        os.replace(source, target)
        sync_dir(target.parent)
    elif source.is_symlink():
        if target.exists() or target.is_symlink():
            target.unlink()
        target.symlink_to(os.readlink(source))
    else:
        shutil.copy2(source, target)
    return True


@contextlib.contextmanager
def lock(path):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open('a+') as stream:
        try:
            fcntl.flock(stream, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise ValueError('another update holds ' + str(path)) from None
        yield


def source_state(root):
    def git(*args):
        return subprocess.check_output(['git', '-C', str(root), *args])
    names = git('ls-files', '--others', '--exclude-standard', '-z').decode().split('\0')
    return {'root': str(root), 'revision': git('rev-parse', 'HEAD').decode().strip(),
            'diff': hashlib.sha256(git('diff', '--binary', 'HEAD')).hexdigest(),
            'untracked': {n: record(root / n) for n in names if n}}


def _driver(value):
    # clang++ selects C++ link mode by argv[0]. Do not resolve its symlink.
    path = shutil.which(str(value))
    if not path:
        raise ValueError(f'missing host compiler: {value!r}')
    return os.path.abspath(path)


def _companion(driver, cxx):
    for cc, cpp in [('clang', 'clang++'), ('gcc', 'g++'), ('cc', 'c++')]:
        old, new = (cc, cpp) if cxx else (cpp, cc)
        path = Path(driver)
        match = re.fullmatch(r'(.*-)?' + re.escape(old) + r'(-[\d.]+)?', path.name)
        if match:
            prefix, suffix = match.groups('')
            return str(path.with_name(prefix + new + suffix))
    raise ValueError('cannot infer matching compiler; specify both CC and CXX')


def _probe(driver, language):
    def output(*args):
        try:
            return subprocess.check_output([driver, *args], input='', text=True,
                                           stderr=subprocess.PIPE, timeout=15)
        except (OSError, subprocess.SubprocessError) as error:
            raise ValueError(f'cannot probe host compiler {driver}: {error}') from error

    triple = output('-dumpmachine').strip()
    if triple.partition('-')[0] != platform.machine() or 'linux' not in triple.split('-'):
        raise ValueError(f'{driver} targets {triple}, expected native {platform.machine()} Linux')
    macros = dict(re.findall(r'^#define (\w+) (\d+)$',
                             output('-dM', '-E', '-x', language, '-'), re.M))
    if '__clang__' in macros:
        return 'clang', macros['__clang_major__'], macros['__clang_minor__']
    if '__GNUC__' in macros:
        return 'gcc', macros['__GNUC__'], macros['__GNUC_MINOR__']
    raise ValueError(f'unsupported host compiler: {driver}')


def host_compilers(cc=None, cxx=None, *, previous=None):
    """Select native drivers once. Never retry a failed LLVM build with GCC."""
    cc = os.environ.get('CC') if cc is None else cc
    cxx = os.environ.get('CXX') if cxx is None else cxx
    if previous:
        for key, requested in [('CC', cc), ('CXX', cxx)]:
            if requested is not None and _driver(requested) != previous[key]:
                raise ValueError(f'{key} conflicts with the recorded host compiler; '
                                 'use a new full-build directory')
        return {key: _driver(previous[key]) for key in ('CC', 'CXX')}

    def pair(c, cpp, expected=None):
        c, cpp = _driver(c), _driver(cpp)
        family = _probe(c, 'c')
        if family != _probe(cpp, 'c++') or (expected and family[0] != expected):
            raise ValueError(f'incompatible host compiler pair: {c}, {cpp}')
        return {'CC': c, 'CXX': cpp}

    if cc is not None or cxx is not None:
        if cc is None:
            cc = _companion(_driver(cxx), False)
        if cxx is None:
            cxx = _companion(_driver(cc), True)
        return pair(cc, cxx)

    errors = []
    for c, cpp in [('clang', 'clang++'), ('gcc', 'g++')]:
        # A cross SDK may shadow a native Clang later on PATH.
        for directory in dict.fromkeys(os.get_exec_path()):
            candidate = shutil.which(c, path=directory)
            if not candidate:
                continue
            try:
                return pair(candidate, Path(candidate).with_name(cpp), c)
            except ValueError as error:
                errors.append(str(error))
    raise ValueError('no usable native compiler pair (clang/clang++ or gcc/g++): '
                     + '; '.join(errors))


def cached_compilers(cache):
    if not cache.is_file():
        return None
    values = dict(re.findall(r'^CMAKE_(C|CXX)_COMPILER:[^=]+=(.+)$',
                             cache.read_text(), re.M))
    if len(values) != 2:
        raise ValueError(f'incomplete host compiler cache: {cache}')
    return {'CC': values['C'], 'CXX': values['CXX']}


def host_identity(compilers):
    result = {}
    for name, value in [*compilers.items(), ('CMAKE', 'cmake'), ('NINJA', 'ninja'),
                        ('PYTHON', sys.executable)]:
        path = shutil.which(value)
        if path is None:
            raise ValueError('missing host tool (use an executable path): ' + value)
        result[name] = {'path': str(Path(path).resolve()), 'sha256': digest(path)}
    result['environment'] = {n: os.environ.get(n, '') for n in
                             ('CFLAGS', 'CXXFLAGS', 'LDFLAGS', 'SDKROOT',
                              'CMAKE_PREFIX_PATH', 'PKG_CONFIG_PATH', 'PATH')}
    return result


class State:
    def __init__(self, work, source, linux, mode, *, product=None):
        owned = ('sdk', 'state', 'host', 'kernel', 'builtins-generic',
                     'builtins-linux', 'static-libc', 'static-cxx',
                 'shared-libc', 'shared-cxx', 'resident', 'builtins-hosted')
        if product:
            owned += ('generators', 'target', 'inputs', 'package')
        for name in owned:
            if (work / name).is_symlink():
                raise ValueError('driver-owned directory is a symlink: ' + name)
        self.work = work
        self.sdk = work / ('package' if product else 'sdk')
        self.path = work / 'state/build.json'
        self.host_stage = 'generators' if product else 'host'
        previous = None
        if mode == 'incremental':
            if not self.path.is_file():
                raise ValueError('no incremental state; use --mode full with an empty build directory')
            self.data = json.loads(self.path.read_text())
            if self.data.get('schema') != SCHEMA:
                raise ValueError('incompatible build identity; use a new full-build directory')
            cached = cached_compilers(work / self.host_stage / 'CMakeCache.txt')
            previous = self.data.get('host_compilers', cached)
            if cached and previous != cached:
                raise ValueError('host compiler cache differs from recorded drivers')
            # Older state stored canonical binaries only. Without a cache,
            # reconstruct the old defaults and verify the identity below.
            if not previous:
                previous = {k: _driver(os.environ.get(k, default))
                            for k, default in [('CC', 'cc'), ('CXX', 'c++')]}
        self.compilers = host_compilers(previous=previous)
        self.identity = {'source': str(source), 'linux': str(linux),
                         'work': str(work), 'host': host_identity(self.compilers)}
        if product:
            self.identity['product'] = product
            self.identity['sdk'] = self.identity.pop('linux')
        if mode == 'incremental':
            if self.data['identity'] != self.identity:
                raise ValueError('incompatible build identity; use a new full-build directory')
        else:
            self.data = {'schema': SCHEMA, 'identity': self.identity,
                         'configurations': {}, 'components': {}, 'component_inputs': {}, 'status': 'new'}
        self.data['host_compilers'] = self.compilers
        self.recovering = self.data['status'] != 'complete'
        self.changed = {}
        self.events = []

    def save(self):
        atomic_json(self.path, self.data)

    def verify(self):
        pending = self.data.get('pending_installs', {})
        if pending:
            self.recovering = True
        for owner, files in self.data['components'].items():
            for name, expected in files.items():
                path = safe_path(self.sdk, name)
                if not path.exists() and not path.is_symlink():
                    self.recovering = True
                    continue
                actual = record(path)
                allowed = [expected]
                if name in pending.get(owner, {}):
                    allowed.append(pending[owner][name])
                if actual not in allowed:
                    raise ValueError('modified development product: ' + name + ' (' + owner + ')')
        for owner, files in pending.items():
            for name, expected in files.items():
                path = safe_path(self.sdk, name)
                if (path.exists() or path.is_symlink()) and name not in self.data['components'].get(owner, {}):
                    if record(path) != expected:
                        raise ValueError('modified interrupted install product: ' + name)

    def host_flags(self):
        # Retain the original configure command for an existing legacy cache.
        old = self.data['configurations'].get(self.host_stage)
        if (old and (self.work / self.host_stage / 'CMakeCache.txt').is_file()
                and not any(x.startswith('-DCMAKE_C_COMPILER=') for x in old['command'])):
            return []
        return [f"-DCMAKE_C_COMPILER={self.compilers['CC']}",
                f"-DCMAKE_CXX_COMPILER={self.compilers['CXX']}"]

    def configure(self, directory, command, tools, providers):
        key = directory.name
        current = {'command': list(map(str, command)), 'tools': tools,
                   'providers': providers}
        before = self.data['configurations'].get(key)
        compiler_changed = before and before['tools'].get('compiler') != tools.get('compiler')
        if compiler_changed:
            # A same-path compiler replacement does not invalidate Ninja objects.
            # Recreate only the affected target build and its compiler probes.
            if directory.exists():
                shutil.rmtree(directory)
            self.events.append({'stage': key, 'action': 'rebuild', 'reason': 'compiler changed'})
        elif before and (before['tools'] != tools or before['providers'] != providers):
            removed = invalidate_links(directory, archives=before['tools'].get('archiver') != tools.get('archiver'))
            self.events.append({'stage': key, 'action': 'invalidate-links', 'outputs': removed})
        configure = before != current or not (directory / 'CMakeCache.txt').is_file()
        return current, configure

    def install(self, owner, exported):
        new = inventory(exported)
        old = dict(self.data['components'].get(owner, {}))
        for name, value in self.data.get('pending_installs', {}).get(owner, {}).items():
            old.setdefault(name, value)
        others = {}
        for key, files in self.data['components'].items():
            if key != owner:
                for name, value in files.items():
                    others.setdefault(name, []).append(value)
        for name, value in new.items():
            if name in others and any(v != value for v in others[name]):
                raise ValueError('component ownership collision: ' + name)
            target = safe_path(self.sdk, name)
            if name not in old and name not in others and (target.exists() or target.is_symlink()):
                previous_pending = self.data.get('pending_installs', {}).get(owner, {}).get(name)
                if record(target) not in (value, previous_pending):
                    raise ValueError('unowned development file collision: ' + name)
        self.data.setdefault('pending_installs', {})[owner] = new
        self.save()
        changed = []
        for name in old.keys() - new.keys():
            if name not in others:
                target = safe_path(self.sdk, name)
                if target.exists() or target.is_symlink():
                    target.unlink()
                    changed.append(name)
        for name in new:
            if copy_changed(exported / name, safe_path(self.sdk, name), move=True):
                changed.append(name)
        self.data['components'][owner] = new
        self.data['pending_installs'].pop(owner, None)
        if new != old:
            self.data['component_inputs'][owner] = self.data.get('inputs', {})
        self.save()
        self.events.append({'component': owner, 'action': 'install', 'changed': changed})


def invalidate_links(directory, archives=False):
    removed = []
    for p in directory.rglob('*'):
        if p.is_symlink() or not p.is_file():
            continue
        remove = archives and p.suffix == '.a'
        if not remove:
            with p.open('rb') as stream:
                header = stream.read(18)
            if header[:4] == b'\x7fELF' and len(header) == 18:
                endian = 'little' if header[5] == 1 else 'big'
                remove = int.from_bytes(header[16:18], endian) in (2, 3)
        if remove:
            removed.append(str(p.relative_to(directory)))
            p.unlink()
    return removed


def read_install(prefix, manifest_path=MANIFEST):
    path = prefix / manifest_path
    if prefix.is_symlink() or not path.is_file():
        raise ValueError('replacement requires a real, manifest-managed prefix')
    result = json.loads(path.read_text())
    if result.get('schema') != SCHEMA or 'files' not in result:
        raise ValueError('legacy/unmanaged prefix: publish a new full installation separately')
    for name, expected in result['files'].items():
        p = safe_path(prefix, name)
        if not (p.exists() or p.is_symlink()) or record(p) != expected:
            raise ValueError('modified or missing installed file: ' + name)
    return result


def exchange(a, b):
    libc = ctypes.CDLL(None, use_errno=True)
    rename = getattr(libc, 'renameat2', None)
    if rename is None:
        raise ValueError('atomic managed replacement requires host renameat2; use a new prefix')
    if rename(-100, ctypes.c_char_p(os.fsencode(a)), -100,
              ctypes.c_char_p(os.fsencode(b)), 2):
        raise OSError(ctypes.get_errno(), 'atomic directory exchange failed')
    sync_dir(a.parent)


def remove_previous(candidate, expected):
    """Remove only the old root recorded before the atomic exchange.

    A partial rmtree may already have removed the manifest, so retries use the
    directory identity rather than requiring an intact old installation.
    """
    if candidate.is_symlink():
        raise ValueError('previous installation became a symlink: ' + str(candidate))
    try:
        info = candidate.stat()
    except FileNotFoundError:
        return
    if not stat.S_ISDIR(info.st_mode) or expected != {'device': info.st_dev, 'inode': info.st_ino}:
        raise ValueError('previous installation identity changed: ' + str(candidate))
    shutil.rmtree(candidate)
    sync_dir(candidate.parent)


def publish(sdk, prefix, replace, smoke, work, provenance, discard_previous=False,
            manifest_path=MANIFEST):
    """Publish atomically, optionally discarding the previous installation."""
    prefix.parent.mkdir(parents=True, exist_ok=True)
    with lock(prefix.with_name('.' + prefix.name + '.lock')):
        previous = read_install(prefix, manifest_path) if prefix.exists() and replace else None
        destination_before = inventory(prefix) if previous else None
        if prefix.exists() and previous is None:
            raise ValueError('prefix exists; use --replace-managed or a new prefix')
        # A named candidate survives a crash and is identified in the journal.
        journal = prefix.with_name('.' + prefix.name + '.transaction.json')
        if journal.exists():
            raise ValueError('publication journal needs recovery: ' + str(journal))
        candidate = Path(tempfile.mkdtemp(prefix='.mmix-sdk-', dir=prefix.parent))
        try:
            shutil.copytree(sdk, candidate, dirs_exist_ok=True, symlinks=True,
                            copy_function=shutil.copy2)
            files = inventory(candidate)
            files.pop(manifest_path, None)
            if previous:
                for name, value in inventory(prefix).items():
                    if name == manifest_path or name in previous['files']:
                        continue
                    if name in files:
                        raise ValueError('third-party file collides with new owned path: ' + name)
                    copy_changed(prefix / name, safe_path(candidate, name))
            manifest = {'schema': SCHEMA, 'files': files, 'provenance': provenance,
                        'publication_id': candidate.name}
            atomic_json(candidate / manifest_path, manifest)
            smoke(candidate, work)
            moved = candidate.with_name(candidate.name + ' relocated')
            candidate.rename(moved)
            candidate = moved
            smoke(candidate, work)
            if previous and (read_install(prefix, manifest_path) != previous or inventory(prefix) != destination_before):
                raise ValueError('destination identity changed during validation')
            if not previous and prefix.exists():
                raise ValueError('destination appeared during validation')
            old_root = prefix.stat() if previous else None
            previous_identity = ({'device': old_root.st_dev, 'inode': old_root.st_ino}
                                 if old_root else None)
            atomic_json(journal, {'candidate': str(candidate), 'prefix': str(prefix),
                                  'publication_id': manifest['publication_id'],
                                  'operation': 'exchange' if previous else 'create',
                                  'manifest_path': manifest_path,
                                  'discard_previous': discard_previous,
                                  'previous_identity': previous_identity})
            if previous:
                exchange(candidate, prefix)
            else:
                candidate.rename(prefix)
                sync_dir(prefix.parent)
            # After exchange candidate contains the intact old installation.
            result = {'prefix': str(prefix), 'previous': str(candidate) if previous else None}
            if previous and discard_previous:
                remove_previous(candidate, previous_identity)
                result.update(previous=None, previous_discarded=True)
            journal.unlink()
            sync_dir(prefix.parent)
            return result
        except BaseException:
            if not journal.exists():
                shutil.rmtree(candidate, ignore_errors=True)
            raise


def recover_publication(prefix, manifest_path=MANIFEST):
    journal = prefix.with_name('.' + prefix.name + '.transaction.json')
    if not journal.exists():
        return None
    with lock(prefix.with_name('.' + prefix.name + '.lock')):
        data = json.loads(journal.read_text())
        if data.get('manifest_path', MANIFEST) != manifest_path:
            raise ValueError('publication belongs to a different product')
        candidate = Path(data['candidate'])
        if (data['prefix'] != str(prefix) or candidate == prefix or
                candidate.parent != prefix.parent or not candidate.name.startswith('.mmix-sdk-')):
            raise ValueError('invalid publication journal')
        installed = json.loads((prefix / manifest_path).read_text()) if (prefix / manifest_path).is_file() else {}
        if installed.get('publication_id') == data['publication_id']:
            read_install(prefix, manifest_path)
            result = {'status': 'published', 'previous': str(candidate) if candidate.exists() else None}
            if data.get('discard_previous') and data['operation'] == 'exchange':
                remove_previous(candidate, data.get('previous_identity'))
                result.update(previous=None, previous_discarded=True)
        else:
            result = {'status': 'not-published', 'candidate': str(candidate)}
        # Unpublished candidates and default-retained backups stay for inspection.
        journal.unlink()
        sync_dir(prefix.parent)
        return result
