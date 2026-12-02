"""The original's sprite encoder (Vfx\\encode_vfx.cpp, VFX_shape_scan: never called, preserved) on both sides,
against the original x86: windows built from stretches that drive each of its states (background, single pixels,
runs of 2 and 3, long runs past its 127 and 255 chunks, literals from a few colors that make near-runs), encoded
through random panes (across the window's edges, inside out, empty, all background) into a buffer and only counted.
The size returned and every byte written must match. Writing a shape, the original crashes on most pictures (the
encoder's own fault, docs/sprites.md): there the port must return, and those are counted. Then the same for vfx.lib's
VFX_shape_scan (0x0076f151, also never called), which the C++ one was copied from: it keeps its place and never
crashes.

    .venv/bin/python tests/differential/test_shape_scan.py [calls]
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from unicorn import UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402
from vfx import I32, P, Vfx, s32  # noqa: E402

SCAN, LIB_SCAN = 0x006b5670, 0x0076f151
W_MAX, H_MAX = 600, 160
OUT = 2 * W_MAX * H_MAX + H_MAX + 0x1000

SIGNATURES = {
    'probe_shape_scan': ([P, I32, I32, I32, I32, I32, I32, I32, I32, I32, P], I32),
    'probe_vfx_shape_scan_lib': ([I32, I32, I32, I32, P], I32),
}


def picture(r, width, height, background):
    out = bytearray()
    colors = [r.randrange(256) for _ in range(3)]
    while len(out) < width * height:
        kind = r.randrange(7)
        if kind == 0:
            out += bytes([background]) * r.choice((1, 2, 3, r.randint(1, 600)))
        elif kind == 1:
            out += bytes([r.choice(colors)])
        elif kind == 2:
            out += bytes([r.choice(colors)]) * r.choice((2, 3, 4))
        elif kind == 3:
            out += bytes([r.randrange(256)]) * r.choice((126, 127, 128, 254, 255, 256, r.randint(1, 500)))
        elif kind == 4:
            out += bytes(r.choice(colors + [background]) for _ in range(r.randint(1, 40)))
        elif kind == 5:
            out += bytes(r.randrange(256) for _ in range(r.randint(1, 300)))
        else:
            a, b = r.choice(colors), r.choice(colors)
            out += bytes((a, b, b, a, a, a, b))[:r.randint(1, 7)]
    return bytes(out[:width * height])


def main():
    calls = int(sys.argv[1]) if len(sys.argv) > 1 else 600
    v = Vfx(room=W_MAX * H_MAX)
    o, p = v.o, v.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    oout = o.alloc(OUT)
    pout = ctypes.create_string_buffer(OUT)
    lines = []
    for lib in (False, True):
        r = random.Random(32)
        lines.append(scans(v, o, p, oout, pout, r, calls, lib))
    finish(True, 'ok: ' + '; '.join(lines))


def scans(v, o, p, oout, pout, r, calls, lib):
    total, sizes, crashes = 0, 0, 0
    for i in range(calls):
        width, height = r.choice((r.randint(1, W_MAX), r.randint(1, 20))), r.randint(1, H_MAX)
        background = r.choice((0, 255, r.randrange(256)))
        v.window(0, width, height)
        if i % 50 == 0:
            v.fill(0, bytes([background]) * (width * height))  # nothing to find
        else:
            v.fill(0, picture(r, width, height, background))
        x0, y0 = r.randint(-20, width + 5), r.randint(-20, height + 5)
        pane = (x0, y0, x0 + r.randint(-10, width + 20), y0 + r.randint(-10, height + 20))
        if i % 7 == 0:
            pane = (0, 0, width - 1, height - 1)
        x, y = r.randint(-200, 200), r.randint(-200, 200)
        to = i % 4 != 3  # a quarter only count
        o.write(oout, bytes(0x40))
        ctypes.memset(pout, 0, 0x40)
        v.pane(0, 0, *pane)
        if lib:
            c = p.probe_vfx_shape_scan_lib(0, background, x, y, pout if to else None)
        else:
            c = p.probe_shape_scan(v.pbuf[0], width - 1, height - 1, *pane, background, x, y, pout if to else None)
        what = f'{"vfx.lib " if lib else ""}call {i}: {width} by {height}, background {background}, pane {pane}, at ({x}, {y})'
        try:
            a = v.call(LIB_SCAN if lib else SCAN, v.panes[0], background, x, y, oout if to else 0, count=500_000_000)
        except UcError:
            # Only the literal copy may fault (0x006b5d74, about 4 GB), and only when writing.
            eip = o.uc.reg_read(UC_X86_REG_EIP)
            if eip != 0x006b5d74 or not to or lib:
                finish(False, f'FAIL: {what}: the original faulted at {eip:#x}')
            crashes += 1
            continue
        if a != c:
            finish(False, f'FAIL: {what}: returned {c}, the original {a}')
        if to and a > 0:
            oa, pc = o.read(oout, a), pout.raw[:a]
            if oa != pc:
                k = next(j for j in range(a) if oa[j] != pc[j])
                finish(False, f'FAIL: {what}: byte {k} of {a}: original {oa[k]}, port {pc[k]} '
                              f'(header {struct.unpack_from("<6i", oa)} / {struct.unpack_from("<6i", pc)})')
        total += 1
        sizes += max(a, 0)
    if lib:
        return f'{total:,} vfx.lib scans the same as the original ({sizes:,} bytes of shape)'
    return (f'{total:,} scans the same as the original ({sizes:,} bytes of shape); {crashes:,} where the original '
            f'crashes in its literal copy, the port returning')


if __name__ == '__main__':
    main()
