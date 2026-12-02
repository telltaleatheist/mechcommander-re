"""The picture readers (VFX_GIF_*, VFX_PCX_*, VFX_ILBM_*) against the original x86 (docs/pictures.md).

    .venv/bin/python tests/differential/test_pictures.py [made-up files of each kind]

- Every GIF the game ships (46: the palette picture and ART.PAK's), each drawn through random panes of windows of
  random pixels, its palette and size; then made-up GIFs (every code size, interlaced, global and local tables,
  clears mid-picture, tables run full without one, rows wider than the row buffer and the block, a picture of no
  width or height) and broken ones (truncated, bytes changed, garbage); made-up PCX files (runs across rows, runs of
  0, odd and huge row lengths) and IFF ones (ILBM and PBM, packed and not, masking, widths not a multiple of 16, odd
  chunks, zeros between chunks), whole and broken.
- After each draw: the window, the result, the decoder's buffer (GIF) and the readers' block of row buffers and
  tables (0x007a8645, 0x1313 bytes), all compared.
- Where the original reads or writes outside the file, its buffers and the window (a broken file: a memory hook
  watches every access the readers make), or runs on without end, nothing is compared: the port's draw must end
  (FIX (A): it reads 0 past the file's end and stops; docs/pictures.md). Counted.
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
from original import ROOT, STACK_TOP, TEB, finish  # noqa: E402
from packfiles import SIGNATURES as PAK_SIGNATURES  # noqa: E402
from unicorn import UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402
from vfx import I32, P, Vfx, first_difference  # noqa: E402
from winfiles import fst_entries  # noqa: E402

DRAW = {0: 0x00771c39, 1: 0x007719fb, 2: 0x007717d6}
PALETTE = {0: 0x00771e52, 1: 0x00771a7d, 2: 0x0077199d}
RESOLUTION = {0: 0x00771eb3, 1: 0x00771aa8, 2: 0x007719ce}
KINDS = ('GIF', 'PCX', 'ILBM')
STATICS, ROOM = 0x007a8645, 0x1313
GIF_PANE = 0x007a9958
CODE = (0x00771685, 0x00771eeb)  # VFX_line_to_pane and the readers
STRINGS = (0x00771788, 0x00771794)  # "BMHD", "CMAP", "BODY"
WORK = 0x502e
DEBUG = os.environ.get('MCG_DEBUG') == '1'
FILE = int(os.environ['MCG_FILE']) if os.environ.get('MCG_FILE') else None
ONLY = int(os.environ['MCG_ONLY']) if os.environ.get('MCG_ONLY') else None  # one kind's made-up files
READ = 1  # PacketFile's read mode (as test_vfx_shapes.py)
SIGNATURES = {
    'probe_vfx_picture_draw': ([I32, I32, P, ctypes.c_uint32, P], I32),
    'probe_vfx_picture_palette': ([I32, P, ctypes.c_uint32, P], None),
    'probe_vfx_picture_resolution': ([I32, P, ctypes.c_uint32], ctypes.c_uint32),
    'probe_vfx_picture_statics': ([P], None),
    'probe_vfx_picture_statics_set': ([P], None),
}


LAST = {}


def fail(what):
    if os.environ.get('MCG_DUMP') and LAST:  # the file that failed, for a look at it
        Path(os.environ['MCG_DUMP']).write_bytes(LAST['data'])
    finish(False, f'FAIL: {what}')


def shipped_gifs(p):
    """(name, bytes) of every GIF in the game's archives and packet files."""
    for name, (args, res) in list(FF_SIGNATURES.items()) + list(PAK_SIGNATURES.items()):
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    buf = ctypes.create_string_buffer(16 << 20)
    out = []
    for path in sorted((ROOT / 'game' / 'install').glob('*.[fF][sS][tT]')):
        ff = p.probe_ff_new()
        if p.probe_ff_open(ff, str(path).encode()) != 0:
            fail(f'open {path.name}')
        for _, _, size, name in fst_entries(path):
            if name.lower().endswith('.gif'):
                i = p.probe_ff_openfast(ff, name.encode('latin-1'))
                n = p.probe_ff_read(ff, i, buf, size)
                p.probe_ff_closefast(ff, i)
                out.append((f'{path.name}:{name}', buf.raw[:n]))
        p.probe_ff_close(ff)
        p.probe_ff_delete(ff)
    for path in sorted((ROOT / 'game' / 'install' / 'data').rglob('*.[pP][aA][kK]')):
        if path.parent.name.lower() == 'sound':
            continue
        pk = p.probe_pak_new()
        if p.probe_pak_open(pk, str(path).encode(), READ) != 0:
            fail(f'open {path}')
        fields = (ctypes.c_int32 * 13)()
        p.probe_pak_fields(pk, fields)
        for i in range(fields[0]):
            if p.probe_pak_seek(pk, i) == 0:
                n = p.probe_pak_read(pk, -1, buf)
                if n > 6 and buf.raw[:4] == b'GIF8':
                    out.append((f'{path.relative_to(ROOT / "game" / "install")}:{i}', buf.raw[:n]))
        p.probe_pak_close(pk)
        p.probe_pak_delete(pk)
    return out


