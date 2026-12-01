"""FastFile (0x00644d50-0x006452c0, lib\\ffile.cpp), one packed archive, against the original x86.

    .venv/bin/python tests/differential/test_fastfile.py

Opens MISC.FST and SHAPES.FST (the two with the most entries stored unpacked) on both sides and compares the fields
and every table entry. Then 3,000 random calls on each: openFast by name (case changed, or a name not there),
closeFast, seekFast from 0, 1, 2 and 3 with offsets in range, past it, negative and -1, readFast of stored entries in
part from where seekFast left them and of packed entries whole from 0, tellFast, sizeFast and lzSizeFast, with
indexes out of range and of entries not open. Compared after each call: the result, the bytes read, the fields.
Last, the archives that fail: one missing, a folder, an empty file and one whose table is cut short.
"""
import collections
import random
import shutil
import sys
from pathlib import Path

import ctypes

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import (FF_CLOSE, FF_CLOSEFAST, FF_CTOR, FF_LZSIZE, FF_OPEN, FF_OPENFAST, FF_READ, FF_SEEK,  # noqa: E402
                       FF_SIZE, FF_TELL, Both, archives, scratch)
from original import finish  # noqa: E402
from winfiles import fst_entries  # noqa: E402

BUF = 0x100000


def open_both(b, path):
    o, p = b.o, b.probe
    ff = o.alloc(0x18)
    b.call(FF_CTOR, ecx=ff)
    orig = b.call(FF_OPEN, ecx=ff, args=(b.cstr(str(path)),))
    pf = p.probe_ff_new()
    port = p.probe_ff_open(pf, str(path).encode('latin-1'))
    return ff, pf, orig, port


def check_fields(b, ff, pf, what):
    of, pff = b.ff_fields(ff), b.port_ff_fields(pf)
    if of != pff:
        finish(False, f'FAIL: {what}: fields (count, length, position, table, name, handle) original {of}, port {pff}')


