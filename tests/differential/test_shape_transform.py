"""VFX_shape_transform (shapes scaled and turned) and VFX_shape_remap_colors (a shape recolored in place), both never
called, against the original x86 on the game's own shapes (docs/vfx.md, "Rotation and the math").

    .venv/bin/python tests/differential/test_shape_transform.py [tables (default 3,000; 0 for all)]

The tables are test_vfx_shapes.py's (the .shp files in the .fst archives and the sprite and art packet files), in
order: the first 3,000 here, all 65,775 in test_shape_transform_all.py (about 30 minutes). From each, random shapes:
- VFX_shape_transform into a window of random pixels through a random pane: unscaled and unturned (VFX_shape_draw),
  angles all the way round (the quarter turns too), scales from 0 to 4 and negative, plain and through the
  lookaside, and with the buffer already drawn (flags bit 1); the window, the buffer and the result compared. The
  port's table and buffer are each exactly their size (FIX (A), docs/sprites.md "Damaged shapes": the port reads 0
  past them and writes nothing there); the original's lie in zeros, where a damaged shape paints past its box. Where the original stops on a
  divide error (very large scales), the rows drawn before are compared and the port must return. A draw where the
  original reads a texel outside the picture and its zeros (a scale of thousands, whose steps run far past it) isn't
  compared: the original reads whatever memory holds there (counted; a memory hook watches the span loop's reads).
- VFX_shape_remap_colors through a random lookaside table: the table's bytes compared after (the original goes on
  past a damaged shape's end; a shape that would send it far past is recolored by the port alone, which must end).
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
from unicorn import UC_HOOK_MEM_READ, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402
from vfx import I32, P, SHAPE_LOOKASIDE, SHAPE_RESOLUTION, Table, Vfx, first_difference, stale_tables  # noqa: E402

TRANSFORM, REMAP = 0x0076e42d, 0x0076f3d4
CODE = (0x0076e42d, 0x0076efd9)
MARGIN = 0x10000
TRACE = os.environ.get('MCG_TRACE') == '1'  # each call named before it runs (to find a crash)
SIGNATURES = {
    'probe_vfx_shape_transform': ([I32, P, I32, I32, I32, P, I32, I32, I32, I32], I32),
    'probe_vfx_shape_remap_colors': ([P, I32], I32),
    'probe_vfx_shape_count': ([P], I32),
}


def fail(what):
    finish(False, f'FAIL: {what}')


def main(limit=None):
    if limit is None:
        limit = int(sys.argv[1]) if len(sys.argv) > 1 else 3000  # 0: every table (test_shape_transform_all.py)
    v = Vfx(room=0x80000)
    o, p = v.o, v.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    folder = scratch('shape-transform')
    os.chdir(folder)
    r = random.Random(36)
    otable = o.alloc(4 << 20)
    obuf = o.alloc(MARGIN * 2 + 0x80000)
    olook = o.alloc(256)
    counts = dict(tables=0, transforms=0, remaps=0, stops=0, big=0, pixels=0)
    counts['reads past'] = counts['remaps skipped'] = counts['damaged remapped'] = counts['remaps past'] = 0
    counts['painted past'] = 0
    # The original's texel reads (in the span loop) that land outside the picture and its zeros: there it reads
    # whatever memory holds and the port 0 (FIX (A)), so that draw isn't compared.
    # A read outside the picture itself but in its zeros is compared, unless a damaged shape painted into them.
    past = [False, False]
    region = [0, 0, 0, 0]

    def on_read(uc, access, address, size, value, data):
        eip = uc.reg_read(UC_X86_REG_EIP)
        if size == 1 and 0x0076ec1b <= eip < 0x0076ed6d:  # a texel (not the step table's 4-byte reads)
            if not region[0] <= address < region[1]:
                past[0] = True
            elif not region[2] <= address < region[3]:
                past[1] = True

    o.uc.hook_add(UC_HOOK_MEM_READ, on_read)
    def transform_table(name, table, ptable):
        """Three shapes of one table turned and scaled, one recolored."""
        shapes = p.probe_vfx_shape_count(ptable)
        if shapes <= 0:
            return
        for _ in range(3):
            shape = r.randrange(shapes)
            size = v.call(SHAPE_RESOLUTION, otable, shape) & 0xffffffff
            w, h = size >> 16, size & 0xffff
            if w * h > 0x80000:
                counts['big'] += 1
                continue
            width, height = r.choice(((r.randint(1, 300), r.randint(1, 200)), (640, 300), (r.randint(1, 30), 20)))
            v.window(0, width, height)
            if r.random() < 0.6:
                pane = (0, 0, width - 1, height - 1)
            else:
                x0, y0 = r.randint(-40, width), r.randint(-40, height)
                pane = (x0, y0, x0 + r.randint(-3, width + 40), y0 + r.randint(-3, height + 40))
            v.pane(0, 0, *pane)
            before = r.randbytes(width * height)
            v.fill(0, before)
            look = r.randbytes(256)
            o.write(olook, look)
            v.call(SHAPE_LOOKASIDE, olook)
            p.probe_vfx_shape_lookaside(look)
            x, y = r.randint(-w, width + 20), r.randint(-h, height + 20)
            if r.random() < 0.15:
                angle, xs, ys = 0, 0x10000, 0x10000
            else:
                angle = r.choice((0, 900, 1800, 2700, r.randint(0, 3600), r.randint(-7200, 7200)))
                scale = lambda: r.choice((0x10000, 0x8000, 0x20000, r.randint(0x1000, 0x40000), 0, -0x10000,
                                          r.randint(-0x40000, 0x40000)))
                xs = scale()
                ys = xs if r.random() < 0.5 else scale()
                if r.random() < 0.04:
                    xs = ys = r.choice((0x1000000, 0x10000000, 0x40000000))  # past the divides
            flags = r.randrange(4)
            pre = r.randbytes(max(1, w * h))
            o.write(obuf, bytes(MARGIN * 2 + len(pre)))
            o.write(obuf + MARGIN, pre)
            # The original's picture sits in 64 KB of zeros on both sides: a damaged shape's rows can paint past its
            # box there. The port's is exactly its size (FIX (A): nothing is written outside it).
            pbuf = ctypes.create_string_buffer(pre, len(pre))
            what = (f'{name} shape {shape} ({w}x{h}) at ({x}, {y}), angle {angle}, scales {xs:#x} {ys:#x}, flags '
                    f'{flags}, in {pane} of {width}x{height}')
            if TRACE:
                print(what, file=sys.stderr, flush=True)
            b_ = p.probe_vfx_shape_transform(0, ptable, shape, x, y, pbuf, angle, xs, ys, flags)
            past[:] = [False, False]
            region[:] = [obuf, obuf + MARGIN * 2 + len(pre), obuf + MARGIN, obuf + MARGIN + len(pre)]
            try:
                a_ = v.call(TRANSFORM, v.panes[0], otable, shape, x, y, obuf + MARGIN, angle, xs, ys, flags,
                            count=400_000_000)
                fast = angle == 0 and xs == ys == 0x10000
                if not fast and b_ not in (-1, -2):
                    a_ = b_  # the original returns what its registers held (docs/vfx.md), -1 among them
                if a_ != b_:
                    fail(f'{what}: returned {a_} on the original, {b_} on the port')
            except (UcError, RuntimeError) as e:
                eip = o.uc.reg_read(UC_X86_REG_EIP)
                op = o.read(eip, 2)
                if 0x0076ec1b <= eip < 0x0076ed6d and 'READ_UNMAPPED' in str(e):  # the hook doesn't see these
                    # Scaled thousands of times, the texel steps run far past the picture into memory the
                    # emulator doesn't have (FIX (A): the port reads 0 there). Nothing to compare.
                    counts['reads past'] += 1
                    continue
                if not (CODE[0] <= eip < CODE[1] and op[0] == 0xf7 and (op[1] >> 3) & 7 == 7):
                    fail(f'{what}: the original stopped at {eip:#x} ({e})')
                counts['stops'] += 1
            margins = o.read(obuf, MARGIN) + o.read(obuf + MARGIN + len(pre), MARGIN)
            if past[0] or (past[1] and any(margins)):
                counts['reads past'] += 1
                continue
            a, b = v.buffers(0)
            if a != b:
                fail(f'{what}: {first_difference(a, b, width)}')
            if o.read(obuf + MARGIN, len(pre)) != pbuf.raw[:len(pre)]:
                fail(f'{what}: the picture buffer differs')
            counts['painted past'] += any(margins)
            counts['transforms'] += 1
            counts['pixels'] += sum(1 for i in range(len(a)) if a[i] != before[i])
        # The recolor (in the table itself). The port reads and writes only inside the table (FIX (A)); the original
        # trusts the shape's header and walks on past the table. Inside it the two walks are the same (once past
        # the table a walk never comes back), so the table's bytes are compared. A shape whose header lies past
        # the zeros, or that claims more than 4,096 rows, would send the original through memory far past it:
        # those are recolored by the port alone (it must end, inside the table) and counted.
        shape = r.randrange(shapes)
        off = struct.unpack_from('<I', table, 8 + 8 * shape)[0] if 16 + 8 * shape <= len(table) else 1 << 32
        head = (table[off + 0xc:off + 0x18] + bytes(12))[:12]
        ymin, _, ymax = struct.unpack('<iii', head)
        if off + 0x18 > len(table) + PAD or (ymax + 1 > ymin and ymax + 1 - ymin > 4096):
            before = ptable.raw[:len(table)]
            p.probe_vfx_shape_remap_colors(ptable, shape)
            counts['remaps skipped'] += 1
            counts['damaged remapped'] += ptable.raw[:len(table)] != before
            return
        counts['remaps past'] += off + 0x18 > len(table)
        if TRACE:
            print(f'remap {name} {shape}', file=sys.stderr, flush=True)
        x = v.call(REMAP, otable, shape)
        y = p.probe_vfx_shape_remap_colors(ptable, shape)
        ot, pt = o.read(otable, len(table)), ptable.raw[:len(table)]
        if x != y or ot != pt:
            i = next((j for j in range(len(ot)) if ot[j] != pt[j]), -1)
            off = struct.unpack_from('<I', table, 8 + 8 * shape)[0]
            fail(f'{name} shape {shape}: VFX_shape_remap_colors: returned {x} on the original, {y} on the port; '
                 f'first difference at byte {i:#x} of the table (the shape starts at {off:#x}): original '
                 f'{ot[i:i + 8].hex()}, port {pt[i:i + 8].hex()}, before {table[i:i + 8].hex()}')
        counts['remaps'] += 1

    for name, table in tables(p, limit):
        counts['tables'] += 1
        # The port's table is exactly its size and registered (FIX (A): read only inside it, 0 past it); the
        # original's has 64 KB of zeros after it, as in test_vfx_shapes.py: some tables' shapes lie past their end.
        o.write(otable, table + bytes(PAD))
        with Table(p, table) as ptable:
            transform_table(name, table, ptable)
    if stale_tables(p):
        fail(f'{stale_tables(p)} tables registered over ones never forgotten')
    os.chdir(folder.parent)
    shutil.rmtree(folder, ignore_errors=True)
    finish(True, f'ok: {counts["tables"]:,} tables, {counts["transforms"]:,} shapes turned and scaled the same as the '
                 f'original ({counts["pixels"]:,} pixels changed; {counts["stops"]:,} stopped on a divide error, the port returning; {counts["big"]:,} too '
                 f'big for the buffer skipped; {counts["reads past"]:,} where the original read texels past the picture and '
                 f'its zeros, not compared; {counts["painted past"]:,} where the original painted past the picture, '
                 f'the port not), {counts["remaps"]:,} shapes recolored the same ({counts["remaps past"]:,} of them '
                 f'past the table\'s end; {counts["remaps skipped"]:,} damaged ones by the port alone, '
                 f'{counts["damaged remapped"]:,} of which changed the table)')


if __name__ == '__main__':
    main()
