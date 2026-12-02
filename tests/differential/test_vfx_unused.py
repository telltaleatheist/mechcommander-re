"""The VFX routines nothing in the game calls (vfxa.asm: never called, preserved) on both sides, against the original
x86 (docs/vfx.md, "Never called").

    .venv/bin/python tests/differential/test_vfx_unused.py [calls]

- VFX_rectangle_hash: random rectangles in random panes (across the window's edges, inside out), the whole window
  compared after each (FIX (A): the one pixel past the window the original may write is dropped).
- VFX_shape_visible_rectangle and VFX_shape_palette_list: the game's shape tables (test_vfx_shapes.py's), every
  shape of the first ones at random places, each flag. The game's shapes all share one palette offset, so
  palette_list also runs on made-up tables of a few to many palettes, with and without a list; an empty table is
  the port's alone (the original's count runs on: 1, as VFX_shape_list).
- VFX_pixel_fade: dissolves between two windows, a few pixels a call, carried on from the seed each call returns, the
  target window compared after each. The original is called only when some pixel past the corner lies in both panes;
  otherwise it never returns (FIX (A): the port stops after a cycle), and the port is checked to return. The same
  for a seed wider than the register that falls to 0 as it shifts down (0 stays 0): the port must return 0.
- VFX_window_fade: windows of a few colors faded to random palettes, the driver's DAC reads, writes and vertical
  blank waits stood in for on both sides and recorded; the records and the step counters (set to the same bytes
  first, as they carry over between calls) must match. With no driver the port does nothing (FIX (A)).
- VFX_color_scan: panes inside their window, with and without a list.
- VFX_register_driver and VFX_driver_name: the name, cut at 68 letters in the port (FIX (A)).
"""
import ctypes
import os
import random
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import scratch  # noqa: E402
from original import finish  # noqa: E402
from test_vfx_shapes import PAD, tables  # noqa: E402
from vfx import I32, P, U32, Table, Vfx, s32, stale_tables  # noqa: E402

RECT_HASH, VISIBLE, PALETTE_LIST = 0x0076d7ff, 0x0076efd9, 0x007720e0
PIXEL_FADE, WINDOW_FADE, COLOR_SCAN = 0x007721be, 0x00772435, 0x007725b9
REGISTER, DRIVER_NAME = 0x0076cc2d, 0x0076cc04
DAC_COUNTERS = 0x007a9645
SIGNATURES = {
    'probe_vfx_rectangle_hash': ([I32] * 6, I32),
    'probe_vfx_visible_rectangle': ([P, I32, I32, I32, I32, ctypes.POINTER(I32)], I32),
    'probe_vfx_palette_list': ([P, ctypes.POINTER(U32)], I32),
    'probe_vfx_pixel_fade': ([I32, I32, I32, U32], U32),
    'probe_vfx_color_scan': ([I32, ctypes.POINTER(U32)], I32),
    'probe_vfx_driver': ([I32, ctypes.c_char_p], None),
    'probe_vfx_driver_name': ([], ctypes.c_char_p),
    'probe_vfx_driver_log': ([], ctypes.c_char_p),
    'probe_vfx_window_fade': ([I32, ctypes.c_char_p, I32], None),
    'probe_vfx_fade_counters': ([], P),
}
NAME = b'A driver for the tests, whose name is long enough to be cut off at 68 letters'


def fail(what):
    finish(False, f'FAIL: {what}')


