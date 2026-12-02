"""Every packet of every .pak in the install, read through PacketFile (lib\\Packet.cpp) on both sides, against the
original x86: 61 files, 34,672 packets of types 0, 2 and 7, about 480 MB unpacked; several minutes in the emulator.

    .venv/bin/python tests/differential/test_packetfile_all.py [count]

For each file: open (READ), then for every packet seekPacket, readPacket and readPackedPacket, with the result,
every byte and the fields after each (the getters on the port's side must give the same); every 50th packet also
read through a child File opened on it (File::open(File*), which unpacks the current packet into memory), and
readPacket(-1) for the current one. Then the edges: seekPacket(-1) and past the end, readPacketOffset past the end,
++ and -- at both ends; then close. `count` takes only the first files (for a quick look; the test is all of them).
"""
import ctypes
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32  # noqa: E402
from original import HEAP, ROOT, finish  # noqa: E402
from packfiles import (FILE_CLOSE, FILE_CTOR, FILE_OPEN_CHILD, FILE_READ, LZ_PACKET_SIZE, PAK_CLOSE,  # noqa: E402
                       PAK_CTOR, PAK_DEC, PAK_INC, PAK_OFFSET, PAK_OPEN, PAK_READ, PAK_READ_PACKED, PAK_SEEK, Packs)

READ = 1


