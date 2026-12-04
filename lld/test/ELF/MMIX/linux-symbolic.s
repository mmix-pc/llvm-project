# REQUIRES: mmix
# RUN: split-file %s %t
# RUN: llvm-mc -triple=mmix-unknown-linux -filetype=obj %t/input.s -o %t/input.o
# RUN: ld.lld -m elf64mmix_linux -shared %t/input.o -o %t/plain.so
# RUN: ld.lld -m elf64mmix_linux -shared -Bsymbolic %t/input.o -o %t/all.so
# RUN: ld.lld -m elf64mmix_linux -shared -Bsymbolic-functions %t/input.o -o %t/functions.so
# RUN: ld.lld -m elf64mmix_linux -shared -Bsymbolic-non-weak %t/input.o -o %t/strong.so
# RUN: ld.lld -m elf64mmix_linux -shared -Bsymbolic-non-weak-functions %t/input.o -o %t/strong-functions.so
# RUN: ld.lld -m elf64mmix_linux -shared -Bsymbolic -Bno-symbolic %t/input.o -o %t/reset.so
# RUN: %python %t/check.py %t
# RUN: ld.lld -m elf64mmix_linux -shared %t/input.o %t/all.so -o %t/consumer.so
# RUN: ld.lld -m elf64mmix_linux -shared %t/input.o %t/legacy.so -o %t/legacy-consumer.so

#--- input.s
.text
.globl function
.type function,@function
function: POP 0,0
.weak weak_function
.type weak_function,@function
weak_function: POP 0,0
.data
.p2align 3
.globl data
.type data,@object
data: .quad 1
.weak weak_data
.type weak_data,@object
weak_data: .quad 2
.section .refs,"a",@progbits
.p2align 3
.mmix_got_pc64 function
.mmix_got_pc64 weak_function
.mmix_got_pc64 data
.mmix_got_pc64 weak_data
.mmix_got_pc64 imported
.section .data.rel.ro,"aw",@progbits
.p2align 3
.quad function
.quad weak_function
.quad data
.quad weak_data
.quad imported

#--- check.py
import collections
from pathlib import Path
import struct
import sys

root = Path(sys.argv[1])
expected = {
    "plain": {"function", "weak_function", "data", "weak_data", "imported"},
    "all": {"imported"},
    "functions": {"data", "weak_data", "imported"},
    "strong": {"weak_function", "weak_data", "imported"},
    "strong-functions": {"weak_function", "data", "weak_data", "imported"},
    "reset": {"function", "weak_function", "data", "weak_data", "imported"},
}
for mode, names in expected.items():
    b = bytearray((root / (mode + ".so")).read_bytes())
    phoff = struct.unpack_from(">Q", b, 32)[0]
    phsize, phnum = struct.unpack_from(">HH", b, 54)
    ph = [struct.unpack_from(">II6Q", b, phoff + i * phsize) for i in range(phnum)]
    def offset(va):
        for p in ph:
            if p[0] == 1 and p[3] <= va < p[3] + p[5]:
                return p[2] + va - p[3]
        raise AssertionError("unmapped address")
    d = next(p for p in ph if p[0] == 2)
    tags = {}
    positions = {}
    for pos in range(d[2], d[2] + d[5], 16):
        tag, val = struct.unpack_from(">QQ", b, pos)
        if tag == 0:
            break
        tags[tag] = val
        positions[tag] = pos
    assert bool(tags.get(30, 0) & 2) == (mode == "all")
    st = offset(tags[5])
    sy = offset(tags[6])
    def name(index):
        n = struct.unpack_from(">I", b, sy + index * 24)[0]
        return b[st + n:b.index(0, st + n)].decode()
    refs = collections.Counter()
    relative = 0
    for pos in range(offset(tags[7]), offset(tags[7]) + tags[8], 24):
        _, info, _ = struct.unpack_from(">QQQ", b, pos)
        index, kind = info >> 32, info & 0xffffffff
        if kind == 41:
            assert index == 0
            relative += 1
        else:
            assert kind in (5, 42)
            refs[name(index)] += 1
    assert refs == collections.Counter({n: 2 for n in names}), (mode, refs)
    assert relative == 2 * (5 - len(names)), (mode, relative)
    if mode == "all":
        # A DSO using the older equivalent tag is also an admitted link input.
        struct.pack_into(">QQ", b, positions[30], 16, 0)
        (root / "legacy.so").write_bytes(b)
