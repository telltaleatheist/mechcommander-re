"""LZDecomp (0x0064cc80, lib\\lzdecomp.cpp), the packed data files' decompression, against the original x86.

    .venv/bin/python tests/differential/test_lzdecomp.py

Inputs: every 20th packed entry of each .fst in the player's install (or disc), the largest of each, and streams
made here for what the disc's never do: no clear code first, input shorter than 3 bytes, a stream cut short, a
literal of 256 or more after a clear, an end code at once, a table filled to 4,096 codes and cleared. Compared after
every call: the result, the output bytes (and the bytes after them, untouched), and the decoder's globals, the whole
code table included, which carry over from call to call in both.
"""
import ctypes
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import ROOT, Original, finish, load_probe  # noqa: E402
from winfiles import fst_entries  # noqa: E402

LZDECOMP = 0x0064cc80
TABLE, OLD_CHAIN, OLD_SUFFIX = 0x007d8ff4, 0x007dcff4, 0x007dd010
OUT = 0x100000   # output room: the largest entry is 581,984 bytes
GUARD = 64       # bytes after the output that must stay as they were


def archives():
    for d in (ROOT / 'game' / 'install', ROOT / 'game' / 'disc'):
        found = sorted(d.glob('*.FST')) + sorted(d.glob('*.fst'))
        if found:
            return found
    raise SystemExit('test_lzdecomp: no .fst in game/install or game/disc (docs/game-files.md)')


def pack(codes):
    """Codes packed LSB-first at the widths the decoder reads them."""
    out, acc, nbits = bytearray(), 0, 0
    width, mx, free, literal = 9, 0x200, 0x102, False
    for c in codes:
        acc |= c << nbits
        nbits += width
        while nbits >= 8:
            out.append(acc & 0xff)
            acc >>= 8
            nbits -= 8
        if literal:
            literal = False
        elif c == 0x100:
            width, mx, free, literal = 9, 0x200, 0x102, True
        elif c != 0x101:
            free += 1
            if free >= mx and width != 12:
                width, mx = width + 1, mx * 2
    if nbits:
        out.append(acc & 0xff)
    return bytes(out)


def lzw(data, end=True):
    """The codes for data, as the game's packer wrote them: a clear first, a clear when the table is full."""
    codes = [0x100]
    table, free, w = {bytes([i]): i for i in range(256)}, 0x102, b''
    for b in data:
        c = bytes([b])
        if w + c in table:
            w += c
            continue
        if w:
            codes.append(table[w])
            if free < 0x1000:
                table[w + c] = free
                free += 1
            if free == 0x1000:  # the decoder would now hold 0xfff; start again
                codes.append(0x100)
                table, free = {bytes([i]): i for i in range(256)}, 0x102
        w = c
    if w:
        codes.append(table[w])
    if end:
        codes.append(0x101)
    return codes


def made_cases():
    r = random.Random(24)
    text = b'MechCommander packs its data with LZW; the decoder starts at nine bits. ' * 40
    noise = bytes(r.randrange(256) for _ in range(30000))  # fills the table and clears it
    runs = bytes(r.choice(b'ab') for _ in range(5000)) + b'\0' * 3000  # many strings defined as they are used
    yield 'text', pack(lzw(text))
    yield 'noise', pack(lzw(noise))
    yield 'runs', pack(lzw(runs))
    yield 'no end code', pack(lzw(text, end=False))
    yield 'cut short', pack(lzw(noise))[:9000]
    yield 'no clear first', pack([0x41, 0x42, 0x102, 0x104, 0x43, 0x101, 0, 0])
    yield 'end at once', pack([0x101, 0, 0, 0])
    yield 'clear at the end', pack([0x100])
    yield 'big literal', pack([0x100, 0x1ff, 0x41, 0x102, 0x101, 0, 0])
    for n in range(5):
        yield f'{n} bytes', pack(lzw(b'abcabc'))[:n]


def main():
    probe = load_probe()
    probe.probe_lzdecomp.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_uint32]
    probe.probe_lzdecomp.restype = ctypes.c_int32
    probe.probe_lz_state.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_uint32)]
    o = Original()
    src = o.alloc(OUT)
    dst = o.alloc(OUT + GUARD)
    port_out = ctypes.create_string_buffer(OUT + GUARD)
    port_table = ctypes.create_string_buffer(0x4000)
    port_vars = (ctypes.c_uint32 * 6)()

    cases = list(made_cases())
    for path in archives():
        raw = path.read_bytes()
        packed = [(f'{path.name} {name}', raw[off:off + p]) for off, p, size, name in fst_entries(path) if p != size]
        cases += packed[::20]
        cases.append(max(packed, key=lambda c: len(c[1])))

    total = 0
    fill = bytes([0xcd]) * (OUT + GUARD)
    for label, data in cases:
        o.write(dst, fill)
        o.write(src, data + b'\xee' * 4)  # past the input: what the original's last dword read may see
        orig = o.call(LZDECOMP, stack_args=(dst, src, len(data)), count=2_000_000_000)
        orig = orig - (1 << 32) if orig & 0x80000000 else orig
        ctypes.memmove(port_out, fill, OUT + GUARD)
        port = probe.probe_lzdecomp(port_out, data, len(data))
        if orig != port:
            finish(False, f'FAIL: {label}: the original gave {orig} bytes, the port {port}')
        n = max(orig, 0)
        if o.read(dst, n + GUARD) != port_out.raw[:n + GUARD]:
            finish(False, f'FAIL: {label}: the output differs')
        probe.probe_lz_state(port_table, port_vars)
        orig_vars = [o.r32(OLD_CHAIN + 4 * i) for i in range(5)] + [o.read(OLD_SUFFIX, 1)[0]]
        if list(port_vars) != orig_vars:
            finish(False, f'FAIL: {label}: the globals differ: original {orig_vars}, port {list(port_vars)}')
        if o.read(TABLE, 0x4000) != port_table.raw:
            finish(False, f'FAIL: {label}: the code tables differ')
        total += n
    finish(True, f'ok: {len(cases)} streams ({total:,} bytes out) as the original, with its globals and code table')


if __name__ == '__main__':
    main()
