"""The palettes and color tables (Color\\Color.cpp) on both sides, against the original x86: each of the game's two
palette FITs (data\\palette\\Palette.fit and Palettex.fit, from MISC.FST as the game reads them) loaded by
Palette::init, then a long run of random calls on it: the haze tables, the color ranges, the fades, activate (the
aSystem::activatePalette hook: where its colors come from, the start and the count), tweakPalette and the reloads.
After each call the result, the fields, the statics and the palette's small buffers must match; the tables are
compared after loading and at the end. A FIT that isn't there and a name that misses must fail the same way.

    .venv/bin/python tests/differential/test_color.py [calls]

UserHeap::malloc and free are stood in for on the original's side, as in the file tests (the heap has its own);
the port uses a real systemHeap.
"""
import ctypes
import math
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import FAST_FILES, FF_INIT, MAX_FAST_FILES, NUM_FAST_FILES, archives, s32  # noqa: E402
from original import HEAP, finish  # noqa: E402
from packfiles import Fits  # noqa: E402

I32, U32, P = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p
F32P = ctypes.POINTER(ctypes.c_float)

INIT0, INIT_NAME = 0x006b2b90, 0x006b2bc0
OPS = {  # op number: address
    0: 0x006b2400, 1: 0x006b2550, 2: 0x006b2310, 3: 0x006b2380, 4: 0x006b2460, 5: 0x006b24d0, 6: 0x006b2a40,
    7: 0x006b26a0, 8: 0x006b2830, 9: 0x006b29e0, 10: 0x006b2a10, 11: 0x006b2ac0, 12: 0x006b2aa0, 13: 0x006b2b40,
    14: 0x006b3ea0, 15: 0x006b3370, 16: 0x006b3660, 17: 0x006b38f0, 18: 0x006b2680,
}
OP_NAMES = ('getHazePalette', 'hazePercentAtDepth', 'depthHazedShadePalette', 'depthHazedShade', 'findColorRange',
            'findLightToDarkColorRange', 'recalculateDepthVsHazeInfo', 'fadeToPalette', 'fadeToColor',
            'fadeToOriginalPalette', 'fadeToBlackAndWhite', 'activate', 'animate', 'tweakPalette',
            'copyNormalToExtractPalette', 'loadPalette', 'loadBWPalette', 'loadExtractPalette', 'fullCycleOff')
ACTIVATE_PALETTE = 0x006151c0  # aSystem::activatePalette, the hook
GAME_PALETTE, PALETTE_PATH = 0x007f09a8, 0x007aaf3c
LAST_MIN, LAST_MAX, LAST_PERCENT = 0x00794134, 0x00794138, 0x007f09ac
PORT_HEAP = 0x20000000

POINTERS = (1, 3, 4, 5, 10, 12, 28, 37, 38)  # the fields (as numbers) that point into the buffers
FIELD_NAMES = {0: 'counts', 1: 'rgb', 2: 'paletteSize', 3: 'bwPalette', 4: 'fadeDeltas', 5: 'extractPalettes',
               6: 'maxFadeDelta', 7: 'fadeReady', 8: 'fadeTarget', 9: 'fadeColor', 10: 'depthTables',
               11: 'numDepthAtHazeLevelTables', 12: 'depthTable', 13: 'numDepthHazeEntries',
               14: 'numDepthHazeEntriesShift', 15: 'hazePaletteOffset', 28: 'paletteData', 29: 'field74',
               30: 'numBitmapHazeLevelsCopy', 31: 'numBitmapHazeLevels', 32: 'numColorRanges',
               33: 'numExtractPalettes', 34: 'colorRanges', 35: 'numAllFadeTables', 36: 'numFadeTables',
               37: 'fadeTables', 38: 'allFadeTables', 39: 'hazeShift', 40: 'hazeOne', 41: 'hazeHalf',
               42: 'minHazeDepth', 43: 'maxHazeDepth', 44: 'altitudeShift', 45: 'maxAltitude'}
SIGNATURES = {
    'probe_heap_new': ([], P),
    'probe_heap_init': ([P, U32, U32, ctypes.c_char_p], I32),
    'probe_set_heaps': ([P, P], None),
    'probe_palette_new': ([], P),
    'probe_palette_init': ([P, ctypes.c_char_p], I32),
    'probe_palette_set_path': ([ctypes.c_char_p], None),
    'probe_palette_fields': ([P, ctypes.POINTER(I32)], None),
    'probe_palette_buffer': ([P, I32], P),
    'probe_palette_ranges': ([P, ctypes.POINTER(I32)], None),
    'probe_palette_op': ([P, I32, I32, I32, ctypes.c_float, I32, ctypes.c_char_p, F32P], I32),
    'probe_palette_statics': ([ctypes.POINTER(I32)], None),
    'probe_palette_shown': ([ctypes.POINTER(I32), I32], I32),
}


