"""The draw list (docs/drawlist.md: ElementPool, ElementBuffer, ElementGroup and the line, ellipse, pane, delta and VFX
elements, with scaleDraw) on both sides, against the original x86.

    .venv/bin/python tests/differential/test_drawlist.py [frames]

Each round makes a pool and a list of random sizes (some too small, so the pool runs out, the list fills and the
groups run out), then draws frames as the game does: pool and list reset, groups opened (at depths from a small set,
so groups tie, sortable or not, and with no depth), elements made and added (null ones, the same one twice, past
the list's end), then the list sorted and drawn. After every call the pool's bookkeeping (size, edge, count), the
list's (counts, the open group, every group used: count, first, last, depth, start, sortable; the groups' order;
the elements in order, as their place in the pool) and numElements and MaxObjectsDrawn are compared; after each draw
the whole window, every element's fields (pointers aside) and the VFX names' block.

Element depths come from a few values, so elements tie in a group: the sort isn't stable, and the order it leaves
must be the original's. The elements:
- lines (in their color or through a table; `drawn` -1 or not) and ellipses, from floats inside and around the pane;
- pane elements (never made by the game), blending an upright source window into the pane;
- delta elements (two shapes of a table: shape 0, then frame + 1), frames inside and past the table;
- VFX elements from integers and from floats (rounded down and cut to 16 bits, depth too), plain or recolored,
  mirrored or not, at full size or through scaleDraw with the view zoomed out or not. A scaled shape whose area
  passes 0x1fa3f stops the game ("Sprite too damned big"): such a frame is drawn at full size instead. The names
  copied out for the crash report: the name with no 0 runs on into the type, which has one (FIX (A): the port
  stops at the element's end; checked on its side alone).
scaleDraw is also called alone, on every frame of each table, and its result compared.

The shape tables are the game's (test_vfx_shapes.py's), every 9th of the first 120. The original's window sits at
0x80101000 as in test_sprites.py; only the window is compared.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from heaps import (CRT_FREE, CRT_MALLOC, DELETE, GET_SYSTEM_INFO, NEW, RESERVE, RESERVE_SIZE,  # noqa: E402
                   VIRTUAL_ALLOC, VIRTUAL_FREE)
from original import finish  # noqa: E402
from test_vfx_shapes import PAD, tables  # noqa: E402
from vfx import I32, P, U32, Table, Vfx, first_difference, s32, stale_tables  # noqa: E402

POOL_INIT, POOL_FREE, POOL_RESET, POOL_ADD, ELEMENT_NEW = 0x006b19c0, 0x006b1a30, 0x006b19a0, 0x006b1960, 0x006b1930
LIST_INIT, LIST_FREE, LIST_RESET, LIST_ADD = 0x006b1640, 0x006b1770, 0x006b17b0, 0x006b15b0
LIST_SORT, LIST_DRAW, OPEN_GROUP, OPEN_GROUP_AT = 0x006b16e0, 0x006b1610, 0x006b17f0, 0x006b1850
CTORS = (0x006b1a60, 0x006b1b40, 0x006b1bc0, 0x006b1c40, 0x006b1ee0, 0x006b1f40)
VTABLES = (0x007806c8, 0x007806cc, 0x007806d0, 0x007806d4, 0x007806dc, 0x007806dc)
SIZES = (0x28, 0x20, 0x28, 0x2c, 0x3c, 0x3c)
POINTERS = ({8}, set(), {2}, {2, 7}, {2, 7}, {2, 7})  # word indexes (from +4) holding pointers
KINDS = ('line', 'ellipse', 'pane', 'delta', 'VFX', 'VFX from floats')
SCALE_DRAW, SHAPE_COUNT, SHAPE_BOUNDS, SHAPE_LOOKASIDE = 0x006b4bc0, 0x0077206b, 0x00771eeb, 0x006b83c0
FATAL = 0x00644180
POOL_HEAP, POOL_SIZE, NUM_ELEMENTS, MAX_OBJECTS = 0x007f0960, 0x007f0964, 0x007f0950, 0x007f0954
EYE, TEMP_BUFFER, CURRENT_VFX, GLOBAL_PANE = 0x007f0918, 0x007f09bc, 0x007f0984, 0x007f09c8
ALPHA_TABLE, SPECIAL_COLOR, ALPHA_COLORS = 0x007f09d0, 0x008021d0, 0x118
TEMP_SIZE = 0x1fa40
WINDOW_AT, BEFORE = 0x80101000, 0x100000
WIDTH, HEIGHT = 640, 400
SRC_W, SRC_H = 160, 120

SIGNATURES = {
    'probe_dl_pool_init': ([I32], I32), 'probe_dl_pool_free': ([], None), 'probe_dl_pool_reset': ([], None),
    'probe_dl_offset': ([P], I32), 'probe_dl_pool_add': ([I32], I32),
    'probe_dl_pool_state': ([ctypes.POINTER(I32)], None), 'probe_dl_setup': ([I32], None),
    'probe_dl_globals': ([ctypes.POINTER(I32), P], None), 'probe_dl_set_globals': ([I32, I32, P], None),
    'probe_dl_list_init': ([I32, I32], I32), 'probe_dl_list_free': ([], None),
    'probe_dl_list_op': ([I32, I32, I32], None), 'probe_dl_add': ([P], None),
    'probe_dl_list_state': ([I32, ctypes.POINTER(U32)], I32),
    'probe_dl_new': ([I32, ctypes.POINTER(I32), P, P], P), 'probe_dl_names': ([P, P], None),
    'probe_dl_element': ([I32, P, ctypes.POINTER(U32)], I32), 'probe_dl_draw_one': ([P], None),
    'probe_dl_scale_draw': ([P, U32, I32, I32, I32, P, I32], I32),
    'probe_sprite_lookaside': ([P], None), 'probe_alpha_table_set': ([P], None),
    'probe_special_color_set': ([P], None),
}


def fail(what):
    finish(False, f'FAIL: {what}')


def fbits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


class Fatal(Exception):
    pass


def main():
    frames = int(sys.argv[1]) if len(sys.argv) > 1 else 800
    v = Vfx(room=WIDTH * HEIGHT)
    o, p = v.o, v.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    r = random.Random(36)

    # The heaps' Windows calls (heaps.py's stand-ins) and Fatal.
    o.uc.mem_map(RESERVE, RESERVE_SIZE)
    reserve = [RESERVE]

    def virtual_alloc(o):
        addr, size, kind = o.arg(0), o.arg(1), o.arg(2)
        if kind == 0x2000:
            a = reserve[0]
            reserve[0] += (size + 0xffff) & ~0xffff
            if reserve[0] > RESERVE + RESERVE_SIZE:
                raise SystemExit('test_drawlist.py: out of reservation room')
            o.write(a, bytes(min(size + 0x1000, RESERVE + RESERVE_SIZE - a)))
            return a
        return addr

    def system_info(o):
        o.write(o.arg(0), bytes(0x24))
        o.u32(o.arg(0) + 4, 0x1000)
        return 0

    def fatal(o):
        raise Fatal(f'Fatal({o.arg(0):#x})')

    o.stub_import(VIRTUAL_ALLOC, virtual_alloc, 16)
    o.stub_import(VIRTUAL_FREE, lambda o: 1, 12)
    o.stub_import(GET_SYSTEM_INFO, system_info, 4)
    for addr in (CRT_MALLOC, NEW):
        o.stub_function(addr, lambda o: o.alloc(max(o.arg(0), 1)))
    for addr in (CRT_FREE, DELETE):
        o.stub_function(addr, lambda o: 0)
    o.stub_function(FATAL, fatal)

    # The window (at the address test_sprites.py uses), the source window for the pane elements, the tables.
    o.uc.mem_map(WINDOW_AT - 0x1000 - BEFORE, BEFORE + (WIDTH * (HEIGHT + 2) + 0x2000 + 0xfff) & ~0xfff)
    v.obuf[0] = WINDOW_AT
    v.window(0, WIDTH, HEIGHT)
    v.pane(0, 0, 0, 0, WIDTH - 1, HEIGHT - 1)
    v.window(1, SRC_W, SRC_H)
    v.fill(1, bytes(255 if r.random() < 0.33 else r.randrange(256) for _ in range(SRC_W * SRC_H)))
    v.pane(1, 1, 0, 0, SRC_W - 1, SRC_H - 1)
    o.u32(GLOBAL_PANE, v.panes[0])
    oeye = o.alloc(0x100)
    o.u32(EYE, oeye)
    o.u32(TEMP_BUFFER, o.alloc(TEMP_SIZE))
    alpha = bytes(r.randrange(256) for _ in range(ALPHA_COLORS * 256))
    special = bytes(r.choice((0, 0, 1, 1, 2)) for _ in range(ALPHA_COLORS))
    o.write(ALPHA_TABLE, alpha)
    o.write(SPECIAL_COLOR, special)
    p.probe_alpha_table_set(alpha)
    p.probe_special_color_set(special)
    oxlat = [o.alloc(256) for _ in range(2)]
    pxlat = []
    for i in range(2):
        t = bytes(r.randrange(256) for _ in range(256))
        o.write(oxlat[i], t)
        pxlat.append(ctypes.create_string_buffer(t, 256))

    shapes = []  # (name, original's address, port's Table, count)
    for k, (name, data) in enumerate(tables(p, 120)):
        if k % 9:
            continue
        ot = o.alloc(len(data) + PAD)
        o.write(ot, data + bytes(PAD))
        pt = Table(p, data)
        n = s32(o.call(SHAPE_COUNT, stack_args=(ot,)))
        if n >= 1:
            shapes.append((name, ot, pt, n))
    if len(shapes) < 5:
        fail(f'only {len(shapes)} shape tables found (the game files?)')

    def bounds(ot, frame):
        return o.call(SHAPE_BOUNDS, stack_args=(ot, frame))

    def too_big(ot, n, frame):
        """Whether scaleDraw stops the game on this frame (Fatal)."""
        b = bounds(ot, min(frame, n - 1))
        w, h = s32(b) >> 16, b & 0xffff
        return (w != 0 and h != 0 and abs(w - h) < 0x101 and w < 0x191 and h < 0x191 and s32(h * w) > 0x1fa3f)

    counts = dict(rounds=0, frames=0, calls=0, elements=0, draws=0, scale_draws=0, exhausted=0, full=0, no_room=0, groups=0)
    counts['pixels drawn'] = 0
    kinds = [0] * len(KINDS)
    olist = o.alloc(0x24)
    zoom = [0]

    def set_zoom(z):
        zoom[0] = z
        o.u32(oeye + 0xe0, z)
        p.probe_dl_setup(z)

    set_zoom(0)

    # Both sides' state, compared.
    def pool_state():
        heap = o.r32(POOL_HEAP)
        a = struct.unpack('<3i', o.read(POOL_SIZE, 12))
        b = (I32 * 3)()
        p.probe_dl_pool_state(b)
        return heap, a, tuple(b)

    def pool_base():
        return o.r32(o.r32(POOL_HEAP) + 4)

    def ooffset(e):
        return s32(e - pool_base()) if e else -1

    used = [1]

    def list_state():
        heap, elems, max_e, count, max_g, num_g, groups, cur, last = struct.unpack('<9I', o.read(olist, 0x24))
        order = groups + max_g * 0x2c
        a = [max_e, count, max_g, num_g, (cur - groups) // 0x2c, (last - order) // 4]
        for i in range(used[0]):
            g = struct.unpack('<11I', o.read(groups + i * 0x2c, 0x2c))
            a += [g[0], g[5], g[6], g[7], g[8], g[9], int(g[10] == olist)]
        for i in range(num_g):
            a.append((o.r32(order + 4 * i) - groups) // 0x2c)
        base = pool_base()
        for i in range(count):
            a.append((o.r32(elems + 4 * i) - base) & 0xffffffff)
        b = (U32 * (len(a) + 64))()
        n = p.probe_dl_list_state(used[0], b)
        return a, list(b[:n])

    def globals_state():
        a = struct.unpack('<2i', o.read(NUM_ELEMENTS, 8))
        names_a = o.read(CURRENT_VFX, 0x24)
        b = (I32 * 2)()
        names_b = ctypes.create_string_buffer(0x24)
        p.probe_dl_globals(b, names_b)
        return (a, names_a), (tuple(b), names_b.raw)

    def check(what):
        counts['calls'] += 1
        _, a, b = pool_state()
        if a != b:
            fail(f'{what}: the pool (size, edge, count): original {a}, port {b}')
        a, b = list_state()
        if a != b:
            i = next((j for j in range(min(len(a), len(b))) if a[j] != b[j]), min(len(a), len(b)))
            fail(f'{what}: the list differs at word {i} (6 header words, 7 a group for {used[0]} groups, then the '
                 f'order and the elements): original {a[i:i + 8]}, port {b[i:i + 8]}; original {a[:6]}, '
                 f'port {b[:6]}')
        (ga, na), (gb, nb) = globals_state()
        if ga != gb:
            fail(f'{what}: numElements, MaxObjectsDrawn: original {ga}, port {gb}')
        if na != nb:
            fail(f'{what}: CurrentVFX: original {na}, port {nb}')

    made = []  # (kind, original's address, port's pointer, what)

    def element_words(kind, oe, pe):
        n = SIZES[kind] // 4 - 1
        a = list(struct.unpack(f'<{n}I', o.read(oe + 4, 4 * n)))
        for i in POINTERS[kind]:
            a[i] = 0
        b = (U32 * 16)()
        m = p.probe_dl_element(kind, pe, b)
        if m != n:
            fail(f'probe_dl_element({KINDS[kind]}) gave {m} words, not {n}')
        return a, list(b[:n])

    def make(kind):
        """A random element of `kind` on both sides; returns (original, port) or None when the pool has no room."""
        _, (_, edge, _), _ = pool_state()
        if edge - SIZES[kind] < 0:
            return None
        table = r.choice((None, None, 0, 1))
        sh = r.choice(shapes)
        name, ot, pt, n = sh
        depth = r.choice((r.randint(-3, 3), r.randint(-3, 3), r.randint(-100000, 100000)))
        if kind in (0, 1):
            cx, cy = r.uniform(-40, WIDTH + 40), r.uniform(-40, HEIGHT + 40)
            if kind == 0:
                fl = [cx, cy, cx + r.uniform(-200, 200), cy + r.uniform(-200, 200)]
                args = [fbits(x) for x in fl] + [r.randrange(256), depth, r.choice((-1, -1, -1, 0, 1))]
            else:
                fl = [cx, cy, r.uniform(-60, 60), r.uniform(-60, 60)]
                args = [fbits(x) for x in fl] + [r.choice((r.randrange(256), r.randrange(ALPHA_COLORS))), depth]
        elif kind == 2:
            x, y = r.randint(-60, WIDTH + 20), r.choice((r.randint(-3, 3), r.randint(-60, HEIGHT + 20)))
            args = [1, x, y, r.randint(-40, 40), r.randint(-40, 40), r.randint(0, SRC_W), r.randint(1, SRC_H)]
        else:
            x = r.randint(-60, WIDTH + 60)
            y = r.choice((r.randint(-3, 3), r.randint(-60, HEIGHT + 60)))
            frame = r.choice((r.randrange(n), r.randrange(n), n - 1, n, n + r.randint(1, 5)))
            flip = r.choice((0, 0, 1))
            if kind == 3:
                args = [x, y, frame, flip, r.randrange(1 << 31), r.randrange(1 << 31)]
            else:
                direct = r.choice((0, 0, 1))
                if direct == 0 and too_big(ot, n, frame):
                    direct = 1
                args = [x, y, frame, flip, direct, r.randint(0, 3)]
                if kind == 5:
                    wrap = r.random() < 0.15
                    fx = x + r.random() + (r.choice((65536, -65536)) if wrap else 0)
                    fy = y + r.random() + (r.choice((65536, -65536, 32768)) if wrap else 0)
                    args[:2] = [fbits(fx), fbits(fy)]
        # The original's: new from the pool, then the constructor.
        oe = o.call(ELEMENT_NEW, stack_args=(SIZES[kind],))
        oargs = list(args)
        if kind in (0, 1):
            ov = o.floats(fl)
            oargs = [ov, ov + 8] + args[4:]
            if kind == 0:
                oargs = [ov, ov + 8, args[4], oxlat[table] if table is not None else 0, args[5], args[6]]
        elif kind == 2:
            oargs = [v.panes[1]] + args[1:]
        elif kind >= 3:
            oargs = [ot] + args[:4] + [oxlat[table] if table is not None else 0] + args[4:]
        o.call(CTORS[kind], ecx=oe, stack_args=[a & 0xffffffff for a in oargs])
        if o.r32(oe) != VTABLES[kind]:
            fail(f'{KINDS[kind]}: the original\'s vtable {o.r32(oe):#x}')
        pa = (I32 * 8)(*[s32(a) for a in args])
        pe = p.probe_dl_new(kind, pa, pt.buf if kind >= 3 else None,
                            pxlat[table] if table is not None and kind in (0, 3, 4, 5) else None)
        if kind >= 4:
            nm = bytes(r.choice(b'abcXYZ019_') for _ in range(r.choice((3, 7, 8))))
            ty = bytes(r.choice(b'abcXYZ019_') for _ in range(r.choice((0, 4, 7))))
            names = nm.ljust(8, b'\0')[:8] + ty.ljust(8, b'\0')[:8]
            o.write(oe + 0x2c, names)
            p.probe_dl_names(pe, names)
        what = f'{KINDS[kind]} {args} table {table} shapes {name}'
        if ooffset(oe) != p.probe_dl_offset(pe):
            fail(f'{what}: made at pool offset {ooffset(oe)} in the original, {p.probe_dl_offset(pe)} in the port')
        a, b = element_words(kind, oe, pe)
        if a != b:
            fail(f'{what}: the new element: original {[hex(x) for x in a]}, port {[hex(x) for x in b]}')
        made.append((kind, oe, pe, what))
        kinds[kind] += 1
        counts['elements'] += 1
        return oe, pe

    def op(name, oaddr, pop, a=0, b=0, oargs=()):
        o.call(oaddr, ecx=olist, stack_args=oargs, count=2_000_000_000)
        p.probe_dl_list_op(pop, a, b)
        check(name)

    for rnd in range(max(1, frames // 4)):
        counts['rounds'] += 1
        # A pool and a list of random sizes; the pool a multiple of 4 (the elements' sizes are).
        pool = r.choice((r.randint(1, 40) * 4, r.randint(40, 600) * 4, 0x4000))
        max_e = r.choice((r.randint(1, 8), r.randint(20, 80), 300, 300))
        max_g = r.choice((1, r.randint(2, 4), r.randint(4, 20)))
        used[0] = max_g
        a = s32(o.call(POOL_INIT, stack_args=(pool,)))
        b = p.probe_dl_pool_init(pool)
        if a != b:
            fail(f'ElementPool::init({pool}): original {a}, port {b}')
        o.write(olist, bytes(0x24))
        a = s32(o.call(LIST_INIT, ecx=olist, stack_args=(max_e, 0, max_g)))
        b = p.probe_dl_list_init(max_e, max_g)
        if a != b:
            fail(f'ElementBuffer::init({max_e}, 0, {max_g}): original {a}, port {b}')
        check(f'round {rnd}: init pool {pool}, list {max_e}, {max_g} groups')
        set_zoom(r.choice((0, 1, 1, 2)))
        for f in range(4):
            counts['frames'] += 1
            where = f'round {rnd} frame {f} (pool {pool}, list {max_e}, {max_g} groups)'
            made.clear()
            o.call(POOL_RESET)
            p.probe_dl_pool_reset()
            check(f'{where}: pool reset')
            op(f'{where}: list reset', LIST_RESET, 0)
            ties = [r.randint(-5, 5) for _ in range(3)] + [-50000, 20000000]
            last = None
            for step in range(r.randint(0, 60)):
                c = r.random()
                if c < 0.1:
                    d, s = r.choice(ties), r.choice((1, 1, 1, 0))
                    op(f'{where} step {step}: openGroup({d}, {s})', OPEN_GROUP_AT, 2, d, s, (d & 0xffffffff, s))
                elif c < 0.13:
                    op(f'{where} step {step}: openGroup()', OPEN_GROUP, 1)
                elif c < 0.15:
                    o.call(LIST_ADD, ecx=olist, stack_args=(0,))
                    p.probe_dl_add(None)
                    check(f'{where} step {step}: add(null)')
                elif c < 0.17 and last:
                    o.call(LIST_ADD, ecx=olist, stack_args=(last[0],))
                    p.probe_dl_add(last[1])
                    check(f'{where} step {step}: the same element added again')
                elif c < 0.19:
                    # The pool's own call, as the game never makes it: past the end too (the edge goes negative).
                    n = r.choice((4, 0x20, 0x3c, 200, pool))
                    a = s32(o.call(POOL_ADD, stack_args=(n,)))
                    b = p.probe_dl_pool_add(n)
                    if ooffset(a) != b:
                        fail(f'{where} step {step}: addElement({n}): original {ooffset(a)}, port {b}')
                    if b < 0:
                        counts['exhausted'] += 1
                    check(f'{where} step {step}: addElement({n})')
                else:
                    kind = r.choice((0, 0, 1, 2, 3, 3, 4, 4, 4, 5, 5))
                    e = make(kind)
                    if e is None:
                        counts['no_room'] += 1
                        continue
                    check(f'{where} step {step}: {made[-1][3]} made')
                    last = e
                    if r.random() < 0.93:
                        full = o.read(olist + 8, 8)
                        o.call(LIST_ADD, ecx=olist, stack_args=(e[0],))
                        p.probe_dl_add(e[1])
                        if struct.unpack('<2i', full)[0] == struct.unpack('<2i', full)[1]:
                            counts['full'] += 1
                        check(f'{where} step {step}: {made[-1][3]} added')
            op(f'{where}: sort', LIST_SORT, 3)
            before = bytes(r.randrange(256) for _ in range(64)) * (WIDTH * HEIGHT // 64)
            v.fill(0, before)
            # The view's zoom changes between frames, as the player zooms.
            if r.random() < 0.3:
                set_zoom(r.choice((0, 1)))
            op(f'{where}: draw', LIST_DRAW, 4)
            counts['draws'] += 1
            a, b = v.buffers(0)
            counts['pixels drawn'] += sum(x != y for x, y in zip(a, before))
            counts['groups'] += o.r32(olist + 0x14)
            if a != b:
                fail(f'{where}: the window after the draw: {first_difference(a, b, WIDTH)}; zoom {zoom[0]}; '
                     f'elements {[m[3] for m in made][:40]}')
            for kind, oe, pe, what in made:
                a, b = element_words(kind, oe, pe)
                if a != b:
                    fail(f'{where}: {what} after the draw: original {[hex(x) for x in a]}, '
                         f'port {[hex(x) for x in b]}')
        o.call(LIST_FREE, ecx=olist)
        p.probe_dl_list_free()
        o.call(POOL_FREE)
        p.probe_dl_pool_free()

    # scaleDraw alone: every frame of each table (and one past), each zoom, flip and table, at random places.
    v.fill(0, bytes(WIDTH * HEIGHT))
    for name, ot, pt, n in shapes:
        for frame in range(min(n + 1, 40)):
            if too_big(ot, n, frame):
                continue
            for _ in range(2):
                set_zoom(r.choice((0, 1)))
                x, y, flip, table = r.randint(-40, WIDTH), r.randint(-40, HEIGHT), r.choice((0, 1)), r.choice((None, 0))
                a = s32(o.call(SCALE_DRAW, stack_args=(ot, frame, x, y, flip, oxlat[0] if table == 0 else 0, 7)))
                b = p.probe_dl_scale_draw(pt.buf, frame, x, y, flip, pxlat[0] if table == 0 else None, 7)
                what = f'scaleDraw({name}, {frame}, {x}, {y}, flip {flip}, table {table}) zoom {zoom[0]}'
                if a != b:
                    fail(f'{what}: original {a:#x}, port {b:#x}')
                a, b = v.buffers(0)
                if a != b:
                    fail(f'{what}: {first_difference(a, b, WIDTH)}')
                counts['scale_draws'] += 1

    # The guard (FIX (A)): a type with no 0 stops at the element's end on the port, whose names' block is checked
    # alone (the original's strcpy reads on past the element).
    p.probe_dl_pool_init(0x100)
    p.probe_dl_pool_reset()
    p.probe_dl_set_globals(0, 0, bytes([0xee] * 0x24))
    name, ot, pt, n = shapes[0]
    pe = p.probe_dl_new(4, (I32 * 8)(10, 10, 0, 0, 1, 0), pt.buf, None)
    p.probe_dl_names(pe, b'ABCDEFGHIJKLMNOP')
    p.probe_dl_draw_one(pe)
    _, (_, names) = globals_state()
    if names != b'ABCDEFGHIJKLMNOP\0' + bytes([0xee] * 19):
        fail(f'the names with no 0: {names}')
    # A list given no groups (FIX (A): the original's block has no room for its group, which it writes past the
    # block's end, and its order entry lands on the group's count): one group, never another, on the port alone.
    if p.probe_dl_list_init(6, 0) != 0:
        fail('ElementBuffer::init(6, 0, 0) failed')
    p.probe_dl_pool_reset()
    p.probe_dl_list_op(0, 0, 0)
    for k in range(3):
        p.probe_dl_add(p.probe_dl_new(1, (I32 * 8)(fbits(50.0), fbits(50.0), fbits(10.0 + k), fbits(5.0), 7, k), None,
                                      None))
        p.probe_dl_list_op(1, 0, 0)
    p.probe_dl_list_op(3, 0, 0)
    p.probe_dl_list_op(4, 0, 0)
    state = (U32 * 64)()
    n = p.probe_dl_list_state(1, state)
    g = (I32 * 2)()
    p.probe_dl_globals(g, ctypes.create_string_buffer(0x24))
    if list(state[:6]) != [6, 3, 0, 1, 0, 0] or state[6] != 3 or g[1] != 1 or n != 6 + 7 + 1 + 3:
        fail(f'the list of no groups: {list(state[:n])}, MaxObjectsDrawn {g[1]}')
    p.probe_dl_list_free()
    p.probe_dl_pool_free()
    if stale_tables(p):
        fail(f'{stale_tables(p)} shape tables registered over')
    finish(True, f'ok: {counts}, elements by kind {dict(zip(KINDS, kinds))}')


if __name__ == '__main__':
    main()
