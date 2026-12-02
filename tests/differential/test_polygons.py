"""The VFX polygons (vfx3d.asm: VFX_flat_polygon, _Gouraud_polygon, _dithered_Gouraud_polygon, _translate_polygon,
_illuminate_polygon, _map_polygon and _map_lookaside) on both sides, against the original x86, pixel for pixel.

    .venv/bin/python tests/differential/test_polygons.py [polygons]

Each polygon is drawn by all six routines (the map in all four modes) into a window of random pixels, through a
random pane (inside, across every edge, past the window, inside out), and the whole window compared after each:
- random convex and non-convex polygons of 3 to 8 vertices, inside the box and across its edges;
- degenerate ones: points, slivers one pixel wide or tall, flat edges, all on one row, repeated vertices, 1 and 2
  vertices;
- huge coordinates (past 32,767, where the original cuts x differences to 16 bits, and past 2^20);
- colors, u and v anywhere in 32 bits; dithers of any size; textures of several sizes with u and v inside and
  outside them (outside, the original reads past the texture: such texels aren't compared, see below).
Where the original stops on a divide error (a slope or step past 32 bits), the port must return (FIX (bug)) at the same
place: the rows drawn before it are compared too. Texels outside the texture: the original reads whatever memory follows (FIX (A): the port reads 0). Rounding takes
the map a texel or two past its texture even with u and v inside it, so the original's texture lies in 64 KB of zeros
each side; the map is called only with u and v inside, and a read far past is checked on the port alone.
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
from vfx import I32, P, Vfx  # noqa: E402

FLAT, GOURAUD, DITHERED, TRANSLATE, ILLUMINATE, LOOKASIDE, MAP = (
    0x00772648, 0x00772b0e, 0x00773372, 0x00773c30, 0x0077419e, 0x00774a68, 0x00774a88)
CODE = (0x00772648, 0x007757ca)
ELEMENT_CTOR, ELEMENT_DRAW, ELEMENT_FLOAT, DATA_INIT = 0x006b1d40, 0x006b1db0, 0x006b18f0, 0x00654610
GLOBAL_PANE = 0x007f09c8
SIGNATURES = {
    'probe_vfx_polygon': ([I32, I32, I32, P, I32, P, I32], None),
    'probe_vfx_map_lookaside': ([P], None),
    'probe_polygon_element_raw': ([P, P, P, I32, P], None),
    'probe_element_depth': ([ctypes.c_float], ctypes.c_float),
    'probe_poly_data_init_raw': ([P], None),
}
MARGIN = 0x10000
NAMES = ['flat', 'Gouraud', 'dithered', 'translate', 'illuminate', 'map 0', 'map 1', 'map 2', 'map 3']


def fail(what):
    finish(False, f'FAIL: {what}')


def main():
    polygons = int(sys.argv[1]) if len(sys.argv) > 1 else 3000
    v = Vfx(room=0x80000)
    o, p = v.o, v.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    r = random.Random(33)
    overts = o.alloc(24 * 64)
    otex = o.alloc(MARGIN * 2 + 100 * 100)
    otable = o.alloc(256)
    counts = {n: 0 for n in NAMES}
    faults = {n: 0 for n in NAMES}

    def u32(x):
        return x & 0xffffffff

    for k in range(polygons):
        width, height = r.choice(((r.randint(1, 300), r.randint(1, 200)), (r.randint(1, 20), r.randint(1, 20)),
                                  (640, 120)))
        v.window(0, width, height)
        # The texture: window 1.
        tw, th = r.choice((8, 16, 64, r.randint(1, 100))), r.choice((8, 16, 64, r.randint(1, 100)))
        v.window(1, tw, th)
        texels = bytes(r.choice((r.randrange(256), 0xff)) for _ in range(tw * th))
        v.fill(1, texels)
        # The original's texture sits in zeros, which is what the port reads past its texture (FIX (A)).
        o.write(otex, bytes(MARGIN * 2 + 100 * 100))
        o.write(otex + MARGIN, texels)
        o.write(v.windows[1], struct.pack('<I', otex + MARGIN))
        kind = r.randrange(10)
        if kind < 6:
            x0, y0 = 0, 0
            pane = (0, 0, width - 1, height - 1)
        else:
            x0, y0 = r.randint(-30, width + 5), r.randint(-30, height + 5)
            pane = (x0, y0, x0 + r.randint(-5, width + 30), y0 + r.randint(-5, height + 30))
        v.pane(0, 0, *pane)
        shape = r.randrange(13)
        n = r.choice((3, 3, 4, 4, 5, 6, 8)) if shape < 10 else r.choice((1, 2)) if shape < 12 else 4
        span_x, span_y = width + 40, height + 40
        if shape == 0:  # huge coordinates
            big = r.choice((32767, 40000, 70000, 1 << 20, 1 << 30))
            pts = [(r.randint(-big, big), r.randint(-big, big)) for _ in range(n)]
        elif shape == 1:  # a point or a sliver
            x, y = r.randint(-5, width + 5), r.randint(-5, height + 5)
            pts = [(x + r.choice((0, 0, 1)), y + r.choice((0, 0, r.randint(-40, 40)))) for _ in range(n)]
        elif shape == 2:  # all on one row, or a flat edge
            y = r.randint(-5, height + 5)
            pts = [(r.randint(-20, width + 20), y if i < n - 1 or r.random() < 0.5 else y + r.randint(1, 30))
                   for i in range(n)]
        elif shape == 3:  # repeated vertices
            base = [(r.randint(-20, span_x), r.randint(-20, span_y)) for _ in range(max(1, n - 2))]
            pts = [r.choice(base) for _ in range(n)]
        elif shape in (4, 5, 6):  # convex, around a center
            import math
            cx, cy = r.randint(-20, width + 20), r.randint(-20, height + 20)
            rad = r.randint(1, max(width, height))
            angles = sorted(r.uniform(0, 2 * math.pi) for _ in range(n))
            if r.random() < 0.5:
                angles.reverse()
            pts = [(cx + int(rad * math.cos(a)), cy + int(rad * math.sin(a))) for a in angles]
        elif shape == 12:  # a divide that faults: an edge 65,536 rows tall, or a span 65,536 wide
            x, y = r.randint(0, width - 1), r.randint(0, height - 1)
            if r.random() < 0.5:
                pts = [(x, y), (x + 3, y), (x + 3, y + 65536), (x, y + 65536)]
            else:
                pts = [(x - 65536, y), (x, y), (x, y + 3), (x - 65536, y + 3)]
        else:  # anything, crossing itself
            pts = [(r.randint(-40, span_x), r.randint(-40, span_y)) for _ in range(n)]
        # The carried values: colors in 16.16 (small or anything), u and v inside the texture (or anywhere, port only).
        inside = r.random() < 0.9
        verts = []
        for (x, y) in pts:
            c = r.choice((r.randrange(256) << 16 | r.randrange(1 << 16), r.randrange(1 << 32)))
            if inside:
                uu = r.randrange(tw << 16) if r.random() < 0.95 else (tw - 1) << 16
                vv = r.randrange(th << 16) if r.random() < 0.95 else (th - 1) << 16
            else:
                uu, vv = r.randrange(1 << 32), r.randrange(1 << 32)
            verts.append((u32(x), u32(y), c, uu, vv, r.randrange(1 << 32)))
        data = b''.join(struct.pack('<6I', *vt) for vt in verts)
        o.write(overts, data)
        pverts = ctypes.create_string_buffer(data, len(data))
        table = bytes(r.randrange(256) for _ in range(256))
        o.write(otable, table)
        dither = r.choice((0, 0x8000, 0x10000, r.randrange(1 << 32)))
        what = f'polygon {k}: {len(verts)} vertices {pts} in {pane} of {width}x{height}'
        for which, name in enumerate(NAMES):
            if name.startswith('map') and not inside:
                continue
            v.fill(0, bytes(r.randrange(256) for _ in range(width * height)))
            mode = int(name[-1]) if name.startswith('map') else 0
            if name.startswith('map') and mode & 1:
                look = bytes(r.choice((r.randrange(256), 0xff)) for _ in range(256))
                o.write(otable, look)
                v.call(LOOKASIDE, otable)
                p.probe_vfx_map_lookaside(look)
            args = {
                'flat': (FLAT, (v.panes[0], len(verts), overts)),
                'Gouraud': (GOURAUD, (v.panes[0], len(verts), overts)),
                'dithered': (DITHERED, (v.panes[0], dither, len(verts), overts)),
                'translate': (TRANSLATE, (v.panes[0], len(verts), overts, otable)),
                'illuminate': (ILLUMINATE, (v.panes[0], dither, len(verts), overts)),
            }.get(name, (MAP, (v.panes[0], len(verts), overts, v.windows[1], mode)))
            kindp = min(which, 5)
            extra = dither if name in ('dithered', 'illuminate') else 1 if name.startswith('map') else 0
            if name == 'translate':
                o.write(otable, table)
            p.probe_vfx_polygon(kindp, 0, len(verts), pverts, extra, table, mode)
            try:
                v.call(args[0], *args[1], count=400_000_000)
            except UcError:
                eip = o.uc.reg_read(UC_X86_REG_EIP)
                if not CODE[0] <= eip < CODE[1]:
                    fail(f'{name} {what}: the original faulted at {eip:#x}, outside the polygons')
                faults[name] += 1
            except RuntimeError:
                # Unicorn sometimes reports a divide error it has seen before at the same place as a run that never
                # ends, stopped on the idiv: that is the same divide error.
                eip = o.uc.reg_read(UC_X86_REG_EIP)
                op = o.read(eip, 2)
                if not (CODE[0] <= eip < CODE[1] and op[0] == 0xf7 and (op[1] >> 3) & 7 == 7):
                    fail(f'{name} {what}: the original did not return (vertices {verts})')
                faults[name] += 1
            a, b = v.buffers(0)
            if a != b:
                i = next(j for j in range(len(a)) if a[j] != b[j])
                fail(f'{name} {what} (colors {[hex(vt[2]) for vt in verts]}, dither {dither:#x}): '
                     f'first difference at ({i % width}, {i // width}): original {a[i]}, port {b[i]}; the row from '
                     f'there: original {list(a[i:i + 12])}, port {list(b[i:i + 12])}; u, v '
                     f'{[(hex(vt[3]), hex(vt[4])) for vt in verts]} in a texture of {tw}x{th}')
            counts[name] += 1
    # The draw list's polygons (Engine/cepoly.cpp): PolygonElement built on both sides from the same data and
    # drawn into pane 0 (globalPane), with and without a texture and a table, each flag; the element's copy of the
    # data compared, but for the two pointers. Element's depth from a float; PolyElementData::init.
    elements = 0
    oelem, odata, ocopy = o.alloc(0xd0), o.alloc(0xbc), o.alloc(0xbc)
    olook = o.alloc(256)
    o.write(GLOBAL_PANE, struct.pack('<I', v.panes[0]))
    for k in range(max(1, polygons // 10)):
        width, height = r.randint(1, 200), r.randint(1, 120)
        v.window(0, width, height)
        v.pane(0, 0, 0, 0, width - 1, height - 1)
        tw, th = r.choice((8, 32, r.randint(1, 64))), r.choice((8, 32, r.randint(1, 64)))
        texels = bytes(r.randrange(256) for _ in range(tw * th))
        o.write(otex, bytes(MARGIN * 2 + 100 * 100))
        o.write(otex + MARGIN, texels)
        ptex = ctypes.create_string_buffer(texels, len(texels))
        table = bytes(r.choice((r.randrange(256), 0xff)) for _ in range(256))
        o.write(olook, table)
        ptable = ctypes.create_string_buffer(table, 256)
        n = r.choice((0, 3, 4, 5, 6))
        verts = []
        for _ in range(6):
            verts.append((r.randint(-20, width + 20) & 0xffffffff, r.randint(-20, height + 20) & 0xffffffff,
                          r.randrange(1 << 32), r.randrange(tw << 16), r.randrange(th << 16), r.randrange(1 << 32)))
        has_tex, has_table = r.random() < 0.6, r.random() < 0.5
        flags = [r.choice((0, 0, 1)), r.randrange(1 << 32), r.choice((0, 1))]  # noTexture, field98, translate
        bar = (r.randrange(1 << 32), r.randrange(1 << 32))  # statusBar's fill and color (the bar itself: never)

        def pack(tex, tab):
            return (struct.pack('<i', n) + b''.join(struct.pack('<6I', *vt) for vt in verts) +
                    struct.pack('<3I', *flags) + struct.pack('<I2I', 0, *bar) +
                    struct.pack('<IiiI', tex if has_tex else 0, tw, th, tab if has_table else 0))
        o.write(odata, pack(otex + MARGIN, olook))
        pdata = ctypes.create_string_buffer(pack(0, 0), 0xbc)  # the port's pointers are given apart
        depth = r.randint(-1000, 1000)
        fill = bytes(r.randrange(256) for _ in range(width * height))
        v.fill(0, fill)
        o.call(ELEMENT_CTOR, ecx=oelem, stack_args=[odata, depth & 0xffffffff])
        o.call(ELEMENT_DRAW, ecx=oelem)
        pcopy = ctypes.create_string_buffer(0x100)
        p.probe_polygon_element_raw(pdata, ptex if has_tex else None, ptable if has_table else None, depth, pcopy)
        a, b = v.buffers(0)
        what = f'element {k}: {n} vertices, texture {has_tex} ({tw}x{th}), table {has_table}, flags {flags}'
        if a != b:
            i = next(j for j in range(len(a)) if a[j] != b[j])
            fail(f'{what}: first difference at ({i % width}, {i // width}): original {a[i]}, port {b[i]}')
        ocp = o.read(oelem + 0xc, 0xbc)
        if ocp[:0xac] != pcopy.raw[:0xac] or ocp[0xb0:0xb8] != pcopy.raw[0xb0:0xb8]:
            fail(f'{what}: the element\'s copy of the data differs')
        if o.read(oelem + 4, 4) != pcopy.raw[0xbc:0xc0]:
            fail(f'{what}: the depth')
        elements += 1
    for x in [0.0, -0.0, 0.5, -0.5, 1.999, -1.001, 32767.9, 32768.5, -32769.0, 1e9, -1e9, 70000.25, float('inf'),
              float('nan')] + [r.uniform(-1e6, 1e6) for _ in range(200)]:
        bits = struct.unpack('<I', struct.pack('<f', x))[0]
        o.call(ELEMENT_FLOAT, ecx=oelem, stack_args=[bits])
        a = o.read(oelem + 4, 4)
        b = struct.pack('<f', p.probe_element_depth(x))
        if a != b:
            fail(f'Element({x}): depth {a.hex()} on the original, {b.hex()} on the port')
    junk = bytes(r.randrange(256) for _ in range(0xbc))
    o.write(odata, junk)
    o.call(DATA_INIT, ecx=odata)
    pjunk = ctypes.create_string_buffer(junk, 0xbc)
    p.probe_poly_data_init_raw(pjunk)
    if o.read(odata, 0xbc)[:0xac] != pjunk.raw[:0xac] or o.read(odata, 0xbc)[0xb0:0xb8] != pjunk.raw[0xb0:0xb8] or \
            o.read(odata + 0xac, 4) != bytes(4) or o.read(odata + 0xb8, 4) != bytes(4) or \
            pjunk.raw[0xac:0xb0] != bytes(4) or pjunk.raw[0xb8:0xbc] != bytes(4):
        fail('PolyElementData::init')

    # Texels outside the texture read 0 in the port: a texture of 1 pixel, u far past it.
    v.window(0, 4, 1)
    v.window(1, 1, 1)
    v.fill(1, b'\x07')
    v.fill(0, b'\x05\x05\x05\x05')
    v.pane(0, 0, 0, 0, 3, 0)
    far = [(0, 0, 0, 100 << 16, 0, 0), (3, 0, 0, 200 << 16, 0, 0), (0, 1, 0, 100 << 16, 0, 0)]
    data = b''.join(struct.pack('<6I', *vt) for vt in far)
    p.probe_vfx_polygon(5, 0, 3, ctypes.create_string_buffer(data, len(data)), 1, None, 0)
    if v.buffers(0)[1] != b'\x00\x00\x00\x00':
        fail(f'a texture read past its end: {v.buffers(0)[1]!r}')
    done = ', '.join(f'{name} {counts[name]:,}' for name in NAMES)
    stops = sum(faults.values())
    finish(True, f'ok: {polygons:,} polygons the same as the original ({done}); {stops:,} draws where the original '
                 f'stops on a divide error, the port returning; {elements:,} polygon elements drawn the same, '
                 f'Element\'s depths and PolyElementData::init')


if __name__ == '__main__':
    main()
