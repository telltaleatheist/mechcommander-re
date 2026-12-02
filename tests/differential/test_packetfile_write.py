"""Writing packet files (lib\\Packet.cpp), as the game's saves do, against the original x86.

    .venv/bin/python tests/differential/test_packetfile_write.py

Each side makes its own file in its own folder: create, reserve (with and without a checksum), then writePacket of
types 0, 2 and 7 (7 packs only when that is smaller), with text, runs and random bytes, packets left unwritten
(the gaps atClose mends), a packet written twice, and out-of-range packets; then close. The two files must be the
same bytes, and every call's result the same. Each file is then opened again (READ, which checks the checksum),
every packet read on both sides; then opened RDWRITE and a stored packet overwritten in place (writePacket with
two arguments), which refuses a packed one; and last insertPacket, which rebuilds the file through a temporary
file in the current folder, both in place and past the end.
"""
import ctypes
import os
import random
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32, scratch  # noqa: E402
from original import finish  # noqa: E402
from packfiles import (PAK_CLOSE, PAK_CREATE, PAK_CTOR, PAK_INSERT, PAK_OPEN, PAK_READ, PAK_RESERVE,  # noqa: E402
                       PAK_WRITE, PAK_WRITE_IN_PLACE, Packs)

READ, RDWRITE = 1, 5


def payloads():
    r = random.Random(3)
    text = b'Every packet of a save is one of these, written as the original writes it.\r\n' * 40
    return [
        (0, text), (2, text), (7, text), (7, r.randbytes(3000)), (2, r.randbytes(500)), (0, b''), (7, b'x'),
        (2, b'\0' * 50000), (0, r.randbytes(7)), (7, bytes(range(256)) * 30),
    ]


