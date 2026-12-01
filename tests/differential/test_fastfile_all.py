"""Every file in every .fst on the disc, read through FastFile (lib\\ffile.cpp) and LZDecomp (lib\\lzdecomp.cpp)
on both sides, against the original x86: about 94 MB unpacked from 4,748 entries, a few minutes in the emulator.

    .venv/bin/python tests/differential/test_fastfile_all.py

For each archive in the player's install (or disc): open it, then for each entry by its name openFast, sizeFast,
lzSizeFast, readFast of the whole entry, closeFast. Compared: every result and every byte read, the packet buffer's
size (it grows for an entry larger than 512,000 bytes packed) and the archive's fields.
"""
import ctypes
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import (FF_CLOSE, FF_CLOSEFAST, FF_CTOR, FF_LZSIZE, FF_OPEN, FF_OPENFAST, FF_READ, FF_SIZE,  # noqa: E402
                       LZ_PACKET_SIZE, Both, archives)
from original import finish  # noqa: E402
from winfiles import fst_entries  # noqa: E402

BUF = 0x100000


def main():
    b = Both()
    o, p = b.o, b.probe
    buf = o.alloc(BUF)
    pbuf = ctypes.create_string_buffer(BUF)
    names = b.cstr('x' * 260)
    files = total = packed = 0
    for path in sorted(archives().values()):
        ff = o.alloc(0x18)
        b.call(FF_CTOR, ecx=ff)
        orig = b.call(FF_OPEN, ecx=ff, args=(b.cstr(str(path)),))
        pf = p.probe_ff_new()
        port = p.probe_ff_open(pf, str(path).encode('latin-1'))
        if orig != port or orig != 0:
            finish(False, f'FAIL: open {path.name}: original {orig}, port {port}')
        for off, lz, size, name in fst_entries(path):
            what = f'{path.name} {name}'
            o.write(names, name.encode('latin-1') + b'\0')
            i, pi = b.call(FF_OPENFAST, ecx=ff, args=(names,)), p.probe_ff_openfast(pf, name.encode('latin-1'))
            got = [(i, pi), (b.call(FF_SIZE, ecx=ff, args=(i,)), p.probe_ff_size(pf, pi)),
                   (b.call(FF_LZSIZE, ecx=ff, args=(i,)), p.probe_ff_lzsize(pf, pi))]
            o.write(buf, b'\xcd' * (size + 16))
            ctypes.memset(pbuf, 0xcd, size + 16)
            got.append((b.call(FF_READ, ecx=ff, args=(i, buf, size)), p.probe_ff_read(pf, pi, pbuf, size)))
            for k, (a, c) in enumerate(got):
                if a != c:
                    finish(False, f'FAIL: {what}: {("openFast", "sizeFast", "lzSizeFast", "readFast")[k]} '
                                  f'original {a}, port {c}')
            if got[3][0] != size:
                finish(False, f'FAIL: {what}: read {got[3][0]} of {size} bytes on both sides')
            if o.read(buf, size + 16) != pbuf.raw[:size + 16]:
                finish(False, f'FAIL: {what}: the bytes differ')
            b.call(FF_CLOSEFAST, ecx=ff, args=(i,))
            p.probe_ff_closefast(pf, pi)
            files += 1
            total += size
            packed += lz != size
        if b.ff_fields(ff) != b.port_ff_fields(pf):
            finish(False, f'FAIL: {path.name}: fields original {b.ff_fields(ff)}, port {b.port_ff_fields(pf)}')
        b.call(FF_CLOSE, ecx=ff)
        p.probe_ff_close(pf)
        p.probe_ff_delete(pf)
    if o.r32(LZ_PACKET_SIZE) != p.probe_lz_packet_size():
        finish(False, f'FAIL: packet buffer size original {o.r32(LZ_PACKET_SIZE)}, port {p.probe_lz_packet_size()}')
    finish(True, f'ok: {files:,} files ({packed:,} packed), {total:,} bytes, as the original')


if __name__ == '__main__':
    main()
