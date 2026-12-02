"""The game's own sprite drawing over VFX (docs/sprites.md) on both sides, against the original x86, pixel for pixel:
the shapes of the tables drawn, filled and transformed; every terrain and overlay tile; and the interface's blends.

    .venv/bin/python tests/differential/test_sprites.py [count]

By default (diff_sprites) every 16th shape table is drawn, with every tile and every other call; test_sprites_all.py
(diff_sprites_all, about 30 minutes) draws every table.

- **Pixels and blends:** 4,000 AG_pixel_write, 9,000 CopySprite, 3,000 AG_StatusBar and 3,000 DrawTransparent calls
  across random panes. DrawTransparent's panes are upright, since the original's runs away on inverted ones.
- **The tile packets:** every terrain tile (VFX_nTile_draw) copied, filled and hazed, whole and cut. Every overlay
  tile (fastShapeDraw) plain and recolored, whole and cut. A third of the overlay tiles are drawn again made into
  alpha shapes, their first run split to start with the word 1; none of the game's is one.
- **The shape tables** (test_vfx_shapes.py's: every .shp in the archives and every table in the sprite and art
  packet files). Each shape goes into a cell of its own:
  - drawn whole and cut by a pane on random sides, plain and recolored through a random table;
  - filled once;
  - transformed twice (mirrored or not, full size or half, plain or recolored).
  A few go at random places across the window's edges. The shapes larger than the window (the ones whose offset is 0)
  go in a pane the window's size.
- **Shape::init** on every 7th table, with and without a 6-byte head, at its size and cut short.

Alpha shapes blend through AlphaTable, set to the same random bytes on both sides. The original's window is at
0x80101000, where the recolored draw's pointer test lets a cut shape go on past a skip, as under Windows 9x. There is
room before and after the window for the rows and columns the clip lets the original write past it. Only the window
is compared (FIX (A): the port drops those writes). `count` takes only the first tables and tiles;
SPRITES_ALONE=1 redraws a failing window's pieces one by one.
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
from original import ROOT, finish  # noqa: E402
from packfiles import SIGNATURES as PAK_SIGNATURES  # noqa: E402
from test_vfx_shapes import MAX_ROWS, OVERSIZED_ROWS, PAD, ROW, tables  # noqa: E402
from vfx import I32, P, Table, Vfx, first_difference, s32, stale_tables  # noqa: E402

AG_SHAPE_DRAW, AG_SHAPE_LOOKASIDE, AG_SHAPE_XLAT_DRAW = 0x006b7f00, 0x006b83c0, 0x006b83d0
AG_PIXEL_WRITE, SHAPE_INIT = 0x006b6ed0, 0x006b4f50
AG_SHAPE_FILL, AG_SHAPE_XLAT_FILL = 0x006b7930, 0x006b7be0
AG_SHAPE_TRANSFORM, AG_SHAPE_XLAT_TRANSFORM, COPY_SPRITE = 0x006b7220, 0x006b73f0, 0x006b75c0
FNS = (AG_SHAPE_DRAW, AG_SHAPE_XLAT_DRAW, AG_PIXEL_WRITE, AG_SHAPE_FILL, AG_SHAPE_XLAT_FILL, AG_SHAPE_TRANSFORM,
       AG_SHAPE_XLAT_TRANSFORM, COPY_SPRITE, 0x006b6d00, 0x006b6f20, 0x006b5dd0, 0x006b89b0)
KIND_NAMES = ('draw', 'recolored draw', 'pixel', 'fill', 'recolored fill', 'transform', 'recolored transform',
              'CopySprite', 'status bar', 'DrawTransparent', 'overlay tile', 'terrain tile')
TEMP_SIZE = 0x1fa40
# The original runs records of 10 (function, eight arguments, result): for each until a null function, call it
# (cdecl) with the eight and keep EAX.
LOOP8 = bytes.fromhex('8b742404' '8b06' '85c0' '7425'
                      'ff7620' 'ff761c' 'ff7618' 'ff7614' 'ff7610' 'ff760c' 'ff7608' 'ff7604'
                      'ffd0' '83c420' '894624' '83c628' 'ebd5' 'c3')
REC = 10
ALPHA_TABLE, ALPHA_SIZE = 0x007f09d0, 0x118 * 256
WINDOW_AT = 0x80101000  # the original's window buffer
BEFORE = 0x100000

SIGNATURES = {
    'probe_sprite_lookaside': ([P], None),
    'probe_alpha_table_set': ([P], None),
    'probe_sprite_batch': ([P, I32, I32, P, ctypes.POINTER(I32), I32, P, P], None),
    'probe_shape_init': ([P, I32, ctypes.POINTER(I32)], I32),
}


def fail(what):
    finish(False, f'FAIL: {what}')


def tile_items(probe, limit):
    """(name, bytes) for every item of the tile packets: terrain tiles, and overlay tiles (DNAH)."""
    for name, (args, res) in PAK_SIGNATURES.items():
        fn = getattr(probe, name)
        fn.argtypes, fn.restype = args, res
    buf = ctypes.create_string_buffer(16 << 20)
    found = 0
    for path in sorted((ROOT / 'game' / 'install' / 'data' / 'tiles').glob('*.[pP][aA][kK]')):
        pk = probe.probe_pak_new()
        if probe.probe_pak_open(pk, str(path).encode(), 1) != 0:
            fail(f'open {path}')
        fields = (ctypes.c_int32 * 13)()
        probe.probe_pak_fields(pk, fields)
        for i in range(fields[0]):
            if probe.probe_pak_seek(pk, i) == 0:
                n = probe.probe_pak_read(pk, -1, buf)
                if n > 8:
                    found += 1
                    yield f'{path.name}:{i}', buf.raw[:n]
                    if limit and found >= limit:
                        break
        probe.probe_pak_close(pk)
        probe.probe_pak_delete(pk)
        if limit and found >= limit:
            return


SAMPLE = 16  # every 16th shape table by default; test_sprites_all.py takes them all


def main(every=SAMPLE):
    limit = int(sys.argv[1]) if len(sys.argv) > 1 else 0
    v = Vfx(room=ROW * MAX_ROWS)
    o, p = v.o, v.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    # Room before the window too: a pixel at a negative y lands before it.
    o.uc.mem_map(WINDOW_AT - 0x1000 - BEFORE, BEFORE + (ROW * (MAX_ROWS + 2) + 0x2000 + 0xfff) & ~0xfff)
    v.obuf[0] = WINDOW_AT
    folder = scratch('sprites')
    loop = o.code(LOOP8)
    otable = o.alloc(4 << 20)
    orecords = o.alloc(4 << 20)
    otemp, ptemp = o.alloc(TEMP_SIZE), ctypes.create_string_buffer(TEMP_SIZE)
    # A third of it 255, DrawTransparent's transparent color.
    source = bytes(255 if rs.random() < 0.33 else rs.randrange(256) for rs in [random.Random(31)]
                   for _ in range(256 * 256))
    osource, psource = o.alloc(len(source) + 0x10000), ctypes.create_string_buffer(source + bytes(0x10000))
    o.write(osource, source + bytes(0x10000))
    oxlat = o.alloc(256)
    oshape = o.alloc(0x14)
    oout = o.alloc(16 << 20)
    max_records = (4 << 20) // (4 * REC) - 1
    win = v.windows[0]
    r = random.Random(30)
    alpha = bytes(r.randrange(256) for _ in range(ALPHA_SIZE))
    o.write(ALPHA_TABLE, alpha)
    p.probe_alpha_table_set(alpha)
    counts = dict(tables=0, shapes=0, alpha=0, draws=0, pixels=0, oversized=0, inits=0, writes=0, tiles=0)
    counts['alpha tiles'] = counts['alpha copies'] = counts['terrain tiles'] = counts['empty overlay tiles'] = 0
    kinds = [0] * len(FNS)

    def run(name, ot, pt, cells, rows):
        """Draw one window's worth: `cells` are (kind, pane, (arguments), what); KIND_NAMES for the kinds."""
        height = max(rows, 1)
        v.window(0, ROW, height)
        v.fill(0, bytes(r.randrange(256) for _ in range(64)) * (ROW * height // 64 + 1))
        o.write(WINDOW_AT + ROW * height, bytes(ROW * 2))
        xlat = bytes(r.randrange(256) for _ in range(256))
        o.write(oxlat, xlat)
        v.call(AG_SHAPE_LOOKASIDE, oxlat)
        p.probe_sprite_lookaside(xlat)
        recs, prec = bytearray(), []
        for kind, pane, args, _ in cells:
            if kind == 2:
                oargs = (0, *args, 0, 0, 0, 0)
            elif kind < 5:
                oargs = (0, ot, *args, 0, 0, 0)
            elif kind < 7:
                oargs = (0, ot, *args[:3], otemp, *args[3:])
            elif kind == 7:
                oargs = (0, osource, *args)
            elif kind == 8:
                oargs = (0, *args, 0)
            elif kind == 9:  # the source window's address is filled in below
                oargs = (0, 0, *args[:4], 0, 0)
            elif kind == 10:
                oargs = (0, ot, *args[:3], oxlat if args[3] else 0, 0, 0)
            else:
                oargs = (0, ot, *args[1:3], oxlat if args[3] == 1 else args[3], 0, 0, 0)
            recs += struct.pack('<10I', FNS[kind], *(a & 0xffffffff for a in oargs), 0)
            prec += [kind, *pane, *args] + [0] * (7 - len(args))
            kinds[kind] += 1
        recs += bytes(4 * REC)
        panes = orecords + len(recs)
        for i in range(len(cells)):
            struct.pack_into('<I', recs, i * 4 * REC + 4, panes + 20 * i)
        recs += b''.join(struct.pack('<Iiiii', win, *pane) for _, pane, *_ in cells)
        for i, (kind, _, args, _) in enumerate(cells):
            if kind == 9:
                struct.pack_into('<I', recs, i * 4 * REC + 8, orecords + len(recs))
                recs += struct.pack('<IiiII', osource, args[4], args[5], 0, 0)
        o.write(orecords, bytes(recs))
        o.call(loop, stack_args=(orecords,), count=4_000_000_000)
        pr = (ctypes.c_int32 * len(prec))(*prec)
        p.probe_sprite_batch(v.pbuf[0], ROW - 1, height - 1, pt, pr, len(cells), ptemp, psource)
        results = struct.unpack_from(f'<{REC * len(cells)}i', o.read(orecords, 4 * REC * len(cells)))
        for i, (kind, _, args, what) in enumerate(cells):
            if kind in (9, 10, 11) and results[i * REC + 9] != pr[i * 12 + 11]:
                fail(f'{name}: {what} returned {pr[i * 12 + 11]}, the original {results[i * REC + 9]}')
        a, b = v.buffers(0)
        if a != b and os.environ.get('SPRITES_ALONE') and len(cells) > 1:
            for cell in cells:  # which one: each alone
                run(name, ot, pt, [cell], rows)
        if a != b:
            at = next(i for i in range(len(a)) if a[i] != b[i])
            px, py = at % ROW, at // ROW
            where = [(KIND_NAMES[c[0]], c[3], c[1], c[2]) for c in cells
                     if c[1][0] - 2 <= px <= c[1][2] + 2 and c[1][1] - 2 <= py <= c[1][3] + 2]
            fail(f'{name}: {first_difference(a, b, ROW)}; drawn there: {where[:4]}')
        counts['draws'] += len(cells)
        counts['pixels'] += len(a)

    def shape_init(name, block, size):
        o.write(oout, block)
        o.write(oshape, struct.pack('<5I', 1, 0, 0, 0, 0))
        a = s32(o.call(SHAPE_INIT, ecx=oshape, stack_args=(oout, 0x1234, size & 0xffffffff)))
        fl, sh, _, _, ow = struct.unpack('<5I', o.read(oshape, 0x14))
        want = [-2 if fl == 1 else (fl - oout if fl else -1), sh - oout if sh else -1, int(ow != 0)]
        got = (ctypes.c_int32 * 3)()
        pb = ctypes.create_string_buffer(block, max(len(block), size))  # the block holds the size it is said to
        c = p.probe_shape_init(pb, size, got)
        if (a, want) != (c, list(got)):
            fail(f'{name}: Shape::init(size {size}): original {a} {want}, port {c} {list(got)}')
        counts['inits'] += 1

    # AG_pixel_write: strictly inside its pane, the window unchecked.
    cells = []
    for i in range(4000):
        x0, y0 = r.randint(-20, 300), r.randint(-20, 200)
        pane = [x0, y0, x0 + r.randint(-3, 60), y0 + r.randint(-3, 60)]
        cells.append((2, pane, (r.randint(-10, 70), r.randint(-10, 70), r.randrange(256)), f'pixel {i}'))
    run('AG_pixel_write', 0, None, cells, 260)
    counts['writes'] = len(cells)
    # CopySprite on its own: blocks of a random source, anywhere across random panes' edges.
    for part in range(6):
        cells = []
        for i in range(1500):
            x0, y0 = r.randint(-40, 400), r.randint(-40, 200)
            pane = [x0, y0, x0 + r.randint(-3, 300), y0 + r.randint(-3, 200)]
            wd, ht = r.choice((r.randint(-2, 4), r.randint(1, 256))), r.choice((r.randint(-2, 4), r.randint(1, 256)))
            args = (r.randint(-300, 500), r.randint(-300, 300), wd, ht, r.randrange(2), r.randrange(2))
            cells.append((7, pane, args, f'CopySprite {args}'))
        run(f'CopySprite part {part}', 0, None, cells, 260)
    # Status bars (the game's colors and a few others, fills of every size, backward ones) and DrawTransparent
    # blocks no larger than their source, across random panes.
    for part in range(4):
        cells = []
        for i in range(1500):
            x0, y0 = r.randint(-40, 400), r.randint(-40, 200)
            pane = [x0, y0, x0 + r.randint(-3, 300), y0 + r.randint(-3, 200)]
            if i % 2:
                bx, by = r.randint(-60, 680), r.randint(-60, 280)
                args = (bx, by, bx + r.randint(-80, 80), by + r.randint(-12, 12),
                        r.choice((0x109, 0x10a, r.randrange(0x118))), r.randint(-20, 90))
                cells.append((8, pane, args, f'status bar {args}'))
            else:
                # Upright panes that start inside the window: with its far edge before its near one, the original's
                # width goes negative and its loop runs through 2^32 (the port draws nothing, FIX (A)).
                x0, y0 = r.randint(-40, ROW - 1), r.randint(-40, 259)
                pane = [x0, y0, x0 + r.randint(0, 300), y0 + r.randint(0, 200)]
                sw, sh = r.randint(1, 256), r.randint(1, 256)
                args = (r.randint(-300, 500), r.randint(-300, 300), r.randint(0, sw), r.randint(1, sh), sw - 1, sh - 1)
                cells.append((9, pane, args, f'DrawTransparent {args}'))
        run(f'status bars and DrawTransparent part {part}', 0, None, cells, 260)

    # The tile packets: terrain tiles (VFX_nTile_draw) copied, filled and hazed; overlay tiles (DNAH shapes,
    # fastShapeDraw) plain and recolored, and a share of them again as alpha shapes. Each whole and cut, in a window
    # of its own (each is a table of its own).
    def tile_cells(name, t, kind, modes):
        if kind == 10:
            ox, oy, rows, width = struct.unpack_from('<hhHH', t, 0x14)
        else:
            ox, oy, rows, width = t[0], t[1], t[2], t[3]
        # The port's tile is exactly its size (FIX (A): read only inside it); the original's has zeros after it.
        o.write(otable, t + bytes(PAD))
        table = Table(p, t)
        pt = table.buf
        cw, ch, cells = width + 1 + 6, rows + 6, []
        per = MAX_ROWS // ch  # cells to a window
        for k, (cut, mode) in enumerate((c, m) for c in (0, 1) for m in modes):
            if k and k % per == 0:
                run(name, otable, pt, cells, len(cells) * ch)
                cells = []
            top = len(cells) * ch
            pane = [1, top + 1, cw - 2, top + ch - 2]
            if cut:
                sides = r.randrange(1, 16)
                if sides & 1:
                    pane[0] = 3 + r.randrange(0, width + 1)
                if sides & 2:
                    pane[1] = top + 3 + r.randrange(0, max(rows, 1))
                if sides & 4:
                    pane[2] = 3 + width - r.randrange(0, width + 1)
                if sides & 8:
                    pane[3] = top + 3 + rows - 1 - r.randrange(0, max(rows, 1))
                if kind == 11 and pane[3] < pane[1]:
                    # Upright: with its bottom above its top, the original's terrain tile draw counts its rows down
                    # through 2^32 (the port draws nothing, FIX (A)).
                    pane[1], pane[3] = pane[3], pane[1]
            # From the pane's corner (as clipped to 0), to the shape's origin.
            args = (0, 3 - pane[0] + ox, top + 3 - pane[1] + oy, mode)
            cells.append((kind, pane, args, f'{name} {("whole", "cut")[cut]} mode {mode}'))
        run(name, otable, pt, cells, len(cells) * ch)
        table.forget()

    for name, t in tile_items(p, limit):
        if t[:4] != b'DNAH':
            counts['terrain tiles'] += 1
            tile_cells(name, t, 11, (0, -1, 1))
            continue
        if len(t) < 0x20:
            # A table of one shape whose offset is the item's own end (one in each zoomed packet): no shape to draw.
            counts['empty overlay tiles'] += 1
            continue
        counts['tiles'] += 1
        first = 0x10 + struct.unpack_from('<H', t, 0x1c)[0]
        counts['alpha tiles'] += struct.unpack_from('<H', t, first)[0] == 1
        tile_cells(name, t, 10, (0, 1))
        if counts['tiles'] % 3 == 0 and 2 <= t[first] < 0x80:
            # As an alpha shape: the first row's opening run (n of color c) split into the word 1 (a run of 1 of
            # color 0) and n - 1 of c, the later rows' offsets moved along to match.
            counts['alpha copies'] += 1
            n, c = t[first], t[first + 1]
            a = bytearray(t[:first] + bytes((1, 0, n - 1, c)) + t[first + 2:])
            for e in range(0x1c, first, 2):
                at = struct.unpack_from('<H', a, e)[0]
                if 0x10 + at > first:
                    struct.pack_into('<H', a, e, at + 2)
            tile_cells(name + ' as alpha', bytes(a), 10, (0, 1))
    for k, (name, t) in enumerate(tables(p, limit)):
        if k % every:
            continue
        count = struct.unpack_from('<I', t, 4)[0]
        # The port's table is exactly its size (FIX (A): read only inside it); the original's has zeros after it.
        o.write(otable, t + bytes(PAD))
        table = Table(p, t)
        pt = table.buf
        counts['tables'] += 1
        if counts['tables'] % 7 == 1:  # Shape::init on a share of the tables (each is the same few checks)
            for size in (len(t), 8 * count + 8, 8 * count + 9, 0):
                shape_init(name, t[:64 << 10] + bytes(16), size)
                shape_init(name, b'\x01\x02\x03\x04\x05\x06' + t[:64 << 10] + bytes(16), size)
        headers = []
        for i in range(count):
            off = struct.unpack_from('<I', t, 8 + 8 * i)[0]
            xmin, ymin, xmax, ymax = struct.unpack('<4i', (t[off + 8:off + 24] + bytes(16))[:16])  # 0 past the table
            headers.append((xmin, ymin, xmax, ymax))
            counts['alpha'] += t[off + 0x18:off + 0x1a] == b'\x03\x00'
        cells, x, y, shelf, oversized = [], 0, 0, 0, []
        for i, (xmin, ymin, xmax, ymax) in enumerate(headers):
            w, h = max(xmax - xmin + 1, 1), max(ymax - ymin + 1, 1)
            cw, ch = w + 6, h + 6
            if cw > ROW or ch > MAX_ROWS:
                oversized.append(i)
                continue
            # Each shape: drawn whole and cut, plain and recolored; filled once; transformed twice (mirrored or
            # not, full size or half, plain or recolored, picked at random).
            variants = [(0, False), (0, True), (1, False), (1, True), (r.choice((3, 4)), r.random() < 0.5)]
            variants += [(r.choice((5, 6)), r.random() < 0.5) for _ in range(2)]
            for kind, cut in variants:
                if x + cw > ROW:
                    x, y, shelf = 0, y + shelf, 0
                if y + ch > MAX_ROWS or len(cells) >= max_records - 16:
                    run(name, otable, pt, cells, y + shelf)
                    cells, x, y, shelf = [], 0, 0, 0
                pane = [x + 1, y + 1, x + cw - 2, y + ch - 2]
                if cut:
                    sides = r.randrange(1, 16)
                    if sides & 1:
                        pane[0] = x + 3 + r.randrange(0, w)
                    if sides & 2:
                        pane[1] = y + 3 + r.randrange(0, h)
                    if sides & 4:
                        pane[2] = x + 3 + w - 1 - r.randrange(0, w)
                    if sides & 8:
                        pane[3] = y + 3 + h - 1 - r.randrange(0, h)
                what = f'shape {i} {("whole", "cut")[cut]} {KIND_NAMES[kind]}'
                if kind < 5:
                    # The draw's coordinates are the window's, not the pane's.
                    cells.append((kind, pane, (i, x + 3 - xmin, y + 3 - ymin), what))
                else:
                    # CopySprite's are from the pane's corner; mirrored, the shape's right edge goes there.
                    flip, full = r.randrange(2), r.randrange(2)
                    hx = xmax if flip else -xmin
                    tx = x + 3 + (hx if full else (xmax >> 1 if flip else -(xmin >> 1))) - pane[0]
                    ty = y + 3 - (ymin if full else ymin >> 1) - pane[1]
                    cells.append((kind, pane, (i, tx, ty, flip, full), f'{what} flip {flip} full {full}'))
                x += cw
                shelf = max(shelf, ch)
        normal = [i for i in range(count) if i not in oversized]
        if normal:
            rows = y + shelf
            for _ in range(6):
                i = r.choice(normal)
                xmin, ymin, xmax, ymax = headers[i]
                px = r.choice((-xmax, ROW - xmin - 1, r.randrange(ROW))) + r.randrange(-3, 4)
                py = r.choice((-ymax, rows - ymin - 1, 0)) + r.randrange(-3, 4)
                pane = r.choice(([-40, -40, ROW + 40, rows + 40], [5, 3, ROW - 2, rows - 2], [r.randrange(-5, 50),
                                 r.randrange(-5, 50), r.randrange(-60, ROW), r.randrange(-60, rows + 2)]))
                kind = r.choice((0, 1, 3, 4, 5, 6))
                args = (i, px, py) if kind < 5 else (i, px, py, r.randrange(2), r.randrange(2))
                cells.append((kind, pane, args, f'shape {i} {KIND_NAMES[kind]} {args} in {pane}'))
            run(name, otable, pt, cells, rows)
        for i in oversized:
            xmin, ymin, xmax, ymax = headers[i]
            counts['oversized'] += 1
            run(name, otable, pt, [(kind, [0, 0, ROW - 1, OVERSIZED_ROWS - 1], (i, 2 - xmin, 2 - ymin),
                                    f'shape {i} ({xmax - xmin + 1} by {ymax - ymin + 1}) in a window-sized pane '
                                    f'{KIND_NAMES[kind]}') for kind in (0, 1, 3, 4)], OVERSIZED_ROWS)
        table.forget()
        counts['shapes'] += count
        if counts['tables'] % 2000 == 0:
            print(f'{counts["tables"]:,} tables, {counts["shapes"]:,} shapes', flush=True)
    if stale_tables(p):
        fail(f'{stale_tables(p)} tables registered over ones never forgotten')
    os.chdir(ROOT)
    os.chdir(folder.parent)
    shutil.rmtree(folder, ignore_errors=True)
    finish(True, f'ok: {counts["terrain tiles"]:,} terrain tiles, {counts["tiles"]:,} overlay tiles ({counts["alpha tiles"]:,} '
                 f'alpha, {counts["alpha copies"]:,} drawn again as alpha shapes; {counts["empty overlay tiles"]} empty ones left out), '
                 f'{counts["tables"]:,} tables, {counts["shapes"]:,} shapes ({counts["alpha"]:,} alpha, '
                 f'{counts["oversized"]:,} larger than the window); '
                 + ', '.join(f'{n:,} {KIND_NAMES[k]}' for k, n in enumerate(kinds)) +
                 f'; {counts["inits"]:,} Shape::init calls; {counts["pixels"]:,} pixels, the same as the original')


if __name__ == '__main__':
    main()
