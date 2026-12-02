"""Every shape in the game's shape tables drawn by VFX_shape_draw and VFX_shape_translate_draw (vfxa.asm) on both
sides, against the original x86, pixel for pixel (docs/vfx.md, Shapes).

    .venv/bin/python tests/differential/test_vfx_shapes.py [count]

The tables: the .shp files in the .fst archives and every table in the sprite and art packet files, packet files
nested in packets included (read with the port's readers, checked against the original by the packet tests). For
each table, each shape is drawn four times into a cell of its own in one window: whole, and with a pane cut into it
on random sides, each plain and through a random translation table; then a few at random places across the
window's edges, in a pane larger than the window. Placeholder entries (an offset at the table's end, or a header with
no rows) read past the table: the port's table is in a buffer of exactly its size and reads 0 past it (FIX (A),
docs/sprites.md "Damaged shapes"), the original's has zeros after it. Entries whose offset is 0 take the table's own
"1.10" and count for a header, millions of pixels across: they are drawn in a pane the window's size. The original
draws a table's shapes in one run of a small loop (below). Compared: every result, the whole window, and each shape's bounds, origin, resolution and minxy.
`count` takes only the first tables (for a quick look; the test is all of them).
"""
import ctypes
import os
import random
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import SIGNATURES as FF_SIGNATURES, scratch  # noqa: E402
from original import ROOT, finish  # noqa: E402
from packfiles import SIGNATURES as PAK_SIGNATURES  # noqa: E402
from vfx import (SHAPE_BOUNDS, SHAPE_DRAW, SHAPE_LOOKASIDE, SHAPE_MINXY, SHAPE_ORIGIN, SHAPE_RESOLUTION,  # noqa: E402
                 SHAPE_XLAT_DRAW, U32, Table, Vfx, first_difference, s32, stale_tables)
from winfiles import fst_entries  # noqa: E402

READ = 1
ROW = 2048        # the window's width
MAX_ROWS = 1024   # and most height; a table that needs more is drawn in parts
OVERSIZED_ROWS = 256  # the window for a shape larger than that
RECORD = 7        # the original's records: function, five arguments, result
PAD = 0x10000     # zeros after each table on the original's side (below)

# The loop the original runs for a table: for each record (function, a1..a5, result) until a null function, call
# it (cdecl) with the five arguments and keep EAX. The VFX routines keep ESI.
LOOP = bytes.fromhex('8b742404'           # mov esi, [esp+4]
                     '8b06' '85c0' '741c'  # loop: mov eax, [esi]; test eax, eax; jz done
                     'ff7614' 'ff7610' 'ff760c' 'ff7608' 'ff7604'  # push [esi+20] .. [esi+4]
                     'ffd0' '83c414'      # call eax; add esp, 20
                     '894618' '83c61c'    # mov [esi+24], eax; add esi, 28
                     'ebde'               # jmp loop
                     'c3')                # done: ret


def fail(what):
    finish(False, f'FAIL: {what}')


def tables(probe, limit):
    """(name, table bytes) for every shape table, in a fixed order."""
    for name, (args, res) in list(FF_SIGNATURES.items()) + list(PAK_SIGNATURES.items()):
        fn = getattr(probe, name)
        fn.argtypes, fn.restype = args, res
    buf = ctypes.create_string_buffer(16 << 20)
    found = 0

    def table_in(data):
        if data[:4] == b'1.10':
            return data
        if data[6:10] == b'1.10':  # a 6-byte head before the table (Shape::init skips it)
            return data[6:]
        return None

    for path in sorted((ROOT / 'game' / 'install').glob('*.[fF][sS][tT]')):
        ff = probe.probe_ff_new()
        if probe.probe_ff_open(ff, str(path).encode()) != 0:
            fail(f'open {path.name}')
        for _, _, size, name in fst_entries(path):
            i = probe.probe_ff_openfast(ff, name.encode('latin-1'))
            n = probe.probe_ff_read(ff, i, buf, size)
            probe.probe_ff_closefast(ff, i)
            t = table_in(buf.raw[:n])
            if t:
                found += 1
                yield f'{path.name}:{name}', t
                if limit and found >= limit:
                    return
        probe.probe_ff_close(ff)
        probe.probe_ff_delete(ff)

    def packets(path, depth):
        pk = probe.probe_pak_new()
        if probe.probe_pak_open(pk, str(path).encode(), READ) != 0:
            fail(f'open {path}')
        fields = (ctypes.c_int32 * 13)()
        probe.probe_pak_fields(pk, fields)
        out = []
        for i in range(fields[0]):
            if probe.probe_pak_seek(pk, i) == 0:
                n = probe.probe_pak_read(pk, -1, buf)
                if n > 0:
                    out.append((str(i), buf.raw[:n]))
        probe.probe_pak_close(pk)
        probe.probe_pak_delete(pk)
        for i, d in out:
            if d[:4] == b'\xce\xfa\xed\xfe':  # a packet file in a packet
                inner = Path(f'inner{depth}.pak')
                inner.write_bytes(d)
                yield from ((f'{i}/{j}', e) for j, e in packets(inner, depth + 1))
            else:
                yield i, d

    for path in sorted((ROOT / 'game' / 'install' / 'data').rglob('*.[pP][aA][kK]')):
        if path.parent.name.lower() in ('sound', 'tiles'):
            continue
        for where, d in packets(path, 0):
            t = table_in(d)
            if t:
                found += 1
                yield f'{path.relative_to(ROOT / "game" / "install")}:{where}', t
                if limit and found >= limit:
                    return


