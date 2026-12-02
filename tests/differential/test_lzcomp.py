"""LZCompress (0x0064c920, lib\\lzcomp.cpp), the packer the game's saves use, against the original x86.

    .venv/bin/python tests/differential/test_lzcomp.py

Inputs: empty, one and two bytes, runs of one byte, text, random bytes (enough to fill the code table at 12 bits
and clear it more than once), and unpacked packets of a .pak from the install. Compared: the length returned, the
bytes written (and the 3 after them, which it may spill into), the code table and the globals after each; then
each output unpacked again by the port's LZDecomp must give the input back (an empty input gives one byte, 0x01).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import Both  # noqa: E402
from original import ROOT, finish  # noqa: E402

LZCOMPRESS = 0x0064c920
HASHBUF, PREFIX, FREE, MAXCODE, NBITS, BITOFF, K = (0x007d8fc0, 0x007d8fd8, 0x007d8fdc, 0x007d8fe0, 0x007d8fe4,
                                                    0x007d8fe8, 0x007d8fec)
TABLE = 0xc400


def paks():
    found = sorted((ROOT / 'game' / 'install').rglob('*.[pP][aA][kK]'))
    if not found:
        raise SystemExit('no .pak in game/install (docs/game-files.md)')
    return found


def inputs():
    r = random.Random(7)
    yield b''
    yield b'A'
    yield b'AB'
    yield b'\0' * 100_000
    yield b'abcabcabcabcabcabcabd' * 500
    yield (ROOT / 'docs' / 'fastfile.md').read_bytes()
    for n in (3, 17, 255, 256, 511, 4096, 70_000, 300_000):
        yield r.randbytes(n)
    yield bytes(r.choice(b'ab') for _ in range(200_000))
    # Stored (type 0) packets of a .pak, as they are.
    data = paks()[0].read_bytes()
    count = (struct.unpack_from('<I', data, 4)[0] >> 2) - 2
    table = struct.unpack_from(f'<{count}I', data, 8)
    took = 0
    for i in range(count - 1):
        a, b = table[i], table[i + 1]
        if a >> 29 == 0 and (b & 0x1fffffff) > (a & 0x1fffffff) and took < 40:
            took += 1
            yield data[a & 0x1fffffff:b & 0x1fffffff]


def main():
    b = Both()
    o, p = b.o, b.probe
    p.probe_lzcompress.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_uint32]
    p.probe_lzcompress.restype = ctypes.c_int32
    p.probe_lzc_state.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_uint32)]
    p.probe_lzdecomp.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_uint32]
    p.probe_lzdecomp.restype = ctypes.c_int32
    o.u32(HASHBUF, o.alloc(TABLE))  # its table, as if allocated by an earlier call: below the inputs' memory
    mark = o.heap_next
    count = total = 0
    for data in inputs():
        o.heap_next = mark
        n = len(data)
        src, dst = o.alloc(n + 4), o.alloc(2 * n + 64)
        o.write(src, data)
        o.write(dst, b'\xcd' * (2 * n + 64))
        pdst = ctypes.create_string_buffer(b'\xcd' * (2 * n + 64), 2 * n + 64)
        a = b.call(LZCOMPRESS, args=(dst, src, n))
        c = p.probe_lzcompress(pdst, data, n)
        what = f'input {count} ({n} bytes)'
        if a != c:
            finish(False, f'FAIL: {what}: original returned {a}, port {c}')
        out = o.read(dst, a + 3)
        if out != pdst.raw[:a + 3]:
            at = next(i for i in range(a + 3) if out[i] != pdst.raw[i])
            finish(False, f'FAIL: {what}: the output differs from byte {at} of {a}')
        table = ctypes.create_string_buffer(TABLE)
        state = (ctypes.c_uint32 * 6)()
        p.probe_lzc_state(table, state)
        orig = [o.r32(x) for x in (PREFIX, FREE, MAXCODE, NBITS, BITOFF)] + [o.read(K, 1)[0]]
        if orig != list(state):
            finish(False, f'FAIL: {what}: globals (prefix, free, max, bits, offset, K) original {orig}, port '
                          f'{list(state)}')
        if o.read(o.r32(HASHBUF), TABLE) != table.raw:
            finish(False, f'FAIL: {what}: the code table differs')
        back = ctypes.create_string_buffer(n + 16)
        m = p.probe_lzdecomp(back, pdst.raw[:a], a)
        want = data if n else b'\x01'  # nothing packs as the code 1 (docs/fastfile.md)
        if m != len(want) or back.raw[:m] != want:
            finish(False, f'FAIL: {what}: unpacking it again gave {m} bytes, not the input')
        count += 1
        total += n
    finish(True, f'ok: {count} inputs, {total} bytes packed as the original, and unpacked back')


if __name__ == '__main__':
    main()
