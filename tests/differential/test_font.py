"""The line font (Engine\\font.cpp) on both sides, against the original x86: data\\fonts\\font.bin (from MISC.FST, as
the game reads it) loaded by Font::init, then every letter looked up (find, findLetter) and measured (printWidth),
and drawn through the original's own VFX_line_draw and the port's, at many scales (the original's 2, 1, fractions,
0, negative, and sizes that wrap past 16 bits) and places across a pane's edges; strings printed, printed to a
newline and measured, one line and many. The results, the font's fields (where each letter was found included)
and the window are compared after each call. A missing file fails the same way, and the font it leaves behind
answers find the same.

    .venv/bin/python tests/differential/test_font.py [calls]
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
from vfx import SIGNATURES as VFX_SIGNATURES, first_difference  # noqa: E402

I32, U32, P = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p
INIT = 0x00646960
OPS = {0: 0x00646a70, 1: 0x00646ad0, 2: 0x00646b00, 3: 0x00646b60, 4: 0x00646c30, 5: 0x00646e30, 6: 0x00646e70,
       7: 0x00646ea0, 8: 0x00646ef0}
OP_NAMES = ('find', 'findLetter', 'printWidth(letter)', 'printWidth(text)', 'print(letter)', 'print(text)',
            'print(x, y, text)', 'printToNewline(text)', 'printToNewline(x, y, text)')
FONT_PATH = 0x007aaeec
PORT_HEAP = 0x20000000
W, H = 160, 120
SCALES = (2.0, 1.0, 0.5, 1.7, 3.3, 0.25, 0.0, -1.5, 300.0, 1e10, math.nan)

SIGNATURES = {
    'probe_heap_new': ([], P),
    'probe_heap_init': ([P, U32, U32, ctypes.c_char_p], I32),
    'probe_set_heaps': ([P, P], None),
    'probe_font_new': ([], P),
    'probe_font_set_path': ([ctypes.c_char_p], None),
    'probe_font_init': ([P, ctypes.c_char_p], I32),
    'probe_font_fields': ([P, ctypes.POINTER(I32)], None),
    'probe_font_set': ([P, I32, I32, U32, ctypes.c_float, I32], None),
    'probe_font_op': ([P, I32, I32, I32, ctypes.c_char_p, I32, I32], I32),
}


class Test:
    def __init__(self):
        b = self.b = Fits()
        o, p = self.o, self.p = b.o, b.probe
        for name, (args, res) in list(SIGNATURES.items()) + list(VFX_SIGNATURES.items()):
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        o.uc.mem_map(HEAP + 0x1000000, 0x3000000)
        heap = p.probe_heap_new()
        if p.probe_heap_init(heap, PORT_HEAP, 0x400000, b'font test') != 0:
            finish(False, 'FAIL: the port\'s heap would not start')
        p.probe_set_heaps(heap, None)
        found = archives()
        slots = o.alloc(4)
        o.u32(FAST_FILES, slots)
        o.u32(NUM_FAST_FILES, 0)
        o.u32(MAX_FAST_FILES, 1)
        p.probe_fastfiles_setup(1)
        a = b.call(FF_INIT, args=(b.cstr(str(found['MISC.FST'])),))
        c = p.probe_fastfile_init(str(found['MISC.FST']).encode())
        if a != c:
            finish(False, f'FAIL: FastFileInit MISC.FST: original {a}, port {c}')
        o.write(FONT_PATH, b'data\\fonts\\\0')
        p.probe_font_set_path(b'data\\fonts\\')
        # The window and its pane.
        self.window, self.pane = o.alloc(20), o.alloc(20)
        self.obuf = o.alloc(W * H)
        self.pbuf = ctypes.create_string_buffer(W * H)
        o.write(self.window, struct.pack('<IiiII', self.obuf, W - 1, H - 1, 0, 0))
        p.probe_vfx_window(0, self.pbuf, W - 1, H - 1)
        self.text = o.alloc(256)
        self.calls = 0
        self.counts = {}

    def set_pane(self, x0, y0, x1, y1):
        self.o.write(self.pane, struct.pack('<Iiiii', self.window, x0, y0, x1, y1))
        self.p.probe_vfx_pane(0, 0, x0, y0, x1, y1)

    def fill(self, data):
        self.o.write(self.obuf, data)
        ctypes.memmove(self.pbuf, data, len(data))

    def new(self):
        self.font = self.o.alloc(0x420)
        self.o.write(self.font, bytes(0x420))
        self.pfont = self.p.probe_font_new()

    def where(self, ptr):
        if ptr == 0xffffffff:
            return -1
        if ptr == 0:
            return 0
        return 0x10000 + ptr - self.o.r32(self.font + 0x1c)

    def check(self, what):
        o, f = self.o, self.font
        v = [s32(o.r32(f + off)) for off in (0, 4, 8)] + [o.read(f + 0xc, 1)[0], s32(o.r32(f + 0x10)),
                                                          s32(o.r32(f + 0x14)), s32(o.r32(f + 0x18)),
                                                          int(o.r32(f + 0x1c) != 0)]
        v += [self.where(o.r32(f + 0x20 + 4 * i)) for i in range(256)]
        out = (I32 * 264)()
        self.p.probe_font_fields(self.pfont, out)
        if v != list(out):
            names = ('x', 'y', 'color', 'height', 'scale', 'field14', 'scaled', 'data')
            k = next(i for i in range(264) if v[i] != out[i])
            field = names[k] if k < 8 else f'letters[{k - 8}]'
            finish(False, f'FAIL: {what}: {field}: original {v[k]}, port {out[k]}')
        a, c = o.read(self.obuf, W * H), self.pbuf.raw[:W * H]
        if a != c:
            finish(False, f'FAIL: {what}: the window: {first_difference(a, c, W)}')

    def init(self, name):
        a = self.b.call(INIT, ecx=self.font, args=(self.b.cstr(name),))
        c = self.p.probe_font_init(self.pfont, name.encode('latin-1'))
        if a != c:
            finish(False, f'FAIL: init({name!r}): original {a:#x}, port {c:#x}')
        self.check(f'init({name!r})')
        return a

    def set(self, x, y, color, scale, scaled):
        o, f = self.o, self.font
        o.write(f, struct.pack('<iiI', x, y, color))
        o.write(f + 0x10, struct.pack('<f', scale))
        o.u32(f + 0x18, scaled)
        self.p.probe_font_set(self.pfont, x, y, color, scale, scaled)

    def op(self, op, a=0, b=0, text=None, color=-1, pane=True):
        self.calls += 1
        self.counts[OP_NAMES[op]] = self.counts.get(OP_NAMES[op], 0) + 1
        otext = 0
        if text is not None:
            self.o.write(self.text, text + b'\0')
            otext = self.text
        opane = self.pane if pane else 0
        u = lambda v: v & 0xffffffff  # noqa: E731
        args = {0: (a & 0xff,), 1: (a & 0xff,), 2: (a & 0xff,), 3: (otext, u(a)), 4: (a & 0xff, opane),
                5: (otext, u(color), opane), 6: (u(a), u(b), otext, u(color), opane), 7: (otext, u(color), opane),
                8: (u(a), u(b), otext, u(color), opane)}[op]
        r = self.b.call(OPS[op], ecx=self.font, args=args)
        if op in (0, 1):
            r = self.where(r & 0xffffffff)
        elif op in (5, 6):
            r = 0
        c = self.p.probe_font_op(self.pfont, op, a, b, text, color, 0 if pane else -1)
        what = f'{OP_NAMES[op]}(a={a}, b={b}, text={text!r}, color={color}, pane={pane})'
        if r != c:
            finish(False, f'FAIL: {what}: original {r}, port {c}')
        self.check(what)


def main():
    calls = int(sys.argv[1]) if len(sys.argv) > 1 else 6000
    t = Test()
    rng = random.Random(29)
    t.set_pane(0, 0, W - 1, H - 1)

    # A file that isn't there; then find on what it leaves (the not-looked-up marker comes back).
    t.new()
    if t.init('nothere') == 0:
        finish(False, 'FAIL: init(\'nothere\') worked')
    for ch in (0, 65, 97, 255):
        t.op(0, a=ch)
        t.op(1, a=ch)

    t.new()
    if t.init('font') != 0:
        finish(False, 'FAIL: init(\'font\') failed on both sides')
    # Every letter: looked up, measured, drawn, at each scale.
    for scale in SCALES:
        for scaled in (1, 0) if scale == 2.0 else (1,):
            t.fill(bytes(W * H))
            t.set_pane(0, 0, W - 1, H - 1)
            for ch in range(256):
                t.set(4 + (ch % 16) * 9, 4 + (ch // 16) * 7, ch, scale, scaled)
                t.op(0, a=ch)
                t.op(1, a=ch)
                t.op(2, a=ch)
                t.op(4, a=ch)
    # Random calls: places across random panes' edges, strings of the font's letters and others.
    letters = bytes(range(0x20, 0x7f)) + b'\n\n\xe9\xff\x01'
    for i in range(calls):
        if i % 50 == 0:
            t.fill(bytes(rng.randrange(256) for _ in range(W * H)))
            x0, y0 = rng.randint(-30, W), rng.randint(-30, H)
            t.set_pane(x0, y0, x0 + rng.randint(-2, 120), y0 + rng.randint(-2, 90))
            scale = rng.choice(SCALES + (2.0, 2.0, 1.0, rng.uniform(0.1, 4)))
            t.set(0, 0, rng.randrange(256), scale, rng.choice((1, 1, 1, 0)))
        x, y = rng.randint(-60, W + 20), rng.randint(-40, H + 20)
        text = bytes(rng.choice(letters) for _ in range(rng.choice((0, rng.randint(1, 20)))))
        color = rng.choice((-1, rng.randrange(256)))
        k = rng.randrange(8)
        if k == 0:
            t.op(4, a=rng.randrange(256))
        elif k == 1:
            t.op(3, a=rng.choice((0, 1, 7)), text=text)
        elif k == 2:
            t.op(5, text=text, color=color)
        elif k == 3:
            t.op(6, a=x, b=y, text=text, color=color, pane=rng.random() < 0.9)
        elif k == 4:
            t.op(7, text=text, color=color)
        elif k == 5:
            t.op(8, a=x, b=y, text=text, color=color, pane=rng.random() < 0.9)
        elif k == 6:
            t.op(2, a=rng.randrange(256))
        else:
            t.op(6, a=x, b=y, text=text, color=color)
    counts = ', '.join(f'{n} {k}' for k, n in sorted(t.counts.items()))
    finish(True, f'OK: font.bin loaded the same, a missing font failed the same; {t.calls} calls matched ({counts})')


if __name__ == '__main__':
    main()