def fbits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


class Test:
    def __init__(self):
        b = self.b = Fits()
        o, p = self.o, self.p = b.o, b.probe
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        o.uc.mem_map(HEAP + 0x1000000, 0x3000000)
        # The hook (the file harness already stands in for UserHeap::malloc and free, new and delete).
        self.shown = []
        o.stub_function(ACTIVATE_PALETTE, lambda o: self.shown.append((o.arg(0), s32(o.arg(1)), s32(o.arg(2)))),
                        12)
        heap = p.probe_heap_new()
        if p.probe_heap_init(heap, PORT_HEAP, 0x800000, b'palette test') != 0:
            finish(False, 'FAIL: the port\'s heap would not start')
        p.probe_set_heaps(heap, None)
        # The FastFiles, as systemInit registers them.
        found = archives()
        order = ('MISC.FST',)
        slots = o.alloc(4 * len(order))
        o.u32(FAST_FILES, slots)
        o.u32(NUM_FAST_FILES, 0)
        o.u32(MAX_FAST_FILES, len(order))
        p.probe_fastfiles_setup(len(order))
        for fst in order:
            a = b.call(FF_INIT, args=(b.cstr(str(found[fst])),))
            c = p.probe_fastfile_init(str(found[fst]).encode())
            if a != c:
                finish(False, f'FAIL: FastFileInit {fst}: original {a}, port {c}')
        self.set_path('data\\palette\\')
        self.amount = o.alloc(4)
        self.data = o.alloc(0x400)
        self.calls = 0
        self.counts = {}

    def set_path(self, path):
        self.o.write(PALETTE_PATH, path.encode('latin-1') + b'\0')
        self.p.probe_palette_set_path(path.encode('latin-1'))

    # The original's palette.
    def new(self):
        o = self.o
        pal = o.alloc(0xb8)
        o.write(pal, bytes(0xb8))
        self.b.call(INIT0, ecx=pal)
        o.u32(GAME_PALETTE, pal)
        self.pal = pal
        self.ppal = self.p.probe_palette_new()

    def buffers(self):
        """Each buffer's (original's address, size) by number, as probe_palette_fields numbers them."""
        o, pal = self.o, self.pal
        r = lambda off: o.r32(pal + off)  # noqa: E731
        n_colors = r(0) & 0xffff
        n_colors -= 0x10000 if n_colors & 0x8000 else 0
        size = r(0x8)
        depth = (s32(r(0x2c)) << (r(0x38) & 31)) * 4 if r(0x28) else 0
        return [(r(4), max(n_colors, 0) * 3), (r(0xc), 772), (r(0x10), size), (r(0x14), s32(r(0x84)) * 0x304),
                (r(0x28), depth & 0xffffffff), (r(0x94), r(0x90) * 256), (r(0x98), r(0x8c) * 256), (r(0x70), size)]

    def where(self, addr):
        """As the probe's paletteWhere: the buffer it starts, else the one it falls in (its end included)."""
        if not addr:
            return -1
        bufs = self.buffers()
        for i, (a, _) in enumerate(bufs):
            if a == addr:
                return i * 0x100000
        for i, (a, size) in enumerate(bufs):
            if a and a < addr <= a + size:
                return i * 0x100000 + addr - a
        return -2

    def fields(self):
        o = self.o
        v = [s32(o.r32(self.pal + 4 * i)) for i in range(46)]
        for i in POINTERS:
            v[i] = self.where(v[i] & 0xffffffff)
        v[34] = int(v[34] != 0)
        v[9] &= 0xffffff
        out = (I32 * 46)()
        self.p.probe_palette_fields(self.ppal, out)
        return v, list(out)

    def check(self, what, which=(0, 2, 3, 7), ranges=False):
        a, c = self.fields()
        if a != c:
            diff = {FIELD_NAMES.get(i, f'+{4 * i:#x}'): (a[i], c[i]) for i in range(46) if a[i] != c[i]}
            finish(False, f'FAIL: {what}: fields (original, port) {diff}')
        s = (I32 * 3)()
        self.p.probe_palette_statics(s)
        st = [s32(self.o.r32(x)) for x in (LAST_MIN, LAST_MAX, LAST_PERCENT)]
        if st != list(s):
            finish(False, f'FAIL: {what}: lastMinDepth, lastMaxDepth, lastHazePercent: original {st}, port {list(s)}')
        bufs = self.buffers()
        for i in which:
            addr, size = bufs[i]
            if i == 2:  # fadeDeltas: what a fade has set (paletteSize - 4 bytes), once one has
                size = size - 4 if a[7] else 0
            if not addr or size <= 0:
                continue
            x = self.o.read(addr, size)
            y = ctypes.string_at(self.p.probe_palette_buffer(self.ppal, i), size)
            if x != y:
                k = next(j for j in range(size) if x[j] != y[j])
                finish(False, f'FAIL: {what}: buffer {i} differs first at byte {k}: original {x[k]}, port {y[k]}')
        if ranges and a[32] > 0:
            n = a[32]
            out = (I32 * (11 * n))()
            self.p.probe_palette_ranges(self.ppal, out)
            base = self.o.r32(self.pal + 0x88)
            orig = []
            for i in range(n):
                r = base + 0x24 * i
                w = [s32(self.o.r32(r + off)) for off in (0, 4, 8, 0xc, 0x10, 0x14)]
                orig += [int(w[0] & 0xffffffff == self.pal)] + w[1:] + list(self.o.read(r + 0x18, 3)) + [
                    s32(self.o.r32(r + 0x1c)), s32(self.o.r32(r + 0x20))]
            if orig != list(out):
                k = next(j for j in range(len(orig)) if orig[j] != out[j])
                finish(False, f'FAIL: {what}: color range {k // 11} field {k % 11}: original {orig[k]}, port {out[k]}')
        shown = (I32 * 3000)()
        n = self.p.probe_palette_shown(shown, 3000)
        port_shown = [tuple(shown[3 * i:3 * i + 3]) for i in range(min(n, 3000) // 3)]
        orig_shown = [(self.where(a), s, c) for a, s, c in self.shown]
        self.shown.clear()
        if orig_shown != port_shown:
            finish(False, f'FAIL: {what}: activatePalette calls (where, start, count): original {orig_shown[:5]}, '
                          f'port {port_shown[:5]}')

    def init(self, name):
        a = self.b.call(INIT_NAME, ecx=self.pal, args=(self.b.cstr(name),))
        c = self.p.probe_palette_init(self.ppal, name.encode('latin-1'))
        if a != c:
            finish(False, f'FAIL: init({name!r}): original {a:#x}, port {c:#x}')
        return a

    def op(self, op, a=0, b=0, f=0.0, c=0, data=None, amount=None):
        o = self.o
        self.calls += 1
        self.counts[OP_NAMES[op]] = self.counts.get(OP_NAMES[op], 0) + 1
        if data is not None:
            o.write(self.data, data)
        if amount is not None:
            o.write(self.amount, struct.pack('<f', amount))
        u = lambda v: v & 0xffffffff  # noqa: E731
        args = {0: (u(a),), 1: (fbits(f),), 2: (u(a), fbits(f)), 3: (u(a), u(b), fbits(f), u(c)), 4: (u(a),),
                5: (u(a),), 6: (u(a),), 7: (self.amount, self.data), 8: (self.amount, u(a), u(b), u(c)),
                9: (self.amount,), 10: (self.amount,), 11: (u(a), u(b)), 12: (u(a), u(b)),
                13: (u(a), u(b), self.data), 14: (u(a),)}.get(op, ())
        r = self.b.call(OPS[op], ecx=self.pal, args=args)
        if op in (0, 2):
            r = self.where(r & 0xffffffff)
        elif op not in (1, 3, 4, 5, 15, 16, 17):
            r = 0
        amt = ctypes.c_float(amount if amount is not None else 0.0)
        pc = self.p.probe_palette_op(self.ppal, op, a, b, f32(f), c, bytes(data or b'\0'), ctypes.byref(amt))
        what = f'{OP_NAMES[op]}(a={a}, b={b}, f={f!r}, c={c}, amount={amount!r})'
        if r != pc:
            finish(False, f'FAIL: {what}: original {r}, port {pc}')
        if amount is not None:
            x = struct.unpack('<f', o.read(self.amount, 4))[0]
            if struct.pack('<f', x) != struct.pack('<f', amt.value):
                finish(False, f'FAIL: {what}: amount after: original {x}, port {amt.value}')
        self.check(what)


def depth_values(t):
    o, pal = t.o, t.pal
    table = o.r32(pal + 0x30)
    n = s32(o.r32(pal + 0x34))
    return [s32(o.r32(table + 4 * i)) for i in range(n)] if table else []


def random_run(t, rng, calls):
    n_ranges = s32(t.o.r32(t.pal + 0x80))
    n_extract = s32(t.o.r32(t.pal + 0x84))
    max_alt = s32(t.o.r32(t.pal + 0xb4))
    depths = depth_values(t)
    pal_data = t.o.read(t.o.r32(t.pal + 0x70), 772)
    bw = t.o.read(t.o.r32(t.pal + 0xc), 772) if t.o.r32(t.pal + 0xc) else pal_data

    def depth():
        k = rng.random()
        if k < 0.4 and depths:
            return float(rng.choice(depths) + rng.choice((-1, 0, 0, 1)))
        if k < 0.8 and depths:
            return rng.uniform(depths[0] - 50, depths[-1] + 50)
        if k < 0.85:
            return rng.choice((math.nan, math.inf, -math.inf, 3e9, -3e9, -0.5, 0.0))
        return rng.uniform(-1000, 100000)

    def amount():
        return rng.choice((rng.uniform(0, 1), rng.uniform(-0.2, 1.3), 0.0, 1.0, 0.001, 2.0, -1.0))

    color = [0, 0, 0]
    for _ in range(calls):
        k = rng.randrange(100)
        if k < 8:
            t.op(0, a=rng.choice((rng.randint(-40, 40), rng.randint(-2 ** 31, 2 ** 31 - 1) if rng.random() < .05
                                  else 0)))
        elif k < 30:
            t.op(1, f=depth())
        elif k < 40:
            t.op(2, a=rng.randint(-20, 300), f=depth())
        elif k < 50:
            t.op(3, a=rng.randint(-2, n_ranges + 1), b=rng.randint(-20, 300), f=depth(), c=rng.choice(
                (0, 0, rng.randint(0, 40), rng.randint(-5, 300))))
        elif k < 55:
            t.op(4, a=rng.randint(-5, 260))
        elif k < 60:
            t.op(5, a=rng.randint(-5, 260))
        elif k < 65:
            t.op(6, a=rng.choice((0, rng.randint(0, max(max_alt * 2, 1)), max_alt, max_alt - 1)))
            depths = depth_values(t)
        elif k < 71:
            target = rng.choice((pal_data, bw, bytes(rng.randrange(256) for _ in range(772))))
            t.op(7, data=target, amount=amount())
        elif k < 78:
            if rng.random() < 0.6:  # a new color, or one sharing a part or two with the last
                for j in range(3):
                    if rng.random() < 0.6:
                        color[j] = rng.randint(-128, 127)
            t.op(8, a=color[0], b=color[1], c=color[2], amount=amount())
        elif k < 83:
            t.op(9, amount=amount())
        elif k < 87:
            t.op(10, amount=amount())
        elif k < 89:
            t.op(11, a=rng.randint(-1, 3), b=rng.randint(-2, n_extract + 1))
        elif k < 90:
            t.op(12, a=rng.randint(0, 255), b=rng.randint(0, 256))
        elif k < 94:
            n = rng.randint(0, 20)
            t.op(13, a=rng.randint(0, 300), b=n, data=bytes(rng.randrange(256) for _ in range(3 * max(n, 1))))
        elif k < 96:
            t.op(14, a=rng.randint(-2, n_extract + 1))
        elif k < 97:
            t.op(15)
        elif k < 98:
            t.op(16)
        elif k < 99:
            t.op(17)
        else:
            t.op(18)


def main():
    calls = int(sys.argv[1]) if len(sys.argv) > 1 else 20000
    t = Test()
    rng = random.Random(27)
    loaded = 0
    for name in ('palette', 'palettex', 'PALETTE'):
        t.new()
        t.check(f'{name}: init()')
        r = t.init(name)
        if r != 0:
            finish(False, f'FAIL: init({name!r}) failed on both sides ({r:#x})')
        t.check(f'{name}: loaded', which=range(8), ranges=True)
        loaded += 1
        random_run(t, rng, calls)
        t.check(f'{name}: after {calls} calls', which=range(8), ranges=True)
    # A name that misses, and a path that does.
    for path, name in (('data\\palette\\', 'nothere'), ('data\\nothere\\', 'palette')):
        t.set_path(path)
        t.new()
        if t.init(name) == 0:
            finish(False, f'FAIL: init({name!r}) in {path!r} worked')
        t.check(f'{path}{name}: after a failed init')
    t.set_path('data\\palette\\')
    counts = ', '.join(f'{n} {k}' for k, n in sorted(t.counts.items()))
    finish(True, f'OK: {loaded} palettes loaded the same and {t.calls} calls matched ({counts}); the missing FIT '
                 'and folder failed the same')


if __name__ == '__main__':
    main()