def main():
    limit = int(sys.argv[1]) if len(sys.argv) > 1 else 0
    v = Vfx(room=ROW * MAX_ROWS)
    o, p = v.o, v.probe
    folder = scratch('vfx-shapes')
    loop = o.code(LOOP)
    otable = o.alloc(4 << 20)
    orecords = o.alloc(4 << 20)
    oxlat = o.alloc(256)
    max_records = (4 << 20) // (4 * RECORD) - 1
    win = v.windows[0]
    r = random.Random(27)
    info = (U32 * 4)()
    counts = dict(tables=0, shapes=0, draws=0, empty=0, outside=0, pixels=0, past=0)
    counts['header only'] = counts['oversized'] = counts['at the head'] = 0

    def run(name, t, ot, cells, rows):
        """Draw one window's worth: `cells` are (kind, pane, index, x, y, what)."""
        height = max(rows, 1)
        v.window(0, ROW, height)
        v.fill(0, bytes(ROW * height))
        xlat = bytes(r.randrange(256) for _ in range(256))
        o.write(oxlat, xlat)
        v.call(SHAPE_LOOKASIDE, oxlat)
        p.probe_vfx_shape_lookaside(xlat)
        recs, prec = bytearray(), []
        for kind, pane, index, x, y, _ in cells:
            # Each record's pane is its own 20 bytes after the records.
            recs += struct.pack('<7I', SHAPE_XLAT_DRAW if kind else SHAPE_DRAW, 0, ot, index & 0xffffffff,
                                x & 0xffffffff, y & 0xffffffff, 0)
            prec += [kind, *pane, index, x, y, 0]
        recs += bytes(4 * RECORD)
        panes = orecords + len(recs)
        for i, (_, pane, *_rest) in enumerate(cells):
            struct.pack_into('<I', recs, i * 4 * RECORD + 4, panes + 20 * i)
        recs += b''.join(struct.pack('<Iiiii', win, *pane) for _, pane, *_ in cells)
        o.write(orecords, bytes(recs))
        o.call(loop, stack_args=(orecords,), count=2_000_000_000)
        pr = (ctypes.c_int32 * len(prec))(*prec)
        p.probe_vfx_shape_batch(v.pbuf[0], ROW - 1, height - 1, t, pr, len(cells))
        got = struct.unpack(f'<{len(cells) * RECORD}I', o.read(orecords, 4 * RECORD * len(cells)))
        for i, cell in enumerate(cells):
            a, b = s32(got[i * RECORD + 6]), pr[i * 9 + 8]
            if a != b:
                fail(f'{name}: {cell[5]}: original {a}, port {b}')
            counts['empty'] += a == -4
            counts['outside'] += a == -3
        a, b = v.buffers(0)
        if a != b:
            at = next(i for i in range(len(a)) if a[i] != b[i])
            px, py = at % ROW, at // ROW
            where = [(c[5], c[1], c[3], c[4]) for c in cells if c[1][0] <= px <= c[1][2] and c[1][1] <= py <= c[1][3]]
            fail(f'{name}: {first_difference(a, b, ROW)}; drawn there: {where}')
        counts['draws'] += len(cells)
        counts['pixels'] += len(a)

    def header_numbers(name, pt, count):
        """Each shape's bounds, origin, resolution and minxy, the original's in one run of the loop."""
        fns = (SHAPE_BOUNDS, SHAPE_ORIGIN, SHAPE_RESOLUTION, SHAPE_MINXY)
        for first in range(0, count, max_records // 4):
            part = range(first, min(count, first + max_records // 4))
            recs = b''.join(struct.pack('<7I', f, otable, i, 0, 0, 0, 0) for i in part for f in fns)
            o.write(orecords, recs + bytes(4 * RECORD))
            o.call(loop, stack_args=(orecords,), count=2_000_000_000)
            got = struct.unpack(f'<{len(recs) // 4}I', o.read(orecords, len(recs)))
            for k, i in enumerate(part):
                p.probe_vfx_shape_info(pt, i, info)
                a = [got[(4 * k + j) * RECORD + 6] for j in range(4)]
                if a != list(info):
                    fail(f'{name}: shape {i}: bounds, origin, resolution, minxy original {a}, port {list(info)}')

    def draw_table(name, t, pt):
        """Every shape of one table, as above."""
        counts['tables'] += 1
        count = struct.unpack_from('<I', t, 4)[0]
        cells, x, y, shelf = [], 0, 0, 0
        headers = []
        for i in range(count):
            off = struct.unpack_from('<I', t, 8 + 8 * i)[0]
            counts['past'] += off >= len(t)
            counts['header only'] += off + 24 == len(t)
            xmin, ymin, xmax, ymax = struct.unpack('<4i', (t[off + 8:off + 24] + bytes(16))[:16])  # 0 past the table
            headers.append((xmin, ymin, xmax, ymax))
        header_numbers(name, pt, count)
        oversized = []
        for i, (xmin, ymin, xmax, ymax) in enumerate(headers):
            w, h = max(xmax - xmin + 1, 1), max(ymax - ymin + 1, 1)
            cw, ch = w + 4, h + 4
            if cw > ROW or ch > MAX_ROWS:
                # Larger than the window: in the game's data, only entries whose offset is 0, so their "header"
                # is the table's own "1.10" and count. Drawn below, cut by a pane the window's size.
                oversized.append(i)
                continue
            for kind in (0, 1):
                for cut in (False, True):
                    if x + cw > ROW:
                        x, y, shelf = 0, y + shelf, 0
                    if y + ch > MAX_ROWS or len(cells) >= max_records - 8:
                        run(name, pt, otable, cells, y + shelf)
                        cells, x, y, shelf = [], 0, 0, 0
                    pane = [x, y, x + cw - 1, y + ch - 1]
                    if cut:  # cut into the shape on random sides
                        sides = r.randrange(1, 16)
                        if sides & 1:
                            pane[0] = x + 2 + r.randrange(0, w)
                        if sides & 2:
                            pane[1] = y + 2 + r.randrange(0, h)
                        if sides & 4:
                            pane[2] = x + 2 + w - 1 - r.randrange(0, w)
                        if sides & 8:
                            pane[3] = y + 2 + h - 1 - r.randrange(0, h)
                    sx, sy = x + 2 - xmin - pane[0], y + 2 - ymin - pane[1]
                    cells.append((kind, pane, i, sx, sy, f'shape {i} {("whole", "cut")[cut]}'
                                  f'{(" translated" if kind else "")}'))
                    x += cw
                    shelf = max(shelf, ch)
        normal = [i for i in range(count) if i not in oversized]
        if normal:
            rows = y + shelf
            # A few across the window's edges and corners, in a pane larger than the window.
            for _ in range(4):
                i = r.choice(normal)
                xmin, ymin, xmax, ymax = headers[i]
                px, py = r.choice((-xmax, ROW - xmin - 1, r.randrange(ROW))), r.choice((-ymax, rows - ymin - 1, 0))
                px += r.randrange(-3, 4)
                py += r.randrange(-3, 4)
                cells.append((r.randrange(2), [-40, -40, ROW + 40, rows + 40], i, px + 40, py + 40,
                              f'shape {i} at the edge ({px}, {py})'))
            run(name, pt, otable, cells, rows)
        for i in oversized:
            xmin, ymin, xmax, ymax = headers[i]
            counts['oversized'] += 1
            counts['at the head'] += struct.unpack_from('<I', t, 8 + 8 * i)[0] == 0
            run(name, pt, otable, [(kind, [0, 0, ROW - 1, OVERSIZED_ROWS - 1], i, 2 - xmin, 2 - ymin,
                                    f'shape {i} ({xmax - xmin + 1} by {ymax - ymin + 1}) in a window-sized pane'
                                    f'{(" translated" if kind else "")}') for kind in (0, 1)], OVERSIZED_ROWS)
        counts['shapes'] += count

    for name, t in tables(p, limit):
        # Some entries are placeholders: their offset is the table's end, or their header is its last 24 bytes
        # with no rows after it. Drawing one reads past the table: the port reads 0 there (its table is exactly
        # its size, FIX (A)), and the original's table has zeros after it (a zero ends a row).
        o.write(otable, t + bytes(PAD))
        with Table(p, t) as pt:
            draw_table(name, t, pt)
        if counts['tables'] % 2000 == 0:
            print(f'{counts["tables"]:,} tables, {counts["shapes"]:,} shapes', flush=True)
    if stale_tables(p):
        fail(f'{stale_tables(p)} tables registered over ones never forgotten')
    os.chdir(ROOT)
    os.chdir(folder.parent)
    shutil.rmtree(folder, ignore_errors=True)
    finish(True, f'ok: {counts["tables"]:,} tables, {counts["shapes"]:,} shapes ({counts["past"]:,} placeholders past '
                 f'the table\'s end, {counts["header only"]:,} with a header and no rows, {counts["oversized"]:,} '
                 f'larger than the window, {counts["at the head"]:,} of them at the table\'s head), '
                 f'{counts["draws"]:,} draws '
                 f'({counts["empty"]:,} empty, {counts["outside"]:,} outside their pane), '
                 f'{counts["pixels"]:,} pixels, the same as the original')


if __name__ == '__main__':
    main()