def main():
    b = Packs()
    o, p = b.o, b.probe
    folder = scratch('test_packetfile_write')
    (folder / 'orig').mkdir()
    (folder / 'port').mkdir()
    buf = o.alloc(0x40000)
    pbuf = ctypes.create_string_buffer(0x40000)
    calls = 0

    def both(what, a, c):
        nonlocal calls
        calls += 1
        if a != c:
            finish(False, f'FAIL: {what}: original {a}, port {c}')

    def same_files(what, name):
        a, c = (folder / 'orig' / name).read_bytes(), (folder / 'port' / name).read_bytes()
        if a != c:
            at = next((i for i in range(min(len(a), len(c))) if a[i] != c[i]), min(len(a), len(c)))
            finish(False, f'FAIL: {what}: the files differ from byte {at} ({len(a)} and {len(c)} bytes)')

    def opened(name, mode):
        f = o.alloc(0x70)
        b.call(PAK_CTOR, ecx=f)
        pf = p.probe_pak_new()
        a = b.call(PAK_OPEN, ecx=f, args=(b.cstr(f'orig/{name}'), mode, 50))
        c = p.probe_pak_open(pf, f'port/{name}'.encode(), mode)
        both(f'{name}: open mode {mode}', a, c)
        b.compare_pak(f, pf, f'{name} after open mode {mode}')
        return f, pf

    def close(f, pf, what):
        b.call(PAK_CLOSE, ecx=f)
        p.probe_pak_close(pf)
        b.compare_pak(f, pf, f'{what} after close')

    def read_all(name):
        f, pf = opened(name, READ)
        for i in range(s32(o.r32(f + 0x4c))):
            a, c = b.call(PAK_READ, ecx=f, args=(i, buf)), p.probe_pak_read(pf, i, pbuf)
            both(f'{name}: readPacket({i})', a, c)
            if a > 0 and o.read(buf, a) != ctypes.string_at(pbuf, a):
                finish(False, f'FAIL: {name}: readPacket({i}): the bytes differ')
            b.compare_pak(f, pf, f'{name} after readPacket({i})')
        close(f, pf, name)

    items = payloads()
    for name, checksum, count, order in (('plain.pak', 0, 14, None), ('summed.pak', 1, 12, None),
                                         ('sparse.pak', 0, 20, [19, 3, 0, 7, 3, 12]),
                                         ('full.pak', 0, 6, [0, 1, 2, 3, 4, 5])):
        f = o.alloc(0x70)
        b.call(PAK_CTOR, ecx=f)
        pf = p.probe_pak_new()
        both(f'{name}: create', b.call(PAK_CREATE, ecx=f, args=(b.cstr(f'orig/{name}'),)),
             p.probe_pak_create(pf, f'port/{name}'.encode()))
        b.compare_pak(f, pf, f'{name} after create')
        b.call(PAK_RESERVE, ecx=f, args=(count, checksum))
        p.probe_pak_reserve(pf, count, checksum)
        b.compare_pak(f, pf, f'{name} after reserve')
        b.call(PAK_RESERVE, ecx=f, args=(count + 5, checksum))  # a second reserve does nothing
        p.probe_pak_reserve(pf, count + 5, checksum)
        slots = order or [i for i in range(count) if i % 5 != 4]
        for k, i in enumerate(slots + [-1, count]):
            kind, data = items[k % len(items)]
            o.write(buf, data)
            a = b.call(PAK_WRITE, ecx=f, args=(i & 0xffffffff, buf, len(data), kind))
            c = p.probe_pak_write(pf, i, data, len(data), kind)
            both(f'{name}: writePacket({i}, {len(data)} bytes, type {kind})', a, c)
            b.compare_pak(f, pf, f'{name} after writePacket({i})')
        close(f, pf, name)
        same_files(f'{name} as written', name)
        read_all(name)

        # In place: a stored packet overwritten, a packed one refused.
        f, pf = opened(name, RDWRITE)
        for i in slots[:4]:
            data = bytes(range(97, 123)) * 0x500  # it writes the packet's whole size from the buffer
            o.write(buf, data)
            a = b.call(PAK_WRITE_IN_PLACE, ecx=f, args=(i, buf))
            c = p.probe_pak_write_in_place(pf, i, data)
            both(f'{name}: writePacket({i}) in place', a, c)
            b.compare_pak(f, pf, f'{name} after writePacket({i}) in place')
        close(f, pf, name)
        same_files(f'{name} written in place', name)

    # insertPacket: one packet replaced (opened READ; the temporary file is the same name for both, in this folder,
    # one side after the other). On a file with no empty packet: it packs each again, and an empty one packs to a
    # byte, which its own check stops the game on. Past the end the original reads past its table (docs/packetfile.md):
    # that is checked on the port alone, below.
    for i, kind, data in ((2, 0, b'inserted ' * 300), (4, 2, b'packed in its place ' * 300)):
        f, pf = opened('full.pak', READ)
        o.write(buf, data)
        a = b.call(PAK_INSERT, ecx=f, args=(i, buf, len(data), kind))
        c = p.probe_pak_insert(pf, i, data, len(data), kind)
        both(f'insertPacket({i})', a, c)
        b.compare_pak(f, pf, f'after insertPacket({i})')
        close(f, pf, 'full.pak')
        same_files(f'full.pak after insertPacket({i})', 'full.pak')
        if (folder / 'AF3456AF.788').exists():
            finish(False, 'FAIL: insertPacket left its temporary file')
        read_all('full.pak')

    # The port alone: a packet added past the end (FIX (bug)), every packet then read back.
    before = []
    f = p.probe_pak_new()
    p.probe_pak_open(f, b'port/full.pak', READ)
    for i in range(6):
        n = p.probe_pak_read(f, i, pbuf)
        before.append(ctypes.string_at(pbuf, max(n, 0)))
    data = b'added at the end ' * 300
    if p.probe_pak_insert(f, 6, data, len(data), 2) != 0:
        finish(False, 'FAIL: the port: insertPacket past the end failed')
    p.probe_pak_close(f)
    p.probe_pak_open(f, b'port/full.pak', READ)
    after = []
    for i in range(7):
        n = p.probe_pak_read(f, i, pbuf)
        after.append(ctypes.string_at(pbuf, max(n, 0)))
    p.probe_pak_close(f)
    p.probe_pak_delete(f)
    if after != before + [data]:
        finish(False, 'FAIL: the port: after insertPacket past the end the packets are not the old ones and the new')

    os.chdir(folder.parent)
    shutil.rmtree(folder, ignore_errors=True)
    finish(True, f'ok: 4 packet files written, rewritten in place and rebuilt by insertPacket, the same bytes as the '
                 f'original; {calls} calls with the same results')


if __name__ == '__main__':
    main()