# ---- Made-up files.

def lzw(pixels, min_size, clear_every=0, full=False):
    """GIF's LZW, codes packed low bit first. clear_every: a clear code after that many codes; full: the table run
    full with no clear (codes stay 12 bits, no new ones)."""
    clear, end = 1 << min_size, (1 << min_size) + 1
    out, acc, nbits = bytearray(), 0, 0

    def emit(code, size):
        nonlocal acc, nbits
        acc |= code << nbits
        nbits += size
        while nbits >= 8:
            out.append(acc & 0xff)
            acc >>= 8
            nbits -= 8

    def reset():
        return {bytes([i]): i for i in range(clear)}, end + 1, min_size + 1

    table, nxt, size = reset()
    emit(clear, size)
    w, emitted = b'', 0
    for px in pixels:
        wc = w + bytes([px])
        if wc in table:
            w = wc
            continue
        emit(table[w], size)
        emitted += 1
        if nxt < 4096:
            table[wc] = nxt
            nxt += 1
            if nxt > (1 << size) and size < 12:
                size += 1
        elif not full:
            emit(clear, size)
            table, nxt, size = reset()
        w = bytes([px])
        if clear_every and emitted % clear_every == 0:
            emit(clear, size)
            table, nxt, size = reset()
    if w:
        emit(table[w], size)
        if nxt < 4096 and nxt + 1 > (1 << size) and size < 12:
            size += 1
    emit(end, size)
    if nbits:
        out.append(acc & 0xff)
    blocks = bytearray()
    for i in range(0, len(out), 255):
        part = out[i:i + 255]
        blocks += bytes([len(part)]) + part
    return bytes(blocks) + b'\0'