def main():
    limit = int(sys.argv[1]) if len(sys.argv) > 1 else None
    paks = sorted((ROOT / 'game' / 'install').rglob('*.[pP][aA][kK]'))
    if not paks:
        raise SystemExit('no .pak in game/install (docs/game-files.md)')
    b = Packs()
    o, p = b.o, b.probe
    o.uc.mem_map(HEAP + 0x1000000, 0x3000000)  # 64 MB of heap: the packets and the growing unpack buffer
    biggest = 0
    for path in paks:
        d = path.read_bytes()
        n = (struct.unpack_from('<I', d, 4)[0] >> 2) - 2
        t = struct.unpack_from(f'<{n}I', d, 8)
        for i, e in enumerate(t):
            end = t[i + 1] & 0x1fffffff if i + 1 < n else len(d)
            size = end - (e & 0x1fffffff)
            biggest = max(biggest, size, struct.unpack_from('<I', d, e & 0x1fffffff)[0] if e >> 29 == 2 else 0)
    room = biggest + 64
    buf = o.alloc(room)
    pbuf = ctypes.create_string_buffer(room)
    child_buf = o.alloc(room)
    pchild_buf = ctypes.create_string_buffer(room)
    ptype = ctypes.c_int32()
    files = packets = total = children = 0

    def same_bytes(what, a, n, pb):
        if o.read(a, n) != ctypes.string_at(pb, n):
            finish(False, f'FAIL: {what}: the bytes differ')

    for path in paks[:limit]:
        rel = path.relative_to(ROOT / 'game' / 'install')
        name = str(path)
        f = o.alloc(0x70)
        b.call(PAK_CTOR, ecx=f)
        pf = p.probe_pak_new()
        a = b.call(PAK_OPEN, ecx=f, args=(b.cstr(name), READ, 50))
        c = p.probe_pak_open(pf, name.encode('latin-1'), READ)
        if a != c:
            finish(False, f'FAIL: {rel}: open: original {a}, port {c}')
        b.compare_pak(f, pf, f'{rel} after open')
        num = s32(o.r32(f + 0x4c))
        for i in range(num):
            what = f'{rel} packet {i}'
            a, c = b.call(PAK_SEEK, ecx=f, args=(i,)), p.probe_pak_seek(pf, i)
            if a != c:
                finish(False, f'FAIL: {what}: seekPacket: original {a}, port {c}')
            b.compare_pak(f, pf, f'{what} after seekPacket')
            a, c = b.call(PAK_READ, ecx=f, args=(i, buf)), p.probe_pak_read(pf, i, pbuf)
            if a != c:
                finish(False, f'FAIL: {what}: readPacket: original {a}, port {c}')
            same_bytes(f'{what} readPacket', buf, max(a, 0), pbuf)
            total += max(a, 0)
            b.compare_pak(f, pf, f'{what} after readPacket')
            a, c = b.call(PAK_READ_PACKED, ecx=f, args=(i, buf)), p.probe_pak_read_packed(pf, i, pbuf)
            if a != c:
                finish(False, f'FAIL: {what}: readPackedPacket: original {a}, port {c}')
            stored = s32(o.r32(f + 0x54))
            if s32(o.r32(f + 0x5c)) == 2:  # it reads the stored bytes and returns 0: compare what is in the file
                stored = min(stored, path.stat().st_size - (s32(o.r32(f + 0x58)) + 4))
                same_bytes(f'{what} readPackedPacket', buf, max(stored, 0), pbuf)
            else:
                same_bytes(f'{what} readPackedPacket', buf, max(a, 0), pbuf)
            b.compare_pak(f, pf, f'{what} after readPackedPacket')
            if i % 50 == 0:
                # The current packet again (-1), then a child File on it: unpacked into memory, then read.
                a, c = b.call(PAK_READ, ecx=f, args=(0xffffffff, buf)), p.probe_pak_read(pf, -1, pbuf)
                if a != c:
                    finish(False, f'FAIL: {what}: readPacket(-1): original {a}, port {c}')
                same_bytes(f'{what} readPacket(-1)', buf, max(a, 0), pbuf)
                size = s32(o.r32(f + 0x60))
                ch = o.alloc(0x50)
                b.call(FILE_CTOR, ecx=ch)
                pch = p.probe_file_new()
                a = b.call(FILE_OPEN_CHILD, ecx=ch, args=(f, size & 0xffffffff, 0xffffffff))
                c = p.probe_file_open_child(pch, pf, size & 0xffffffff, -1)
                if a != c:
                    finish(False, f'FAIL: {what}: a child File: open: original {a}, port {c}')
                if a == 0:
                    n = max(size, 0)
                    a, c = b.call(FILE_READ, ecx=ch, args=(child_buf, n)), p.probe_file_read(pch, pchild_buf, n)
                    if a != c:
                        finish(False, f'FAIL: {what}: a child File: read: original {a}, port {c}')
                    same_bytes(f'{what} child read', child_buf, max(a, 0), pchild_buf)
                    children += 1
                b.call(FILE_CLOSE, ecx=ch)
                p.probe_file_close(pch)
                p.probe_file_delete(pch)
                b.compare_pak(f, pf, f'{what} after the child')
            packets += 1
        # The edges. Past the end, seekPacket keeps the last packet's type and, for a packed one, reads its size
        # at the file's end: the original's readLong then returns what its stack held (the port's, 0), so the
        # unpacked size isn't compared there. readPacketOffset(-1) reads before the table in the original
        # (FIX (bug)): not compared.
        for i in (-1, num, num + 1):
            a, c = b.call(PAK_SEEK, ecx=f, args=(i & 0xffffffff,)), p.probe_pak_seek(pf, i)
            if a != c:
                finish(False, f'FAIL: {rel}: seekPacket({i}): original {a}, port {c}')
            b.compare_pak(f, pf, f'{rel} after seekPacket({i})', skip=(5,) if i >= num else ())
            if i < 0:
                continue
            slot = o.alloc(4)
            o.u32(slot, 0x55555555)
            ptype.value = 0x55555555
            a = b.call(PAK_OFFSET, ecx=f, args=(i & 0xffffffff, slot))
            c = s32(p.probe_pak_offset(pf, i, ctypes.byref(ptype)))
            if (a, s32(o.r32(slot))) != (c, ptype.value):
                finish(False, f'FAIL: {rel}: readPacketOffset({i}): original {a} type {s32(o.r32(slot))}, '
                              f'port {c} type {ptype.value}')
        # -- and ++ at both ends: from the first packet down, from the last up (each stays there).
        for start, step in ((0, PAK_DEC), (0, PAK_DEC), (max(num - 2, 0), PAK_INC), (max(num - 1, 0), PAK_INC)):
            b.call(PAK_SEEK, ecx=f, args=(start,))
            p.probe_pak_seek(pf, start)
            b.call(step, ecx=f)
            p.probe_pak_step(pf, 1 if step == PAK_INC else 0)
            b.compare_pak(f, pf, f'{rel} after {"++" if step == PAK_INC else "--"} from {start}')
        b.call(PAK_CLOSE, ecx=f)
        p.probe_pak_close(pf)
        b.compare_pak(f, pf, f'{rel} after close')
        p.probe_pak_delete(pf)
        if o.r32(LZ_PACKET_SIZE) != p.probe_lz_packet_buffer_size():
            finish(False, f'FAIL: {rel}: the unpack buffer\'s size: original {o.r32(LZ_PACKET_SIZE)}, port '
                          f'{p.probe_lz_packet_buffer_size()}')
        files += 1
    finish(True, f'ok: {files} packet files, {packets} packets ({total} bytes unpacked) and {children} child files '
                 f'read as the original')


if __name__ == '__main__':
    main()