def main():
    calls = int(sys.argv[1]) if len(sys.argv) > 1 else 3000
    v = Vfx(room=0x40000)
    o, p = v.o, v.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    folder = scratch('vfx-unused')
    r = random.Random(32)
    counts = {}

    def count(k, n=1):
        counts[k] = counts.get(k, 0) + n

    def same_window(i, what):
        a, b = v.buffers(i)
        if a != b:
            k = next(j for j in range(len(a)) if a[j] != b[j])
            fail(f'{what}: window {i} differs first at byte {k}: original {a[k]}, port {b[k]}')

    def random_window(i, max_w=200, max_h=120):
        w, h = r.randint(1, max_w), r.randint(1, max_h)
        v.window(i, w, h)
        v.fill(i, bytes(r.randrange(256) for _ in range(w * h)))
        return w, h

    # VFX_rectangle_hash.
    for k in range(calls):
        w, h = random_window(0)
        x0, y0 = r.randint(-20, w + 5), r.randint(-20, h + 5)
        pane = (x0, y0, x0 + r.randint(-5, w + 20), y0 + r.randint(-5, h + 20))
        v.pane(0, 0, *pane)
        rect = [r.randint(-30, w + 30), r.randint(-30, h + 30)]
        rect += [rect[0] + r.choice((0, 1, 2, r.randint(-3, w))), rect[1] + r.choice((0, 1, r.randint(-3, h)))]
        color = r.randrange(256)
        a = v.call(RECT_HASH, v.panes[0], *rect, color)
        c = p.probe_vfx_rectangle_hash(0, *rect, color)
        if a != c:
            fail(f'rectangle_hash {rect} in {pane} of {w}x{h}: original {a}, port {c}')
        same_window(0, f'rectangle_hash {rect} in {pane} of {w}x{h}')
        count('rectangle_hash')

    # VFX_shape_visible_rectangle and VFX_shape_palette_list on the game's tables.
    otable = o.alloc(4 << 20)
    orect = o.alloc(16)
    olist = o.alloc(4 * 0x10000)
    for name, t in tables(p, 300):
        n = struct.unpack_from('<I', t, 4)[0]
        # The port's table is exactly its size, registered (FIX (A): 0 past it); the original's has zeros after it.
        o.write(otable, t + bytes(PAD))
        table = Table(p, t)
        pt = table.buf
        if n:
            a = v.call(PALETTE_LIST, otable, olist)
            plist = (U32 * max(n, 1))()
            c = p.probe_vfx_palette_list(pt, plist)
            if a != c or o.read(olist, 4 * a) != bytes(plist)[:4 * a]:
                fail(f'palette_list {name}: original {a}, port {c}')
            count('palette_list')
        for s in range(n):
            if struct.unpack_from('<I', t, 8 + 8 * s)[0] + 0x18 > len(t) + PAD:
                continue
            x, y, flags = r.randint(-300, 300), r.randint(-300, 300), r.randrange(4)
            o.write(orect, bytes(16))
            a = v.call(VISIBLE, otable, s, x, y, flags, orect)
            rect = (I32 * 4)()
            c = p.probe_vfx_visible_rectangle(pt, s, x, y, flags, rect)
            orig = list(struct.unpack('<4i', o.read(orect, 16)))
            if a != c or orig != list(rect):
                fail(f'visible_rectangle {name} shape {s} at ({x}, {y}) flags {flags}: original {orig}, '
                     f'port {list(rect)}')
            count('visible_rectangle')
        table.forget()

    # VFX_shape_palette_list on made-up tables (the game's shapes all share one palette offset).
    for k in range(calls):
        n = r.choice((1, 2, 3, r.randint(1, 300)))
        offsets = [r.randrange(1 << 32) for _ in range(r.choice((1, 2, 5, 50)))]
        t = struct.pack('<4sI', b'1.10', n) + b''.join(struct.pack('<II', 0, r.choice(offsets)) for _ in range(n))
        o.write(otable, t)
        a = v.call(PALETTE_LIST, otable, olist if k % 4 else 0)
        plist = (U32 * n)()
        with Table(p, t) as pt:
            c = p.probe_vfx_palette_list(pt, plist if k % 4 else None)
        if a != c or (k % 4 and o.read(olist, 4 * a) != bytes(plist)[:4 * a]):
            fail(f'palette_list of {n} shapes, {len(set(offsets))} palettes: original {a}, port {c}')
        count('palette_list')
    # An empty table: the port's alone (the original's count runs from 0 through 2^32), one entry.
    plist = (U32 * 2)()
    with Table(p, struct.pack('<4sI', b'1.10', 0)) as pt:
        if p.probe_vfx_palette_list(pt, plist) != 1 or plist[0] != 0:
            fail('palette_list of an empty table')
    if stale_tables(p):
        fail(f'{stale_tables(p)} tables registered over ones never forgotten')

    # VFX_pixel_fade.
    def clipped(pane, w, h):
        return max(pane[0], 0), max(pane[1], 0), min(pane[2], w - 1), min(pane[3], h - 1)

    def drawable(sp, sw, sh, tp, tw, th):
        sc, tc = clipped(sp, sw, sh), clipped(tp, tw, th)
        if sc[2] < sc[0] or sc[3] < sc[1] or tc[2] < tc[0] or tc[3] < tc[1]:
            return True  # -1 or -2 before anything
        mw = min(sp[2] - sp[0] + 1, tp[2] - tp[0] + 1)
        mh = min(sp[3] - sp[1] + 1, tp[3] - tp[1] + 1)
        xs = [x for x in range(mw) if sc[0] <= x + sp[0] <= sc[2] and tc[0] <= x + tp[0] <= tc[2]]
        ys = [y for y in range(mh) if sc[1] <= y + sp[1] <= sc[3] and tc[1] <= y + tp[1] <= tc[3]]
        return any((x, y) != (0, 0) for x in xs[:2] for y in ys[:2])

    TAPS = {2: 3, 3: 6, 4: 0xc, 5: 0x14, 6: 0x30, 7: 0x60, 8: 0xb8, 9: 0x110, 10: 0x240, 11: 0x500, 12: 0xca0,
            13: 0x1b00, 14: 0x3500, 15: 0x6000, 16: 0xb400, 17: 0x12000, 18: 0x20400, 19: 0x72000}

    def falls_to_zero(sp, tp, seed):
        """Whether a seed wider than the register reaches 0 (where it stays: the original never returns) before it
        comes down into the register's range."""
        mh = min(sp[3] - sp[1] + 1, tp[3] - tp[1] + 1)
        mw = min(sp[2] - sp[0] + 1, tp[2] - tp[0] + 1)
        bits = mh.bit_length() + mw.bit_length()
        while seed >= 1 << bits:
            carry = seed & 1
            seed >>= 1
            if carry:
                seed ^= TAPS[bits]
        return seed == 0

    fades = stuck = zeros = 0
    for k in range(calls // 10):
        sw, sh = random_window(0, 120, 80)
        tw, th = random_window(1, 120, 80)
        sp = (r.randint(-10, sw), r.randint(-10, sh))
        sp += (sp[0] + r.randint(0, sw + 10), sp[1] + r.randint(0, sh + 10))
        tp = (r.randint(-10, tw), r.randint(-10, th))
        tp += (tp[0] + r.randint(0, tw + 10), tp[1] + r.randint(0, th + 10))
        v.pane(0, 0, *sp)
        v.pane(1, 1, *tp)
        safe = drawable(sp, sw, sh, tp, tw, th)
        stuck += not safe
        seed = r.choice((0, 0, r.randrange(1, 1 << 16)))
        for step in range(r.randint(1, 30)):
            n = r.choice((0, 1, 5, r.randint(0, 400), r.randint(0, 20000)))
            c = s32(p.probe_vfx_pixel_fade(0, 1, n, seed))
            if safe and seed > 1 and falls_to_zero(sp, tp, seed):
                # The port's guard ends the call with the register at 0 (FIX (A)); the original goes round forever.
                if c != 0:
                    fail(f'pixel_fade {sp} to {tp} from {seed:#x}, which falls to 0: the port returned {c:#x}')
                zeros += 1
                break
            if safe:
                a = v.call(PIXEL_FADE, v.panes[0], v.panes[1], n, seed, count=2_000_000_000)
                if a != c:
                    fail(f'pixel_fade {sp} of {sw}x{sh} to {tp} of {tw}x{th}, {n} from {seed:#x}: original {a:#x}, '
                         f'port {c:#x}')
                same_window(1, f'pixel_fade {sp} to {tp}, {n} from {seed:#x}')
                fades += 1
            if c < 0 or c == 1:
                break
            seed = c & 0xffffffff

    # VFX_window_fade, with a driver on both sides.
    dac_read_at, dac_write_at, vblank_at = (o.alloc(16) for _ in range(3))
    for at in (dac_read_at, dac_write_at, vblank_at):
        o.write(at, b'\xc3')
    log = []
    dac = bytearray(768)
    o.stub_function(dac_read_at, lambda o: (log.append(f'r{s32(o.arg(0))} '),
                                            o.write(o.arg(1), bytes(dac[3 * (o.arg(0) & 0xff):][:3])))[0] and 0)
    o.stub_function(dac_write_at, lambda o: log.append('w%d %d,%d,%d ' % ((s32(o.arg(0)),) + tuple(
        o.read(o.arg(1), 3)))) and 0)
    o.stub_function(vblank_at, lambda o: log.append('v ') and 0)
    odriver = o.alloc(52)
    ot = o.alloc(768)
    oname = o.alloc(len(NAME) + 1)
    o.write(oname, NAME + b'\0')
    describe_at = o.alloc(16)
    o.write(describe_at, b'\xc3')
    o.stub_function(describe_at, lambda o: oname)
    slots = [describe_at] + [0] * 4 + [vblank_at, 0, 0, dac_read_at, dac_write_at, 0, 0, 0]
    o.write(odriver, struct.pack('<13I', *slots))
    v.call(REGISTER, odriver)
    if o.read(0x007a80cc, 52) != o.read(odriver, 52):
        fail('register_driver: the table differs')
    for k in range(calls // 20):
        dac[:] = bytes(r.randrange(64) for _ in range(768))
        p.probe_vfx_driver(1, bytes(dac))
        w, h = r.randint(1, 60), r.randint(1, 40)
        colors = [r.randrange(256) for _ in range(r.choice((1, 2, 5, 20)))]
        v.window(0, w, h)
        v.fill(0, bytes(r.choice(colors) for _ in range(w * h)))
        target = bytes(r.randrange(64) if r.random() < 0.9 else r.randrange(256) for _ in range(768))
        counters = bytes(r.randrange(256) for _ in range(768))
        o.write(DAC_COUNTERS, counters)
        ctypes.memmove(p.probe_vfx_fade_counters(), counters, 768)
        intervals = r.choice((0, 1, 0x8000, 0x10000, 0x18000, r.randint(0, 0x40000)))
        # The original stops on a divide error when the rate passes 32 bits (FIX (bug) in the port): not called.
        def i8(x):
            return x - 256 if x & 0x80 else x
        most = 0
        for c in set(colors):
            for e in range(3):
                f, g = i8(dac[3 * c + e]), i8(target[3 * c + e])
                d = (f - g) & 0xff if f >= g else (g - f) & 0xff
                most = max(most, i8(d))
        if most and intervals >> 16 >= most:
            count('window_fade overflows skipped')
            continue
        o.write(ot, target)
        log.clear()
        v.call(WINDOW_FADE, v.windows[0], ot, intervals, count=2_000_000_000)
        p.probe_vfx_window_fade(0, target, intervals)
        orig, port = ''.join(log), p.probe_vfx_driver_log().decode()
        if orig != port:
            k2 = next((j for j in range(min(len(orig), len(port))) if orig[j] != port[j]), min(len(orig), len(port)))
            fail(f'window_fade {w}x{h}, {len(colors)} colors, {intervals:#x}: driver calls differ at {k2}: '
                 f'original {orig[k2:k2 + 60]!r}, port {port[k2:k2 + 60]!r}')
        if o.read(DAC_COUNTERS, 768) != ctypes.string_at(p.probe_vfx_fade_counters(), 768):
            fail(f'window_fade {w}x{h}: the step counters differ')
        count('window_fade')
        count('driver calls', orig.count(' '))
    # No driver: the port does nothing (the original calls through a null pointer).
    p.probe_vfx_driver(0, bytes(768))
    p.probe_vfx_window_fade(0, bytes(768), 0x10000)
    if p.probe_vfx_driver_log():
        fail('window_fade with no driver called something')
    # The driver's name: the original's in full, the port's cut at 68 letters.
    p.probe_vfx_driver(1, bytes(768))
    name_at = v.call(DRIVER_NAME, odriver) & 0xffffffff
    oname_read = o.read(name_at, len(NAME))
    pname = p.probe_vfx_driver_name()
    if oname_read != NAME or pname != NAME[:68]:
        fail(f'driver_name: original {oname_read!r}, port {pname!r}')

    # VFX_color_scan.
    for k in range(calls):
        w, h = r.randint(1, 120), r.randint(1, 60)
        colors = [r.randrange(256) for _ in range(r.choice((1, 3, 30, 256)))]
        v.window(0, w, h)
        v.fill(0, bytes(r.choice(colors) for _ in range(w * h)))
        x0, y0 = r.randrange(w), r.randrange(h)
        pane = (x0, y0, r.randrange(w), r.randrange(h))  # inside the window, either way round
        v.pane(0, 0, *pane)
        with_list = k % 3 != 0
        a = v.call(COLOR_SCAN, v.panes[0], olist if with_list else 0)
        plist = (U32 * 256)()
        c = p.probe_vfx_color_scan(0, plist if with_list else None)
        if a != c or (with_list and o.read(olist, 4 * a) != bytes(plist)[:4 * a]):
            fail(f'color_scan {pane} of {w}x{h}: original {a}, port {c}')
        count('color_scan')

    os.chdir(folder.parent)
    shutil.rmtree(folder, ignore_errors=True)
    done = ', '.join(f'{n:,} {k}' for k, n in sorted(counts.items()))
    finish(True, f'ok: {done}, {fades:,} pixel_fade calls the same as the original ({stuck:,} pairs of panes '
                 f'with no pixel to draw, and {zeros:,} seeds that fall to 0, the port\'s alone); register_driver '
                 f'and driver_name')


if __name__ == '__main__':
    main()