def operations(b, path, seed, count, seen):
    o, p = b.o, b.probe
    entries = fst_entries(path)
    ff, pf, orig, port = open_both(b, path)
    if orig != port or orig != 0:
        finish(False, f'FAIL: open {path.name}: original {orig}, port {port}')
    check_fields(b, ff, pf, f'open {path.name}')
    table = o.r32(ff + 4)
    for i in range(len(entries)):
        mine = ctypes.string_at(p.probe_ff_entry(pf, i), 262)
        if o.read(o.r32(table + 12 * i + 8), 262) != mine:
            finish(False, f'FAIL: {path.name}: table entry {i} differs')
    buf = o.alloc(BUF)
    pbuf = ctypes.create_string_buffer(BUF)
    r = random.Random(seed)
    n = len(entries)
    stored = [i for i, e in enumerate(entries) if e[1] == e[2]]
    for step in range(count):
        kind = r.choice(('open', 'open', 'close', 'seek', 'seek', 'read', 'read', 'tell', 'size', 'lzsize'))
        i = r.choice(stored) if stored and r.random() < 0.5 else r.randrange(n)
        if r.random() < 0.05:
            i = r.choice((-1, n, n + 7, -0x80000000))
        what = f'{path.name} step {step}: {kind} {i}'
        if kind == 'open':
            name = entries[i][3] if 0 <= i < n else 'data\\nothing.here'
            name = ''.join(c.upper() if r.random() < 0.5 else c.lower() for c in name)
            if r.random() < 0.05:
                name = name + 'x'
            orig = b.call(FF_OPENFAST, ecx=ff, args=(b.cstr(name),))
            port = p.probe_ff_openfast(pf, name.encode('latin-1'))
            what += f' {name}'
        elif kind == 'close':
            orig = b.call(FF_CLOSEFAST, ecx=ff, args=(i,)) and 0
            port = p.probe_ff_closefast(pf, i) or 0
        elif kind == 'seek':
            size = entries[i][1] if 0 <= i < n else 100
            frm = r.choice((0, 0, 1, 1, 2, 2, 3))
            off = r.choice((0, 1, size // 2, size - 1, size, size + 1, -1, -size, -size - 1, -size // 3,
                            r.randrange(-2 * size - 2, 2 * size + 2), 0x7fffffff, -0x80000000))
            orig = b.call(FF_SEEK, ecx=ff, args=(i, off & 0xffffffff, frm))
            port = p.probe_ff_seek(pf, i, off, frm)
            what += f' {off} from {frm}'
        elif kind == 'read':
            pos = p.probe_ff_tell(pf, i)
            packed = 0 <= i < n and entries[i][1] != entries[i][2]
            if packed and pos != 0:
                continue  # from anywhere but 0 a packed entry is no stream at all (docs/fastfile.md)
            if 0 <= i < n and not packed:
                left = entries[i][2] - max(pos, 0)
                if pos < 0 or left < 0:
                    continue  # a seek error left the position outside the entry
                size = r.choice((0, 1, left, max(left // 2, 0), r.randrange(left + 1)))
            else:
                size = r.randrange(1, 64)
            o.write(buf, b'\xcd' * 64)
            ctypes.memset(pbuf, 0xcd, 64)
            orig = b.call(FF_READ, ecx=ff, args=(i, buf, size))
            port = p.probe_ff_read(pf, i, pbuf, size)
            n_out = max(orig, 0) if orig >= 0 and orig < BUF else 0
            if orig == port and o.read(buf, n_out + 16) != pbuf.raw[:n_out + 16]:
                finish(False, f'FAIL: {what}: the bytes read differ')
            what += f' {size} bytes'
        elif kind == 'tell':
            orig, port = b.call(FF_TELL, ecx=ff, args=(i,)), p.probe_ff_tell(pf, i)
        elif kind == 'size':
            orig, port = b.call(FF_SIZE, ecx=ff, args=(i,)), p.probe_ff_size(pf, i)
        else:
            orig, port = b.call(FF_LZSIZE, ecx=ff, args=(i,)), p.probe_ff_lzsize(pf, i)
        if orig != port:
            finish(False, f'FAIL: {what}: original {orig}, port {port}')
        check_fields(b, ff, pf, what)
        seen[kind, 'error' if orig < 0 else 'ok'] += 1
    b.call(FF_CLOSE, ecx=ff)
    p.probe_ff_close(pf)
    check_fields(b, ff, pf, f'close {path.name}')
    p.probe_ff_delete(pf)


def failures(b, folder, misc):
    data = misc.read_bytes()
    (folder / 'empty.fst').write_bytes(b'')
    (folder / 'short.fst').write_bytes(data[:4 + 262 + 100])  # three... 64 entries promised, 1.4 there
    (folder / 'count.fst').write_bytes(data[:2])               # half a count
    (folder / 'adir.fst').mkdir()
    for name in ('missing.fst', 'adir.fst', 'empty.fst', 'short.fst', 'count.fst'):
        ff, pf, orig, port = open_both(b, name)
        if orig != port:
            finish(False, f'FAIL: open {name}: original {orig}, port {port}')
        of, pff = b.ff_fields(ff), b.port_ff_fields(pf)
        if name == 'empty.fst':  # the table of no entries: the CRT's malloc(0) gives a block, the C library may not
            of[3] = pff[3]
        if of != pff:
            finish(False, f'FAIL: open {name}: fields original {of}, port {pff}')
        if name == 'short.fst':
            for i in range(64):
                mine = ctypes.string_at(b.probe.probe_ff_entry(pf, i), 262)
                if b.o.read(b.o.r32(b.o.r32(ff + 4) + 12 * i + 8), 262) != mine:
                    finish(False, f'FAIL: short.fst: table entry {i} differs')
        b.call(FF_CLOSE, ecx=ff)
        b.probe.probe_ff_close(pf)
        check_fields(b, ff, pf, f'close {name}')
        b.probe.probe_ff_delete(pf)


def main():
    found = archives()
    b = Both()
    folder = scratch('test_fastfile')
    seen = collections.Counter()
    for k, name in enumerate(('MISC.FST', 'SHAPES.FST')):
        operations(b, found[name], seed=k, count=3000, seen=seen)
    failures(b, folder, found['MISC.FST'])
    shutil.rmtree(folder, ignore_errors=True)
    counts = ', '.join(f'{k} {seen[k, "ok"]}/{seen[k, "error"]}' for k in sorted({k for k, _ in seen}))
    finish(True, f'ok: MISC.FST and SHAPES.FST and 5 archives that fail, as the original (calls fine/refused: {counts})')


if __name__ == '__main__':
    main()
