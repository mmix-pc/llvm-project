// REQUIRES: mmix-registered-target, lld
// RUN: split-file %s %t
// RUN: %python %t/check.py %clang llvm-readelf %t

//--- use.c
extern long provider(long);
long (*address)(long) = provider;
long use(long x) { return provider(x) + provider(x + 1); }

//--- check.py
import pathlib
import subprocess
import sys

clang, readelf, root = sys.argv[1:]
base = [clang, '--target=mmix-unknown-linux', '-fPIC', '-O2', '-nostdlib']
for mode in ([], ['-flto=full'], ['-flto=thin'], ['-fno-plt']):
    obj = root + '/use.o'
    subprocess.check_call(base + mode + ['-c', root + '/use.c', '-o', obj])
    for flags in ([], ['now'], ['lazy'], ['now', 'lazy'], ['lazy', 'now']):
        so = root + '/use.so'
        cmd = base + mode + ['-shared', obj, '-o', so, '-Wl,--threads=1']
        subprocess.check_call(cmd + ['-Wl,-z,' + flag for flag in flags])
        text = subprocess.check_output([readelf, '-dr', so], text=True)
        lazy = flags[-1:] == ['lazy']
        assert ('BIND_NOW' in text) == (not lazy), text
        assert text.count('R_MMIX_JUMP_SLOT') == int(lazy and mode != ['-fno-plt']), text
        assert 'R_MMIX_64' in text, text