def make_gif(r, width=None, height=None):
    width = r.choice((1, 2, 7, r.randint(1, 80), r.randint(1, 640))) if width is None else width
    height = r.choice((1, 3, r.randint(1, 60), r.randint(1, 400))) if height is None else height
    width, height = min(width, 1000), min(height, 600)
    while width * height > 200_000:
        height = max(1, height // 2)
    min_size = r.choice((2, 2, 3, 4, 5, 6, 7, 8, 8, 8, 1))
    kind = r.randrange(4)
    full = r.random() < 0.1
    if full:  # enough random pixels to run the table to 4,096 codes
        min_size, kind, width, height = 8, 0, max(width, 200), max(height, 100)
    colors = 1 << min_size
    if kind == 0:
        px = [r.randrange(colors) for _ in range(width * height)]
    elif kind == 1:  # long runs
        px, c = [], 0
        while len(px) < width * height:
            c = r.randrange(colors)
            px += [c] * r.randint(1, 300)
        px = px[:width * height]
    else:  # stripes and gradients
        px = [((x // max(1, r.randint(1, 9))) + y * kind) % colors for y in range(height) for x in range(width)]
    interlaced = r.random() < 0.3
    rows = [px[y * width:(y + 1) * width] for y in range(height)]
    if interlaced:
        order = list(range(0, height, 8)) + list(range(4, height, 8)) + list(range(2, height, 4)) + \
            list(range(1, height, 2))
        rows = [rows[y] for y in order]
    data = [p for row in rows for p in row]
    gsize, lsize = r.randint(0, 7), r.randint(0, 7)
    gtable = r.random() < 0.8
    ltable = r.random() < 0.3
    head = b'GIF87a' + struct.pack('<HHBBB', width, height, (0x80 if gtable else 0) | 0x70 | gsize,
                                   r.randrange(256), 0)
    if gtable:
        head += r.randbytes(3 << (gsize + 1))
    desc = b',' + struct.pack('<HHHHB', 0, 0, width, height, (0x80 if ltable else 0) | (0x40 if interlaced else 0)
                              | lsize)
    if ltable:
        desc += r.randbytes(3 << (lsize + 1))
    body = lzw(data, min_size, clear_every=r.choice((0, 0, 0, r.randint(1, 500))), full=full)
    return head + desc + bytes([min_size]) + body + b';'


def pcx_rle(row_bytes, r):
    out, i = bytearray(), 0
    while i < len(row_bytes):
        v = row_bytes[i]
        n = 1
        while i + n < len(row_bytes) and row_bytes[i + n] == v and n < 63:
            n += 1
        if n > 1 or v >= 0xc0 or r.random() < 0.05:
            out += bytes([0xc0 | n, v])
        else:
            out.append(v)
        if r.random() < 0.01:
            out += bytes([0xc0, r.randrange(256)])  # a run of none
        i += n
    return bytes(out)


def make_pcx(r):
    bpl = r.choice((1, 2, 3, r.randint(1, 80), r.randint(1, 700), 0xd00, r.randint(0xd01, 0x1300)))
    rows = r.choice((1, 2, r.randint(1, 50), r.randint(1, 300)))
    while bpl * rows > 300_000:
        rows = max(1, rows // 2)
    xmin, ymin = r.randint(0, 20), r.randint(0, 20)
    pixels = bytes(r.choice((r.randrange(256), r.randrange(4), 0xc5)) for _ in range(bpl * rows))
    if r.random() < 0.5:  # runs across the rows' ends: the whole picture as one stream
        body = pcx_rle(pixels, r)
    else:
        body = b''.join(pcx_rle(pixels[y * bpl:(y + 1) * bpl], r) for y in range(rows))
    head = bytearray(128)
    head[0:4] = bytes((0x0a, 5, 1, 8))
    struct.pack_into('<HHHH', head, 4, xmin, ymin, xmin + r.randint(0, bpl), ymin + rows - 1)
    head[0x41] = 1
    struct.pack_into('<H', head, 0x42, bpl)
    return bytes(head) + body + b'\x0c' + r.randbytes(768)


def byterun1(data, r):
    out, i = bytearray(), 0
    while i < len(data):
        n = 1
        while i + n < len(data) and data[i + n] == data[i] and n < 128:
            n += 1
        if n > 2:
            out += bytes([(257 - n) & 0xff, data[i]])
            i += n
        else:
            lit = data[i:i + r.randint(1, 128)]
            out += bytes([len(lit) - 1]) + lit
            i += len(lit)
        if r.random() < 0.02:
            out.append(0x80)  # no-op
    return bytes(out)


def chunk(tag, data, r):
    c = tag + struct.pack('>I', len(data)) + data
    if len(data) & 1:
        c += b'\0'
    if r.random() < 0.1:
        c += b'\0' * r.randint(1, 3)
    return c


def make_ilbm(r):
    width = r.choice((1, 7, 16, 32, 33, r.randint(1, 100), r.randint(1, 640)))
    height = r.choice((1, 2, r.randint(1, 40), r.randint(1, 200)))
    while width * height > 120_000:
        height = max(1, height // 2)
    planar = r.random() < 0.6
    compression = r.choice((0, 1, 1))
    masking = r.choice((0, 0, 0, 2, 1))
    plane_row = ((width + 15) // 16) * 2
    pixels = [[r.choice((r.randrange(256), (x // 4) & 0xff)) for x in range(width)] for _ in range(height)]
    body = bytearray()
    for row in pixels:
        if planar:
            raw = bytearray()
            for plane in range(8):
                bits = bytearray(plane_row)
                for x, v in enumerate(row):
                    if v >> plane & 1:
                        bits[x >> 3] |= 0x80 >> (x & 7)
                raw += bits
        else:
            raw = bytearray(row) + (b'\0' if width & 1 else b'')
        body += byterun1(bytes(raw), r) if compression else raw
    bmhd = struct.pack('>HHhhBBBBHBBhh', width, height, 0, 0, 8, masking, compression, 0, r.randrange(0x10000),
                       10, 11, 320, 200)
    chunks = [chunk(b'BMHD', bmhd, r), chunk(b'CMAP', r.randbytes(r.choice((768, 96, 769))), r)]
    if r.random() < 0.3:
        chunks.insert(r.randrange(len(chunks) + 1), chunk(b'DPPS', r.randbytes(r.randint(0, 40)), r))
    r.shuffle(chunks)
    form = b'ILBM' if planar else b'PBM '
    inner = form + b''.join(chunks) + chunk(b'BODY', bytes(body), r)
    return b'FORM' + struct.pack('>I', len(inner)) + inner


def broken(data, r):
    k = r.randrange(5)
    d = bytearray(data)
    if k == 0 and len(d) > 1:
        return bytes(d[:r.randrange(1, len(d))])
    if k == 1:
        for _ in range(r.randint(1, 8)):
            i = r.randrange(len(d))
            d[i] = r.randrange(256)
        return bytes(d)
    if k == 2:
        i = r.randrange(len(d))
        return bytes(d[:i]) + r.randbytes(r.randint(1, 400))
    if k == 3 and len(d) > 30:  # header fields
        for _ in range(r.randint(1, 3)):
            i = r.randrange(min(len(d), 40))
            d[i] = r.choice((0, 0xff, r.randrange(256)))
        return bytes(d)
    return r.randbytes(r.randint(1, 300))


def main():
    made = int(sys.argv[1]) if len(sys.argv) > 1 else 1500
    v = Vfx(room=0x400000)
    o, p = v.o, v.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    folder = scratch('pictures')
    pristine = o.read(STATICS, ROOM)
    start = ctypes.create_string_buffer(ROOM)
    p.probe_vfx_picture_statics(start)
    if start.raw != pristine:  # the port's tables as the exe holds them, before any draw
        i = next(j for j in range(ROOM) if start.raw[j] != pristine[j])
        fail(f'the row buffers and tables start differently at {i:#x}: exe {pristine[i]}, port {start.raw[i]}')
    ofile = o.alloc(1 << 20)
    owork = o.alloc(WORK)
    opal = o.alloc(0x400)
    pwork = ctypes.create_string_buffer(WORK)
    ppal = ctypes.create_string_buffer(0x400)
    counts = {'shipped': 0, 'draws': 0, 'left': 0, 'left whole': 0, 'palettes': 0, 'sizes': 0}
    for k in KINDS:
        counts[k] = 0

    # Every access the readers make outside the file, their buffers and the window (a broken file) marks the call.
    left = [False]

    allowed = []

    def outside(uc, access, address, size, value, data):
        eip = uc.reg_read(UC_X86_REG_EIP)
        if any(lo <= address and address + size <= hi for lo, hi in allowed):
            return  # an access that starts in a region's last 3 bytes but stays inside it
        if CODE[0] <= eip < CODE[1] and not (GIF_PANE <= address < GIF_PANE + 4 and eip in (0x771bdc, 0x771c49)):
            if not left[0] and DEBUG:
                print(f'left: eip {eip:#x} address {address:#x} size {size} {"write" if access == 17 else "read"}',
                      file=sys.stderr)
            left[0] = True
            uc.emu_stop()  # nothing more to compare

    def watch(regions):
        # Hooked: everything outside the regions, and each region's last 3 bytes (an access of 2 or 4 bytes that
        # starts inside and runs past its end: rep movsd copying past a file's end).
        regions = sorted(regions)
        allowed[:] = regions
        gaps, at = [], 0
        for lo, hi in regions:
            if lo > at:
                gaps.append((at, lo - 1))
            at = max(at, hi - 3)
        gaps.append((at, 0xffffffff))
        return [o.uc.hook_add(UC_HOOK_MEM_READ | UC_HOOK_MEM_WRITE, outside, begin=a, end=b) for a, b in gaps]

    # The stack, the GDT (es loaded from ds), the block, the strings, the window and pane.
    base = [(STACK_TOP - 0x100000, STACK_TOP), (TEB + 0x1000, TEB + 0x1100), (STATICS, STATICS + ROOM), STRINGS,
            (v.windows[0], v.windows[0] + 20), (v.panes[0], v.panes[0] + 20)]

    def run(addr, args, regions, count=200_000_000):
        """The original's call: its result, or None where it left its memory or ran on."""
        left[0] = False
        hooks = watch(base + regions)
        try:
            x = v.call(addr, *args, count=count)
        except (UcError, RuntimeError):
            x = None
        for h in hooks:
            o.uc.hook_del(h)
        return None if left[0] else x

    def draw(kind, name, data, times, r, whole=True):
        size = len(data)
        LAST['data'] = data
        o.write(ofile, data)
        pdata = ctypes.create_string_buffer(data, size)
        for _ in range(times):
            width, height = r.choice(((r.randint(1, 640), r.randint(1, 480)), (640, 480),
                                      (r.randint(1, 40), r.randint(1, 30)), (r.randint(1, 2000), r.randint(1, 60))))
            v.window(0, width, height)
            k = r.randrange(10)
            if k < 4:
                pane = (0, 0, width - 1, height - 1)
            elif k < 9:
                x0, y0 = r.randint(-50, width), r.randint(-50, height)
                pane = (x0, y0, x0 + r.randint(-3, width + 50), y0 + r.randint(-3, height + 50))
            else:
                x0, y0 = r.randint(0, width), r.randint(0, height)
                pane = (x0, y0, x0 - r.randint(1, 5), y0 + r.randint(-5, 5))
            v.pane(0, 0, *pane)
            v.fill(0, r.randbytes(width * height))
            work = r.randbytes(WORK)
            o.write(owork, work)
            ctypes.memmove(pwork, work, WORK)
            o.write(STATICS, pristine)
            p.probe_vfx_picture_statics_set(pristine)
            what = f'{KINDS[kind]} {name} ({size} bytes) in {pane} of {width}x{height}'
            regions = [(ofile, ofile + size), (v.obuf[0], v.obuf[0] + width * height)]
            if kind == 0:
                regions.append((owork, owork + WORK))
            args = (v.panes[0], ofile, owork) if kind == 0 else (v.panes[0], ofile)
            x = run(DRAW[kind], args, regions)
            y = p.probe_vfx_picture_draw(kind, 0, pdata, size, pwork)  # must end (FIX (A))
            if x is None:
                counts['left'] += 1
                counts['left whole'] += whole
                continue
            a, b = v.buffers(0)
            masked = kind == 2 and ilbm_masking(data) == 1  # the original returns what was on its stack
            if x != y and not masked:
                fail(f'{what}: returned {x} on the original, {y} on the port')
            if a != b:
                fail(f'{what}: {first_difference(a, b, width)}')
            if kind == 0 and o.read(owork, WORK) != pwork.raw:
                i = next(j for j in range(WORK) if o.read(owork + j, 1)[0] != pwork.raw[j])
                fail(f'{what}: the decoder\'s buffer differs first at {i:#x}')
            ps = ctypes.create_string_buffer(ROOM)
            p.probe_vfx_picture_statics(ps)
            os_ = o.read(STATICS, ROOM)
            if os_ != ps.raw:
                i = next(j for j in range(ROOM) if os_[j] != ps.raw[j])
                fail(f'{what}: the row buffers differ first at {i:#x}: original {os_[i]}, port {ps.raw[i]}')
            counts['draws'] += 1
            counts[KINDS[kind]] += 1
        # The palette and the size.
        pre = r.randbytes(0x400)
        o.write(opal, pre)
        ctypes.memmove(ppal, pre, 0x400)
        args = (ofile, size, opal) if kind == 1 else (ofile, opal)
        if run(PALETTE[kind], args, [(ofile, ofile + size), (opal, opal + 0x300)]) is None:
            counts['left'] += 1
        else:
            p.probe_vfx_picture_palette(kind, pdata, size, ppal)
            if o.read(opal, 0x400) != ppal.raw:
                fail(f'{KINDS[kind]} {name}: the palette differs')
            counts['palettes'] += 1
        x = run(RESOLUTION[kind], (ofile,), [(ofile, ofile + size)])
        if x is None:
            counts['left'] += 1
        else:
            y = p.probe_vfx_picture_resolution(kind, pdata, size)
            if x & 0xffffffff != y:
                fail(f'{KINDS[kind]} {name}: size {x & 0xffffffff:#x} on the original, {y:#x} on the port')
            counts['sizes'] += 1

    for name, data in shipped_gifs(p) if ONLY is None else []:
        draw(0, name, data, 6, random.Random(name), True)
        counts['shipped'] += 1
    for i in range(made):
        for kind, make in ((0, make_gif), (1, make_pcx), (2, make_ilbm)):
            if ONLY is not None and kind != ONLY or FILE is not None and i != FILE:
                continue
            rf = random.Random(f'{kind}-{i}')  # each file its own, so one can be run alone (MCG_ONLY, MCG_FILE)
            data = make(rf)
            whole = rf.random() >= 0.3
            if not whole:
                data = broken(data, rf)
            draw(kind, f'made-up {i}{"" if whole else " (broken)"}', data, 2, rf, whole)
    shutil.rmtree(folder, ignore_errors=True)
    finish(True, f'ok: {counts["shipped"]} shipped GIFs and {made:,} made-up files of each kind; {counts["draws"]:,} '
                 f'draws the same as the original (GIF {counts["GIF"]:,}, PCX {counts["PCX"]:,}, ILBM '
                 f'{counts["ILBM"]:,}), {counts["palettes"]:,} palettes, {counts["sizes"]:,} sizes; '
                 f'{counts["left"]:,} calls where the original left its memory or ran on, not compared ('
                 f'{counts["left whole"]:,} draws of whole files: GIFs whose table runs full)')


def ilbm_masking(data):
    """BMHD's masking byte, found as find_ILBM_property finds it."""
    at = 12
    while at < len(data):
        if data[at] == 0:
            at += 1
            continue
        if data[at:at + 4] == b'BMHD':
            return data[at + 17] if at + 17 < len(data) else 0
        at += 8 + (int.from_bytes(data[at + 6:at + 8].ljust(2, b'\0'), 'big'))
    return -1


if __name__ == '__main__':
    main()
