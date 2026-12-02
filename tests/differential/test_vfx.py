"""The VFX base routines (vfxa.asm: pixels, lines, pane wipes and copies, the shape table helpers) against the
original x86 (docs/vfx.md).

    .venv/bin/python tests/differential/test_vfx.py

Windows of odd sizes and panes inside them, across their edges, wholly outside, empty and reversed, and windows of
no width or height. Thousands of random pixel writes and reads, lines in each mode (a color, a translation table,
a function called for each pixel, whose points are compared in order), wipes, and copies between two windows and
within one (overlapping, in every direction), plain, filled and transparent: after each, the result and both
whole buffers must be the same. A straight line's result is left out: the original's is whatever its stack held.
Where the original's divide faults (a line whose coordinates wrap past 32 bits), the port must draw nothing.
Then 100,000 lines with every coordinate within 2^20, where the original must always return. Then the shape table
helpers on a made-up table with colors.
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
from vfx import Table  # noqa: E402
from vfx import (LINE_DRAW, PANE_COPY, PANE_WIPE, PIXEL_READ, PIXEL_WRITE, SHAPE_BOUNDS, SHAPE_COLORS,  # noqa: E402
                 SHAPE_COUNT, SHAPE_LIST, SHAPE_MINXY, SHAPE_ORIGIN, SHAPE_PALETTE, SHAPE_RESOLUTION,
                 SHAPE_SET_COLORS, U32, Vfx, first_difference)

# line_draw's divides of a distance along the minor axis by the slope, which overflow for wrapped coordinates.
LINE_DIVIDES = {0x0076d05e, 0x0076d0b8, 0x0076d10e, 0x0076d168, 0x0076d1c3, 0x0076d218, 0x0076d271, 0x0076d2c6}
counts = {}


def fail(what):
    finish(False, f'FAIL: {what}')


def same(v, what, width):
    for i in (0, 1):
        a, b = v.buffers(i)
        if a != b:
            fail(f'{what}: window {i} differs, {first_difference(a, b, width[i])}')
    counts[what.split('(')[0]] = counts.get(what.split('(')[0], 0) + 1


def random_pane(r, w, h):
    k = r.random()
    if k < 0.5:  # inside
        x0, y0 = r.randrange(w), r.randrange(h)
        return x0, y0, r.randrange(x0, w), r.randrange(y0, h)
    if k < 0.85:  # across the edges
        x0, y0 = r.randrange(-20, w + 5), r.randrange(-20, h + 5)
        return x0, y0, x0 + r.randrange(-3, w + 30), y0 + r.randrange(-3, h + 30)
    return tuple(r.choice((-1000, -1, 0, 1, w - 1, w, h, 1000, -0x80000000, 0x7fffffff)) for _ in range(4))


def coord(r, size):
    k = r.random()
    if k < 0.7:
        return r.randrange(-size // 2, size + size // 2)
    if k < 0.9:
        return r.randrange(-5000, 5000)
    return r.randrange(-1_000_000, 1_000_000)


def main():
    r = random.Random(27)
    v = Vfx(room=0x10000)
    o, p = v.o, v.probe
    sizes = [(97, 61), (53, 40)]
    width = [97, 53]

    def reset():
        for i in (0, 1):
            v.fill(i, bytes(r.randrange(256) for _ in range(v.size[i])))

    # A translation table and a function for each pixel (mode 2), recording its points.
    xlat = bytes(r.randrange(256) for _ in range(256))
    oxlat = o.alloc(256)
    o.write(oxlat, xlat)
    pxlat = ctypes.create_string_buffer(xlat, 256)
    points = []
    hung = []

    def on_point(o):
        points.append((s32a(o.arg(0)), s32a(o.arg(1))))
        return 0
    cell = o.alloc(4)
    o.stub_import(cell, on_point, 0)
    callback = o.r32(cell)
    out = (ctypes.c_int32 * (2 * 65536))()

    # The edge windows: no width, no height, one column; the routines' first results.
    for x_max, y_max in ((-1, 10), (10, -1), (0, 0), (0x7fffffff, 3), (-5, -5)):
        v.window(0, 1, 1, x_max, y_max)
        v.size[0] = 1
        v.fill(0, b'\x33')
        v.pane(0, 0, 0, 0, 0, 0)
        for what, a, b in (
                ('pixel_write', v.call(PIXEL_WRITE, v.panes[0], 0, 0, 7), p.probe_vfx_pixel_write(0, 0, 0, 7)),
                ('pixel_read', v.call(PIXEL_READ, v.panes[0], 0, 0), p.probe_vfx_pixel_read(0, 0, 0)),
                ('line_draw', v.call(LINE_DRAW, v.panes[0], 0, 0, 1, 1, 0, 9),
                 p.probe_vfx_line_draw(0, 0, 0, 1, 1, 0, 9)),
                ('pane_wipe', v.call(PANE_WIPE, v.panes[0], 5), p.probe_vfx_pane_wipe(0, 5))):
            if a != b:
                fail(f'{what} in a window of x_max {x_max}, y_max {y_max}: original {a}, port {b}')
            if v.buffers(0)[0] != v.buffers(0)[1]:
                fail(f'{what} in a window of x_max {x_max}, y_max {y_max}: the pixel differs')

    for i in (0, 1):
        v.window(i, *sizes[i])
    reset()

    for n in range(200000):
        if n % 500 == 0:
            reset()
            for i in range(4):
                win = i % 2 if i < 2 else 0
                v.pane(i, win, *random_pane(r, *sizes[win]))
        k = r.random()
        pane = r.randrange(4)
        win = pane % 2 if pane < 2 else 0
        w, h = sizes[win]
        if k < 0.15:
            x, y, c = coord(r, w), coord(r, h), r.randrange(256)
            a, b = v.call(PIXEL_WRITE, v.panes[pane], x, y, c), p.probe_vfx_pixel_write(pane, x, y, c)
            what = f'pixel_write({pane}, {x}, {y}, {c})'
        elif k < 0.25:
            x, y = coord(r, w), coord(r, h)
            a, b = v.call(PIXEL_READ, v.panes[pane], x, y), p.probe_vfx_pixel_read(pane, x, y)
            what = f'pixel_read({pane}, {x}, {y})'
        elif k < 0.8:
            x0, y0, x1, y1 = coord(r, w), coord(r, h), coord(r, w), coord(r, h)
            if r.random() < 0.15:  # straight, diagonal and single points
                kind = r.randrange(4)
                if kind == 0:
                    x1 = x0
                elif kind == 1:
                    y1 = y0
                elif kind == 2:
                    d = r.randrange(-200, 200)
                    x1, y1 = x0 + d, y0 + r.choice((d, -d))
                else:
                    x1, y1 = x0, y0
            mode = r.choice((0, 0, 1, 2, -3, 7))
            if mode == 1:
                oparm, pparm = oxlat, ctypes.addressof(pxlat)
            elif mode > 1:
                oparm, pparm = callback, 0
            else:
                oparm = pparm = r.randrange(256) | r.choice((0, 0x1200))
            points.clear()
            what = f'line_draw({pane}, {x0}, {y0}, {x1}, {y1}, mode {mode})'
            try:
                a = v.call(LINE_DRAW, v.panes[pane], x0, y0, x1, y1, mode, oparm, count=2_000_000)
            except RuntimeError:
                # The original never returns (its clipping goes round for ever, only with coordinates wrapping
                # past 32 bits): the port gives up and draws nothing.
                a = 2
                counts['line hangs'] = counts.get('line hangs', 0) + 1
                hung.append((struct.unpack('<4i', o.read(v.panes[pane] + 4, 16)), x0, y0, x1, y1))
            except UcError:
                # The original's divide overflowed (coordinates wrapping past 32 bits): it faults before drawing
                # anything; the port draws nothing and returns 2.
                eip = o.uc.reg_read(UC_X86_REG_EIP)
                if eip not in LINE_DIVIDES:
                    fail(f'{what}: the original faulted at {eip:#x}')
                hung.append((struct.unpack('<4i', o.read(v.panes[pane] + 4, 16)), x0, y0, x1, y1))
                a = 2
                counts['line faults'] = counts.get('line faults', 0) + 1
            b = p.probe_vfx_line_draw(pane, x0, y0, x1, y1, mode, pparm)
            if x0 == x1 or y0 == y1:
                a = b  # the original's result is its stack's
            if mode > 1:
                m = p.probe_vfx_line_points(out, 65536)
                port_points = [(out[2 * i], out[2 * i + 1]) for i in range(min(m, 65536))]
                if m != len(points) or port_points != points[:65536]:
                    fail(f'{what}: the original called for {len(points)} points {points[:8]}..., the port '
                         f'{m} {port_points[:8]}...')
                counts['line points'] = counts.get('line points', 0) + m
        elif k < 0.85:
            c = r.randrange(-300, 300)
            a, b = v.call(PANE_WIPE, v.panes[pane], c), p.probe_vfx_pane_wipe(pane, c)
            what = f'pane_wipe({pane}, {c})'
        else:
            src, dst = r.randrange(4), r.randrange(4)
            sw = sizes[src % 2 if src < 2 else 0]
            tw = sizes[dst % 2 if dst < 2 else 0]
            sx, sy = r.randrange(-30, sw[0] + 10), r.randrange(-30, sw[1] + 10)
            tx, ty = r.randrange(-30, tw[0] + 10), r.randrange(-30, tw[1] + 10)
            if r.random() < 0.3:  # small shifts, for overlaps within one window
                tx, ty = sx + r.randrange(-6, 7), sy + r.randrange(-6, 7)
            fill = r.choice((-1, -1, r.randrange(256), 0x100 | r.randrange(256), 0xfff, 0x12345678, 0x0fffff00,
                             r.randrange(1 << 32) - (1 << 31)))
            a = v.call(PANE_COPY, v.panes[src], sx, sy, v.panes[dst], tx, ty, fill)
            b = p.probe_vfx_pane_copy(src, sx, sy, dst, tx, ty, fill)
            what = f'pane_copy({src}, {sx}, {sy}, {dst}, {tx}, {ty}, {fill:#x})'
        if a != b:
            fail(f'{what}: original {a}, port {b}')
        same(v, what, width)

    # Every hang and fault came from a pane whose corner wraps a line's coordinates past 32 bits.
    for pane, *line in hung:
        if not any(abs(c) >= 1 << 30 for c in pane):
            fail(f'the original never returned from line_draw{(pane, *line)}, with sane coordinates')
    sane_lines(v, r, sizes, width)
    helpers(v)
    finish(True, 'ok: ' + ', '.join(f'{n:,} {k}' for k, n in sorted(counts.items())) + ', the same as the original')


def sane_lines(v, r, sizes, width):
    """Lines with every coordinate and pane corner within 2^20: the original must always return."""
    o, p = v.o, v.probe
    for n in range(100000):
        if n % 1000 == 0:
            for i in range(2):
                w, h = sizes[i]
                x0, y0 = r.randrange(-40, w), r.randrange(-40, h)
                v.pane(i, i, x0, y0, x0 + r.randrange(-2, w + 40), y0 + r.randrange(-2, h + 40))
        pane = r.randrange(2)
        far = r.choice((60, 3000, 1 << 20))
        x0, y0, x1, y1 = (r.randrange(-far, far) for _ in range(4))
        c = r.randrange(256)
        corners = struct.unpack('<4i', o.read(v.panes[pane] + 4, 16))
        what = f'line_draw({pane}, {x0}, {y0}, {x1}, {y1}) in pane {corners}'
        try:
            a = v.call(LINE_DRAW, v.panes[pane], x0, y0, x1, y1, 0, c, count=2_000_000)
        except (RuntimeError, UcError) as e:
            fail(f'{what}: the original did not return ({e})')
        b = p.probe_vfx_line_draw(pane, x0, y0, x1, y1, 0, c)
        if x0 == x1 or y0 == y1:
            a = b
        if a != b:
            fail(f'{what}: original {a}, port {b}')
        same(v, what.replace('line_draw', 'sane line_draw'), width)


def s32a(v):
    return v - (1 << 32) if v & 0x80000000 else v


def helpers(v):
    """The shape table helpers on a table made up with colors (the game's have none), and every shape's header
    numbers on the game's are in test_vfx_shapes.py."""
    o, p = v.o, v.probe
    r = random.Random(28)
    shapes = 9
    # Shapes 0..8: 3 and 6 share 1's data, 7 shares 0's; colors on some.
    data_offsets, body = [], bytearray()
    base = 8 + 8 * shapes
    for i in range(shapes):
        hdr = struct.pack('<IIiiii', r.randrange(1 << 32), r.randrange(1 << 32), r.randrange(-400, 400),
                          r.randrange(-400, 400), r.randrange(-400, 400), r.randrange(-400, 400))
        data_offsets.append(base + len(body))
        body += hdr + b'\x00'
    data_offsets[3] = data_offsets[6] = data_offsets[1]
    data_offsets[7] = data_offsets[0]
    color_offsets = []
    for i in range(shapes):
        if i in (2, 5, 8):
            color_offsets.append(0)
            continue
        n = r.randrange(1, 12)
        color_offsets.append(base + len(body))
        body += struct.pack('<I', n) + bytes(x for _ in range(n) for x in (r.randrange(256), r.randrange(256),
                                                                             r.randrange(256), r.randrange(256)))
    table = b'1.10' + struct.pack('<I', shapes) + b''.join(
        struct.pack('<II', d, c) for d, c in zip(data_offsets, color_offsets)) + bytes(body)
    ot = o.alloc(len(table))
    o.write(ot, table)
    table_ = Table(p, table)  # exactly its size, registered (FIX (A), docs/sprites.md "Damaged shapes")
    pt = table_.buf
    if v.call(SHAPE_COUNT, ot) != p.probe_vfx_shape_count(pt):
        fail('shape_count')
    olist, plist = o.alloc(4 * shapes), (U32 * shapes)()
    for with_list in (True, False):
        a = v.call(SHAPE_LIST, ot, olist if with_list else 0)
        b = p.probe_vfx_shape_list(pt, plist if with_list else None)
        if a != b or (with_list and list(struct.unpack(f'<{a}I', o.read(olist, 4 * a))) != list(plist[:b])):
            fail(f'shape_list: original {a}, port {b}')
    info = (U32 * 4)()
    opal, ppal = o.alloc(768), ctypes.create_string_buffer(768)
    ocol, pcol = o.alloc(64), (U32 * 16)()
    for i in range(shapes):
        p.probe_vfx_shape_info(pt, i, info)
        a = [v.call(f, ot, i) & 0xffffffff for f in (SHAPE_BOUNDS, SHAPE_ORIGIN, SHAPE_RESOLUTION, SHAPE_MINXY)]
        if a != list(info):
            fail(f'shape {i}: bounds, origin, resolution, minxy original {a}, port {list(info)}')
        pal = bytes(r.randrange(256) for _ in range(768))
        o.write(opal, pal)
        ctypes.memmove(ppal, pal, 768)
        v.call(SHAPE_PALETTE, ot, i, opal)
        p.probe_vfx_shape_palette(pt, i, ppal)
        if o.read(opal, 768) != ppal.raw:
            fail(f'shape_palette({i})')
        a, b = v.call(SHAPE_COLORS, ot, i, ocol), p.probe_vfx_shape_colors(pt, i, pcol)
        if a != b or o.read(ocol, 4 * a) != bytes(pcol)[:4 * b]:
            fail(f'shape_colors({i}): original {a}, port {b}')
        if v.call(SHAPE_COLORS, ot, i, 0) != p.probe_vfx_shape_colors(pt, i, None):
            fail(f'shape_colors({i}, null)')
        new = [r.randrange(1 << 32) for _ in range(16)]
        o.write(ocol, struct.pack('<16I', *new))
        a, b = v.call(SHAPE_SET_COLORS, ot, i, ocol), p.probe_vfx_shape_set_colors(pt, i, (U32 * 16)(*new))
        if a != b or o.read(ot, len(table)) != pt.raw[:len(table)]:
            fail(f'shape_set_colors({i}): original {a}, port {b}, or the tables differ')
    table_.forget()
    counts['shape helper checks'] = shapes * 7 + 3


if __name__ == '__main__':
    main()
