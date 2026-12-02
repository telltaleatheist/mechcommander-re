"""The interface's base against the original x86 (docs/gui.md): aFont, aObject and the timer manager.

    .venv/bin/python tests/differential/test_gui.py [rounds]

- aFont: the 26 fonts aSystem::start loads (from MISC.FST; in the fonts of 140 characters, only those), and no font
  loaded: height, width of random texts and
  characters, charactersToWidth with and without word wrap (the text compared after: it is cut and put back);
  writeChar, writeString (with and without a maximum width) and writeStringToNewline, through the font and through
  no font at all, onto random panes of a small window of random bytes, pixel for pixel.
- aObject: `rounds` (default 40) trees of 8 objects on screens of several sizes, each object initialized at a
  random place and size and added under an earlier one, then 150 random calls: addChild, removeChild, setDepth,
  bringToFront (grid objects too), moveTo, resize, globalX/Y, findObject, pointInside, the two rectIntersects, child,
  foremostChild, setState and iconize/maximize/normalize (any number), HideMe and display's slides, draw, display
  (with transparency), drawFramed, drawBox, FillBox, SetBit, the setters. Every object's fields and children after
  each call, every port's pixels and the screen's after each drawing call.
- The timer manager on a fake clock: `rounds` runs of 120 random calls (AddTimer, AddUniqueTimer, the three
  removals, GetTimer, the frame's callback) with up to 100 timers, repeating and one-off, by the tick count and the
  mission's clock; the objects' event handlers remove their timers, all their timers, or add one, while the timers
  are locked. The manager's list, its waiting removals, the callback's place and every event sent, after each call.

Left out: the asserts (addChild's 256th child, someone else's child), what the port guards (a negative child index,
an iconized object drawn without an icon, a slide back with no parent, SetBit past the port of an object grown past
it; writeString cut down to nothing, which the original's VFX_string_draw reads past, docs/fonts.md; a negative timer
index; a timer event that frees its own timer and another, after which the original writes into the freed block; a
removal left waiting with 100 timers, written over the 100th): docs/fixes.md.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import SIGNATURES as FF_SIGNATURES  # noqa: E402
from original import ROOT, STUBS, Original, finish, load_probe  # noqa: E402
from winfiles import fst_entries  # noqa: E402

I32, U32, F32 = ctypes.c_int32, ctypes.c_uint32, ctypes.c_float
PI32, S = ctypes.POINTER(I32), ctypes.c_char_p

# aFont.
F_HEIGHT, F_WIDTH_TEXT, F_WIDTH_CHAR = 0x0060aae0, 0x0060ab00, 0x0060ab70
F_WRITE_CHAR, F_WRITE_STRING, F_WRITE_NL, F_CHARS_TO_WIDTH = 0x0060aba0, 0x0060abf0, 0x0060aca0, 0x0060ad20
FONT_ELEMENT, FONT_ELEMENT_DRAW, FONT_ELEMENT_VTABLE, GLOBAL_PANE = 0x00644870, 0x006448b0, 0x0077c308, 0x007f09c8
FONT_FILES = ['blkfnt.fnt', 'red.fnt', 'yellow.fnt', 'green.fnt', 'blue.fnt', 'gryfnt.fnt', 'white.fnt', 'dim.fnt',
              'yelldrp.fnt', 'bluedrp.fnt'] + [f'{n}{s}.fnt' for s in (10, 12) for n in
                                                ('blkfnt', 'red', 'yellow', 'green', 'blue', 'gryfnt', 'white', 'dim')]
# aObject, aPort, the application.
OBJ_CTOR, PORT_CTOR, FILL_BOX, SET_BIT = 0x0060e440, 0x0060c440, 0x0060eec0, 0x0060fed0
APP_VTABLE = 0x0077af08
SLOTS = {'init': 0x04, 'moveTo': 0x1c, 'resize': 0x20, 'addChild': 0x28, 'removeChild': 0x2c,
         'numberOfChildren': 0x34, 'globalX': 0x38, 'globalY': 0x3c, 'draw': 0x40, 'findObject': 0x44,
         'pointInside': 0x48, 'rectIntersectRect': 0x4c, 'rectIntersect': 0x50, 'setDepth': 0x78,
         'bringToFront': 0x80, 'foremostChild': 0x84, 'child': 0x8c, 'startDrag': 0x9c, 'setBackColor': 0xb0,
         'setState': 0xb8, 'iconize': 0xbc, 'normalize': 0xc0, 'maximize': 0xc4, 'display': 0xc8,
         'drawFramed': 0xf0, 'drawBox': 0xf8, 'ShowGUIWindow': 0xfc, 'HideMe': 0x108, 'SetHideDirection': 0x110,
         'SetTransparent': 0x114}
# The probe's op numbers (probe_aobj_op).
OPS = ['init', 'addChild', 'removeChild', 'setDepth', 'bringToFront', 'moveTo', 'resize', 'globalX', 'globalY',
       'findObject', 'pointInside', 'rectIntersect', 'rectIntersectRect', 'child', 'foremostChild', 'setState',
       'HideMe', 'display', 'draw', 'drawFramed', 'drawBox', 'FillBox', 'SetBit', 'setBackColor', 'SetHideDirection',
       'SetTransparent', 'ShowGUIWindow', 'gridSnap', 'iconize', 'maximize', 'normalize', 'numberOfChildren',
       'startDrag']
# The fields probe_aobj_state gives, at their offsets: (name, offset, size).
FIELDS = [('gridSnap', 0x04, 4), ('frame', 0x08, 'frame'), ('width', 0x0c, 4), ('height', 0x10, 4), ('x', 0x14, 4),
          ('y', 0x18, 4), ('depth', 0x1c, 4), ('maxW', 0x20, 4), ('maxH', 0x24, 4), ('maxX', 0x28, 4),
          ('maxY', 0x2c, 4), ('normalW', 0x30, 4), ('normalH', 0x34, 4), ('normalX', 0x38, 4), ('normalY', 0x3c, 4),
          ('iconW', 0x40, 4), ('iconH', 0x44, 4), ('iconX', 0x48, 4), ('iconY', 0x4c, 4), ('state', 0x50, 4),
          ('showing', 0x54, 4), ('field58', 0x58, 2), ('hidden', 0x5c, 4), ('slide', 0x60, 4),
          ('hideDirection', 0x64, 1), ('savedX', 0x68, 4), ('savedY', 0x6c, 4), ('transparent', 0x70, 4),
          ('numChildren', 0x470, 4), ('parent', 0x474, 'obj'), ('dragX', 0x484, 4), ('dragY', 0x488, 4),
          ('dragging', 0x48c, 4), ('animating', 0x490, 4), ('backColor', 0x494, 4)]
# Globals and imports.
SCREEN_PORT, SCREEN_WINDOW, APPLICATION = 0x007aa7d0, 0x007ab154, 0x007aae80
SCENARIO_TIME, MOUSE_THREAD = 0x007f09c4, 0x007bbbc0
GUI_MALLOC, GUI_FREE, NEW, DELETE, ASSERT = 0x00648020, 0x00648230, 0x007602a4, 0x007602b2, 0x00644250
IS_BAD_READ_PTR, GET_TICK_COUNT, GET_MESSAGE_POS, MAP_WINDOW_POINTS = 0x0077a090, 0x0077a09c, 0x0077a28c, 0x0077a210
# The timer manager.
TM_NEW, TM_CTOR, TM_INIT = 0x00615b40, 0x00615af0, 0x00615b80
TM_ADD_UNIQUE, TM_ADD, TM_REMOVE_ALL, TM_REMOVE, TM_REMOVE_INDEX = 0x00615c30, 0x00615cb0, 0x00615d60, 0x00615e40, \
    0x00615f10
TM_GET_INDEX, TM_GET, TIMER_CALLBACK = 0x00615fc0, 0x00615fe0, 0x006158f0
SYS_ADD_TIMER, SYS_REMOVE_TIMER, SYS_REMOVE_TIMERS = 0x00615530, 0x006155f0, 0x00615640

SIGNATURES = {
    'probe_afont_set': ([S, I32], None),
    'probe_afont_measure': ([I32, S, I32, I32], I32),
    'probe_afont_write': ([I32, I32, S, I32, I32, PI32, I32, I32, S, I32], I32),
    'probe_font_element': ([I32, I32, S, I32, I32, PI32, ctypes.c_float, ctypes.c_float, S, I32,
                            ctypes.POINTER(ctypes.c_uint32)], None),
    'probe_aobj_reset': ([I32, I32, I32, I32], None),
    'probe_aobj_op': ([I32, I32, I32, I32, I32, I32, I32], I32),
    'probe_aobj_state': ([I32, PI32], I32),
    'probe_aobj_pixels': ([I32, S], I32),
    'probe_aobj_set_pixels': ([I32, S], None),
    'probe_timer_reset': ([I32], None),
    'probe_timer_object': ([I32, I32, I32], None),
    'probe_timer_clock': ([U32, F32], None),
    'probe_timer_op': ([I32, I32, I32, I32, I32, I32, I32], I32),
    'probe_timer_state': ([PI32, PI32, PI32, I32], I32),
}


def fail(what):
    finish(False, f'FAIL: {what}')


def s32(v):
    v &= 0xffffffff
    return v - (1 << 32) if v & 0x80000000 else v


def u(v):
    return v & 0xffffffff


class Gui:
    def __init__(self):
        self.o = o = Original()
        self.p = p = load_probe()
        for name, (args, res) in {**SIGNATURES, **FF_SIGNATURES}.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        self.tick = 0
        self.seen = dict(events=0, waiting=0, slides=0, pixels=0, iconized=0, snaps=0, found=0)
        self.seen['font elements'] = 0
        # guiHeap's malloc (thiscall) and free, the program's new and delete: fresh zeroed memory, never freed.
        o.stub_function(GUI_MALLOC, lambda o_: o_.alloc(max(o_.arg(0), 1)), 4)
        o.stub_function(GUI_FREE, lambda o_: 0, 4)
        o.stub_function(NEW, lambda o_: o_.alloc(max(o_.arg(0), 1)))
        o.stub_function(DELETE, lambda o_: 0)
        o.stub_function(ASSERT, lambda o_: o_.arg(0) or fail(f'the original asserted ({o_.arg(1):#x})'))
        o.stub_import(IS_BAD_READ_PTR, lambda o_: 0, 8)
        o.stub_import(GET_TICK_COUNT, lambda o_: self.tick, 0)
        o.stub_import(GET_MESSAGE_POS, lambda o_: 0, 0)
        o.stub_import(MAP_WINDOW_POINTS, lambda o_: 0, 16)
        o.u32(MOUSE_THREAD, 0)
        # The application: aSystem's vtable (its width and height), the screen's size, no callbacks.
        self.app = o.alloc(0xb0c)
        o.u32(self.app, APP_VTABLE)
        o.u32(APPLICATION, self.app)
        self.text = o.alloc(0x400)

    def vcall(self, obj, slot, *args):
        return self.o.call(self.o.r32(self.o.r32(obj) + SLOTS[slot]), ecx=obj, stack_args=[u(a) for a in args])

    # --- aFont ---
    def fonts(self):
        """(name, bytes) of the interface's 26, from MISC.FST."""
        p = self.p
        path = next(f for f in (ROOT / 'game' / 'install').glob('*.[fF][sS][tT]') if f.name.upper() == 'MISC.FST')
        buf = ctypes.create_string_buffer(1 << 20)
        ff = p.probe_ff_new()
        if p.probe_ff_open(ff, str(path).encode()) != 0:
            fail('open MISC.FST')
        found = {}
        for _, _, size, name in fst_entries(path):
            short = name.split('\\')[-1].lower()
            if short in FONT_FILES:
                i = p.probe_ff_openfast(ff, name.encode('latin-1'))
                n = p.probe_ff_read(ff, i, buf, size)
                p.probe_ff_closefast(ff, i)
                found[short] = buf.raw[:n]
        p.probe_ff_close(ff)
        missing = [f for f in FONT_FILES if f not in found]
        if missing:
            fail(f'not in MISC.FST: {missing}')
        return [(f, found[f]) for f in FONT_FILES]

    @staticmethod
    def random_text(r, count=256):
        """Up to 40 characters below `count` (a font of 140 offsets takes those past it from its pixels: offsets
        anywhere, docs/fonts.md), mostly printable, spaces and a few newlines."""
        pool = [c for c in list(range(0x20, 0x7f)) * 4 + [0x20] * 60 + list(range(1, 256)) + [0x0a] * 6 if c < count]
        return bytes(r.choice(pool) for _ in range(r.randrange(0, 40)))

    def run_fonts(self, r):
        o, p = self.o, self.p
        font, element = o.alloc(0x104), o.alloc(0x24)
        o.write(font + 4, bytes(range(256)))
        win_w, win_h = 96, 40
        window, buffer, pane = o.alloc(20), o.alloc(win_w * win_h), o.alloc(20)
        checks = 0
        for name, data in self.fonts() + [('no font', b'')]:
            if data:
                odata = o.alloc(len(data) + 0x10000)
                o.write(odata, data)
                o.u32(font, odata)
            else:
                o.u32(font, 0)
            p.probe_afont_set(data, len(data))
            count = min(256, struct.unpack_from('<i', data, 4)[0]) if data else 256
            got, want = p.probe_afont_measure(0, b'', 0, 0), s32(o.call(F_HEIGHT, ecx=font))
            if got != want:
                fail(f'{name}: height {got}, the original {want}')
            for _ in range(300):
                text = self.random_text(r, count)
                kind = r.randrange(4)
                limit, wrap = r.randrange(-5, 300), r.choice([0, 1])
                o.write(self.text, text + b'\0' + bytes(8))
                if kind == 1:
                    want = o.call(F_WIDTH_TEXT, ecx=font, stack_args=(self.text,))
                elif kind == 2:
                    want = o.call(F_WIDTH_CHAR, ecx=font, stack_args=(text[0] if text else 0,))
                elif kind == 3:
                    want = o.call(F_CHARS_TO_WIDTH, ecx=font, stack_args=(self.text, u(limit), wrap))
                else:
                    continue
                buf = ctypes.create_string_buffer(text + b'\0' + bytes(8), len(text) + 9)
                got = p.probe_afont_measure(kind, buf, limit, wrap)
                if got != s32(want) or buf.raw[:len(text) + 1] != o.read(self.text, len(text) + 1):
                    fail(f'{name}: measure {kind} of {text!r} (max {limit}, wrap {wrap}): {got}, the original '
                         f'{s32(want)}; text after {buf.raw[:len(text) + 1]!r} / {o.read(self.text, len(text) + 1)!r}')
                checks += 1
            for _ in range(200):
                which, no_font = r.randrange(4), r.random() < 0.05
                text = self.random_text(r, count)
                x, y = r.randrange(-30, win_w + 10), r.randrange(-20, win_h + 10)
                pn = [r.randrange(-10, win_w + 10), r.randrange(-10, win_h + 10)]
                pn += [pn[0] + r.randrange(-5, win_w + 5), pn[1] + r.randrange(-5, win_h + 5)]
                max_w = r.choice([-1, -1, r.randrange(0, 200)])
                if which == 1 and max_w != -1 and text:
                    # Cut down to nothing, the original's VFX_string_draw reads on past the empty string into the
                    # rest of the text; the port's stops (FIX (bug), docs/fonts.md): kept to the first character.
                    max_w = max(max_w, p.probe_afont_measure(2, text[:1], 0, 0))
                fill = bytes(r.randrange(256) for _ in range(win_w * win_h))
                o.write(buffer, fill)
                o.write(window, struct.pack('<IiiII', buffer, win_w - 1, win_h - 1, 0, 0))
                o.write(pane, struct.pack('<Iiiii', window, *pn))
                o.write(self.text, text + b'\0' + bytes(8))
                this = 0 if no_font else font
                if which == 3:
                    self.font_element(r, name, font, element, no_font, text, pane, buffer, win_w, win_h, pn)
                    checks += 1
                    continue
                if which == 0:
                    want = o.call(F_WRITE_CHAR, ecx=this, stack_args=(pane, u(x), u(y), text[0] if text else 0))
                elif which == 1:
                    want = o.call(F_WRITE_STRING, ecx=this, stack_args=(pane, u(x), u(y), self.text, u(max_w)))
                else:
                    want = o.call(F_WRITE_NL, ecx=this, stack_args=(pane, u(x), u(y), self.text))
                pbuf = ctypes.create_string_buffer(fill, len(fill))
                ptext = ctypes.create_string_buffer(text + b'\0' + bytes(8), len(text) + 9)
                got = p.probe_afont_write(which, int(no_font), pbuf, win_w, win_h, (I32 * 4)(*pn), x, y, ptext,
                                          max_w)
                if got != s32(want):
                    fail(f'{name}: write {which} {text!r}: {got}, the original {s32(want)}')
                if pbuf.raw != o.read(buffer, win_w * win_h):
                    fail(f'{name}: write {which} {text!r} at {x},{y} on pane {pn} (max {max_w}): pixels differ')
                if ptext.raw[:len(text) + 1] != o.read(self.text, len(text) + 1):
                    fail(f'{name}: write {which} {text!r}: the text after differs')
                checks += 1
        return checks

    def font_element(self, r, name, font, element, no_font, text, pane, buffer, win_w, win_h, pn):
        """A FontElement made on both sides (at a place with a fraction, either sign), then drawn into globalPane."""
        o, p = self.o, self.p
        fx, fy = r.uniform(-30, win_w + 10), r.uniform(-20, win_h + 10)
        fx, fy = struct.unpack('<2f', struct.pack('<2f', fx, fy))
        depth, no_text = r.randrange(-100000, 100000), r.random() < 0.05
        fill = bytes(r.randrange(256) for _ in range(win_w * win_h))
        o.write(buffer, fill)
        o.write(self.text, text + b'\0' + bytes(8))
        o.write(element, bytes(0x24))
        o.call(FONT_ELEMENT, ecx=element, stack_args=(0 if no_font else font, o.floats([fx, fy]),
                                                     0 if no_text else self.text, u(depth)))
        o.u32(GLOBAL_PANE, pane)
        o.call(FONT_ELEMENT_DRAW, ecx=element)
        vt, d, active, _, x, y = struct.unpack_from('<6I', o.read(element, 24))  # +0xc the font
        want = [d, active, x, y, o.r32(element + 0xc) != 0, o.r32(element + 0x18) != 0]
        if vt != FONT_ELEMENT_VTABLE:
            fail(f'{name}: FontElement: the original\'s vtable {vt:#x}')
        pbuf = ctypes.create_string_buffer(fill, len(fill))
        ptext = ctypes.create_string_buffer(text + b'\0' + bytes(8), len(text) + 9)
        out = (ctypes.c_uint32 * 6)()
        p.probe_font_element(int(no_font), int(no_text), pbuf, win_w, win_h, (I32 * 4)(*pn), ctypes.c_float(fx),
                             ctypes.c_float(fy), ptext, depth, out)
        what = f'{name}: FontElement {text!r} at {fx},{fy} on pane {pn}'
        if list(out) != [int(v) for v in want]:
            fail(f'{what}: the element {list(out)}, the original {[int(v) for v in want]}')
        if pbuf.raw != o.read(buffer, win_w * win_h):
            fail(f'{what}: pixels differ')
        self.seen['font elements'] += 1

    # --- aObject ---
    def reset_objects(self, n, w, h, fill):
        o = self.o
        o.u32(self.app + 0x8fc, w)
        o.u32(self.app + 0x900, h)
        port = o.alloc(0x14)
        o.call(PORT_CTOR, ecx=port)
        o.u32(SCREEN_PORT, port)
        o.call(o.r32(o.r32(port)), ecx=port, stack_args=(w, h))
        self.screen = o.alloc(w * h)
        o.write(self.screen, bytes([fill]) * (w * h))
        o.u32(o.r32(port + 0xc), self.screen)
        self.w, self.h = w, h
        self.objs = []
        for _ in range(n):
            a = o.alloc(0x4ac)
            o.call(OBJ_CTOR, ecx=a)
            self.objs.append(a)
        o.u32(SCREEN_WINDOW, self.objs[-1])
        self.p.probe_aobj_reset(n, w, h, fill)

    def index(self, addr):
        if addr == 0:
            return -1
        return self.objs.index(addr) if addr in self.objs else -2

    def orig_state(self, i):
        o, a = self.o, self.objs[i]
        out = []
        for _, off, size in FIELDS:
            if size == 'frame':
                f = o.r32(a + off)
                out += [1 if f else 0] + ([s32(v) for v in struct.unpack('<4i', o.read(f + 4, 16))] if f else [0] * 4)
            elif size == 'obj':
                out.append(self.index(o.r32(a + off)))
            elif size == 2:
                out.append(struct.unpack('<h', o.read(a + off, 2))[0])
            elif size == 1:
                out.append(o.read(a + off, 1)[0])
            else:
                out.append(s32(o.r32(a + off)))
        port = o.r32(a + 0x498)
        out += [s32(o.r32(port + 4)), s32(o.r32(port + 8))] if port else [-9, -9]
        n = min(max(s32(o.r32(a + 0x470)), 0), 255)
        out += [self.index(o.r32(a + 0x74 + 4 * k)) for k in range(n)]
        return out

    def port_state(self, i):
        out = (I32 * 600)()
        n = self.p.probe_aobj_state(i, out)
        return list(out[:n])

    def names(self):
        out = []
        for name, _, size in FIELDS:
            out += [name, 'x0', 'y0', 'x1', 'y1'] if size == 'frame' else [name]
        return out + ['portW', 'portH']

    def compare_objects(self, what):
        for i in range(len(self.objs)):
            a, b = self.orig_state(i), self.port_state(i)
            if a != b:
                names = self.names()
                diffs = [f'{names[k] if k < len(names) else "child " + str(k - len(names))}: port {b[k]} original '
                         f'{a[k]}' for k in range(min(len(a), len(b))) if a[k] != b[k]]
                fail(f'{what}: object {i}: {"; ".join(diffs[:8]) or f"lengths {len(b)} / {len(a)}"}')

    def orig_pixels(self, i):
        o = self.o
        if i < 0:
            return o.read(self.screen, self.w * self.h)
        port = o.r32(self.objs[i] + 0x498)
        if not port:
            return b''
        bitmap = o.r32(port + 0xc)
        buf = o.r32(bitmap) if bitmap else 0
        if not buf:
            return b''
        return o.read(buf, s32(o.r32(port + 4)) * s32(o.r32(port + 8)))

    def port_pixels(self, i):
        out = ctypes.create_string_buffer(self.w * self.h if i < 0 else 0x40000)
        n = self.p.probe_aobj_pixels(i, out)
        return out.raw[:n]

    def compare_pixels(self, what):
        self.seen['pixels'] += 1
        for i in [-1] + list(range(len(self.objs))):
            if self.orig_pixels(i) != self.port_pixels(i):
                fail(f'{what}: {"the screen" if i < 0 else f"object {i}"}\'s pixels differ')

    def refill(self, r):
        """Each port's pixels set to the same random bytes on both sides (new ports hold different leftovers)."""
        o = self.o
        for i, a in enumerate(self.objs):
            port = o.r32(a + 0x498)
            if not port:
                continue
            n = s32(o.r32(port + 4)) * s32(o.r32(port + 8))
            buf = o.r32(o.r32(port + 0xc))
            if n <= 0 or not buf:
                continue
            data = r.randbytes(n)
            o.write(buf, data)
            self.p.probe_aobj_set_pixels(i, data)

    def op(self, name, i, *args):
        """The call on both sides; the original's and the port's results."""
        o, a = self.o, self.objs[i]
        args = list(args) + [0] * (5 - len(args))
        if name == 'gridSnap':
            o.u32(a + 4, args[0])
            want = 0
        elif name == 'FillBox':
            want = o.call(FILL_BOX, ecx=a, stack_args=[u(v) for v in args[:5]])
            want = 0
        elif name == 'SetBit':
            o.call(SET_BIT, ecx=a, stack_args=[u(v) for v in args[:3]])
            want = 0
        elif name in ('addChild', 'removeChild'):
            want = self.vcall(a, name, self.objs[args[0]] if args[0] >= 0 else 0)
            want = 0
        elif name == 'init':
            want = s32(self.vcall(a, 'init', *args[:4], 0))
        elif name in ('findObject', 'child', 'foremostChild'):
            want = self.index(self.vcall(a, name, *args[:2]))
        elif name in ('globalX', 'globalY', 'pointInside', 'rectIntersect', 'rectIntersectRect', 'numberOfChildren'):
            want = s32(self.vcall(a, name, *args[:4]))
        else:
            n = {'setDepth': 1, 'bringToFront': 1, 'moveTo': 3, 'resize': 2, 'setState': 1, 'HideMe': 1,
                 'display': 0, 'draw': 0, 'drawFramed': 2, 'drawBox': 5, 'setBackColor': 1, 'SetHideDirection': 1,
                 'SetTransparent': 1, 'ShowGUIWindow': 1, 'iconize': 0, 'maximize': 0, 'normalize': 0,
                 'startDrag': 2}[name]
            self.vcall(a, name, *args[:n])
            want = 0
        got = self.p.probe_aobj_op(OPS.index(name), i, *args[:5])
        return want, got

    def run_objects(self, r, rounds):
        calls = 0
        for rnd in range(rounds):
            w, h = r.choice([(160, 120), (100, 80), (64, 200), (200, 50)])
            n = 8
            # One more, screenWindow, with no children: aRedrawScreen draws nothing (iconized objects have no icon).
            self.reset_objects(n + 1, w, h, r.randrange(256))
            for i in range(n):
                if i == 0:
                    args = (0, 0, w, h)
                else:
                    args = (r.randrange(-20, w), r.randrange(-20, h), r.randrange(1, 80), r.randrange(1, 80))
                want, got = self.op('init', i, *args)
                if want != got:
                    fail(f'round {rnd}: init {i}: {got}, the original {want}')
            self.refill(r)
            self.compare_objects(f'round {rnd}: made')
            parent = {0: None}
            for i in range(1, n):
                parent[i] = r.choice(list(parent))
                if r.random() < 0.4:  # a grid object under the root, near the corner of one of four squares
                    self.op('gridSnap', i, -1)
                    self.op('moveTo', i, 40 * r.randrange(0, 2) + r.randrange(0, 8), 40 * r.randrange(0, 2) +
                            r.randrange(0, 8), 0)
                    parent[i] = 0
                self.op('addChild', parent[i], i)
                self.compare_objects(f'round {rnd}: addChild {parent[i]} <- {i}')
            for step in range(150):
                what = f'round {rnd} step {step}'
                state = {i: dict(zip(self.names(), self.port_state(i))) for i in range(n)}
                i = r.randrange(n)
                name = r.choice(['slide', 'slide', 'addChild', 'removeChild', 'setDepth', 'bringToFront', 'bringToFront', 'moveTo',
                                 'resize', 'globalX', 'globalY', 'findObject', 'findObject', 'pointInside',
                                 'rectIntersect', 'rectIntersectRect', 'child', 'foremostChild', 'setState',
                                 'HideMe', 'display', 'display', 'draw', 'drawFramed', 'drawBox', 'FillBox', 'SetBit',
                                 'setBackColor', 'SetHideDirection', 'SetTransparent', 'ShowGUIWindow', 'gridSnap',
                                 'iconize', 'maximize', 'normalize', 'numberOfChildren', 'startDrag'])

                def subtree(k):
                    out = [k]
                    for c, pc in parent.items():
                        if pc == k:
                            out += subtree(c)
                    return out
                args = ()
                if name == 'addChild':
                    free = [c for c in range(1, n) if parent[c] is None and c not in self.ancestors(parent, i)
                            and c != i]
                    if not free:
                        continue
                    c = r.choice(free)
                    args = (c,)
                elif name == 'removeChild':
                    c = r.randrange(n)
                    args = (c,)
                elif name == 'setDepth':
                    args = (r.choice([0, 0, 1, -1, 5, 100, -100, r.randrange(-200, 200)]),)
                elif name == 'bringToFront':
                    args = (r.choice([0, 0, -1, 1]),)
                    grid = [k for k in range(1, n) if state[k]['gridSnap']]
                    if grid and r.random() < 0.7:  # a grid object, moving those on its square
                        i, args = r.choice(grid), (0,)
                elif name == 'moveTo':
                    args = (r.randrange(-60, w + 20), r.randrange(-60, h + 20), r.choice([0, -1]))
                elif name == 'resize':
                    args = (r.randrange(-5, 90), r.randrange(-5, 90))
                elif name == 'findObject' or name == 'pointInside':
                    args = (r.randrange(-10, w + 10), r.randrange(-10, h + 10))
                    k = r.randrange(n)
                    if r.random() < 0.6 and state[k]['frame']:  # a point in (or on the edge of) an object's frame
                        args = (r.randrange(state[k]['x0'] - 1, state[k]['x1'] + 2),
                                r.randrange(state[k]['y0'] - 1, state[k]['y1'] + 2))
                    if name == 'findObject' and r.random() < 0.6:
                        i = 0
                elif name in ('rectIntersect', 'rectIntersectRect'):
                    x0, y0 = r.randrange(-30, w + 10), r.randrange(-30, h + 10)
                    args = (x0, y0, x0 + r.randrange(-10, 80), y0 + r.randrange(-10, 80))
                elif name == 'child':
                    args = (r.randrange(0, 10),)
                elif name == 'foremostChild':
                    args = (r.choice([0, 1, -1, 5, 100, -100]),)
                elif name == 'setState':
                    args = (r.choice([0, 1, 2, 2, 3, -1]),)
                elif name == 'HideMe':
                    args = (r.choice([0, -1, 1]),)
                elif name == 'drawFramed':
                    args = (r.choice([0, 1]), r.choice([0, 1]))
                elif name == 'drawBox':
                    sw, sh = state[i]['width'], state[i]['height']
                    args = (r.randrange(256),) + tuple(r.choice([-1, r.randrange(-3, max(sw, sh) + 3)])
                                                      for _ in range(4))
                elif name == 'FillBox':
                    sw, sh = state[i]['width'], state[i]['height']
                    x0, y0 = r.randrange(0, max(sw, 1)), r.randrange(0, max(sh, 1))
                    args = (x0, y0, r.randrange(x0, max(sw, 1)), r.randrange(y0, max(sh, 1)), r.randrange(256))
                elif name == 'SetBit':
                    args = (r.randrange(-3, 90), r.randrange(-3, 90), r.randrange(256))
                elif name == 'setBackColor':
                    args = (r.choice([0xff, r.randrange(256)]),)
                elif name == 'SetHideDirection':
                    args = (r.randrange(0, 5),)
                elif name in ('SetTransparent', 'ShowGUIWindow'):
                    args = (r.choice([0, -1, 1]),)
                elif name == 'gridSnap':
                    args = (r.choice([0, -1]),)
                elif name == 'startDrag':
                    args = (r.randrange(-50, 50), r.randrange(-50, 50))
                if name == 'slide':
                    if parent[i] is None:
                        continue
                    self.slide(r, i, parent, subtree, what)
                    calls += 1
                    continue
                # What the port guards against (and the original crashes on): an iconized object drawn without an
                # icon, a slide back with no parent.
                tree = subtree(i)
                if name == 'draw' and any(state[k]['state'] == 2 for k in tree):
                    continue
                if name == 'display' and any(state[k]['slide'] != 0 and not state[k]['hidden']
                                             and parent[k] is None for k in tree):
                    continue
                if name == 'HideMe' and parent[i] is None:
                    continue
                if name == 'SetBit' and state[i]['width'] * args[1] + args[0] >= state[i]['portW'] * state[i]['portH'] \
                        and 0 <= args[0] < state[i]['width'] and 0 <= args[1] < state[i]['height']:
                    continue  # an object grown past its port: the pixel past the port's buffer (FIX (A))
                want, got = self.op(name, i, *args)
                calls += 1
                if name == 'addChild':
                    parent[args[0]] = i
                elif name == 'removeChild' and parent.get(args[0]) == i:
                    parent[args[0]] = None
                if want != got:
                    fail(f'{what}: {name}{args} on {i}: {got}, the original {want}')
                self.compare_objects(f'{what}: {name}{args} on {i}')
                after = dict(zip(self.names(), self.port_state(i)))
                self.seen['iconized'] += after['state'] == 2 and state[i]['state'] != 2
                self.seen['found'] += name == 'findObject' and got >= 0
                self.seen['snaps'] += name == 'bringToFront' and any(
                    dict(zip(self.names(), self.port_state(k)))['x'] != state[k]['x'] for k in range(n) if k != i)
                if name in ('display', 'draw', 'drawFramed', 'drawBox', 'FillBox', 'SetBit'):
                    self.compare_pixels(f'{what}: {name}{args} on {i}')
                if name in ('resize', 'setState', 'iconize', 'maximize', 'normalize'):
                    self.refill(r)
            self.compare_pixels(f'round {rnd}: the end')
        return calls

    def slide(self, r, i, parent, subtree, what):
        """HideMe (off or back) on i, then display on it (or its parent) until the slide stops or 12 frames."""
        v = r.choice([-1, 0])
        self.op('SetHideDirection', i, r.randrange(0, 5))
        want, got = self.op('HideMe', i, v)
        self.compare_objects(f'{what}: slide {i}: HideMe({v})')
        for frame in range(12):
            st = {k: dict(zip(self.names(), self.port_state(k))) for k in range(len(self.objs) - 1)}
            if st[i]['slide'] == 0:
                break
            target = i if r.random() < 0.7 or parent[i] is None else parent[i]
            if any(st[k]['slide'] != 0 and not st[k]['hidden'] and parent[k] is None for k in subtree(target)):
                break
            self.op('display', target)
            self.seen['slides'] += 1
            self.compare_objects(f'{what}: slide {i}: display {target} (frame {frame})')
            self.compare_pixels(f'{what}: slide {i}: display {target} (frame {frame})')

    @staticmethod
    def ancestors(parent, k):
        out = []
        while k is not None:
            out.append(k)
            k = parent.get(k)
        return out

    # --- the timer manager ---
    def handler(self, log_stub, waiting_stub):
        """The timer objects' handleEvent (thiscall, the event; ret 4): logs (the stub), then the object's action
        (+4): 1 application->RemoveTimer(this, id +8), 2 RemoveTimers(this), 3 AddTimer(this, id, 0, 0, 0, 0); then
        logs the removals left waiting (the second stub)."""
        app = struct.pack('<I', APPLICATION)
        call = lambda addr: b'\xb8' + struct.pack('<I', addr) + b'\xff\xd0'  # noqa: E731 mov eax, addr; call eax
        ecx_app = b'\x8b\x0d' + app
        remove = b'\xff\x76\x08\x56' + ecx_app + call(SYS_REMOVE_TIMER)
        remove_all = b'\x56' + ecx_app + call(SYS_REMOVE_TIMERS)
        add = b'\x6a\x00' * 4 + b'\xff\x76\x08\x56' + ecx_app + call(SYS_ADD_TIMER)
        end = b'\x56' + call(waiting_stub) + b'\x5e\xc2\x04\x00'
        # Laid out: head; cmp 1/jne; remove; jmp end; cmp 2/jne; remove_all; jmp end; cmp 3/jne; add; end.
        part3 = b'\x83\xf8\x03' + b'\x75' + bytes([len(add)]) + add
        part2 = b'\x83\xf8\x02' + b'\x75' + bytes([len(remove_all) + 2]) + remove_all + b'\xeb' + bytes([len(part3)])
        part1 = b'\x83\xf8\x01' + b'\x75' + bytes([len(remove) + 2]) + remove + b'\xeb' + \
            bytes([len(part2) + len(part3)])
        head = b'\x56\x8b\xf1\xff\x74\x24\x08\x56' + call(log_stub) + b'\x8b\x46\x04'
        return self.o.code(head + part1 + part2 + part3 + end)

    def reset_timers(self, n):
        o = self.o
        o.u32(self.app + 0x910, 0)
        o.write(self.app + 0x914, bytes(4 * 99))
        m = o.call(TM_NEW, stack_args=(0x4b8,))
        o.write(m, bytes(0x4b8))
        o.call(TM_CTOR, ecx=m)
        o.u32(self.app + 0xae4, m)
        o.call(TM_INIT, ecx=m)
        self.manager = m
        self.tobjs = []
        for _ in range(n):
            a = o.alloc(0x10)
            o.u32(a, self.tvtable)
            self.tobjs.append(a)
        self.tlog = []
        self.last_log = []
        self.p.probe_timer_reset(n)

    def tindex(self, addr):
        if addr == 0:
            return -1
        return self.tobjs.index(addr) if addr in self.tobjs else -2

    def orig_timers(self):
        o, m = self.o, self.manager
        count, whack = s32(o.r32(m)), s32(o.r32(m + 4))
        cb = o.r32(m + 0x4ac)
        ncb = s32(o.r32(self.app + 0x910))
        out = [count, whack, s32(o.r32(m + 0x4b0)),
               int(any(o.r32(self.app + 0x914 + 4 * k) == cb for k in range(max(ncb, 0)))), ncb]
        for k in range(min(count, 99)):
            t = o.r32(m + 8 + 4 * k)
            interval, last, obj, tid, typ, param, flag = struct.unpack('<IIIh2xiii', o.read(t, 0x1c))
            out += [self.tindex(obj), tid, s32(interval), s32(last), typ, param, flag]
        for k in range(min(whack, 99)):
            obj, tid = struct.unpack('<Ii', o.read(m + 0x194 + 8 * k, 8))
            out += [self.tindex(obj), tid]
        return out

    def port_timers(self):
        room = 4000
        while True:
            out, log, nlog = (I32 * 2000)(), (I32 * room)(), I32(0)
            n = self.p.probe_timer_state(out, log, ctypes.byref(nlog), room)
            if nlog.value <= room:
                return list(out[:n]), list(log[:nlog.value])
            room = nlog.value

    def run_timers(self, r, rounds):
        o = self.o

        def log_event(o_):
            e = o_.read(o_.arg(1), 0x28)
            typ, wparam = struct.unpack_from('<i', e, 0)[0], struct.unpack_from('<I', e, 0x1c)[0]
            self.tlog += [self.tindex(o_.arg(0)), typ, s32(wparam)]
        def log_waiting(o_):
            self.tlog.append(s32(o_.r32(self.manager + 4)))
            self.seen['waiting'] += o_.r32(self.manager + 4) != 0
        log_stub = STUBS + 16 * len(o.stubs)
        o.stubs[log_stub] = (log_event, 8)
        waiting_stub = STUBS + 16 * len(o.stubs)
        o.stubs[waiting_stub] = (log_waiting, 4)
        self.tvtable = o.alloc(0x100)
        o.u32(self.tvtable + 0x54, self.handler(log_stub, waiting_stub))
        calls = 0
        for rnd in range(rounds):
            n = 5
            self.reset_timers(n)
            actions = {}
            for k in range(n):
                action, tid = r.choice([0, 0, 1, 2, 3]), r.randrange(0, 4)
                actions[k] = action
                o.write(self.tobjs[k] + 4, struct.pack('<Ii', action, tid))
                self.p.probe_timer_object(k, action, tid)
            self.tick, scenario = r.randrange(0, 1 << 32), 0.0
            for step in range(120):
                what = f'timers round {rnd} step {step}'
                if r.random() < 0.3:
                    self.tick = (self.tick + r.choice([0, 1, 10, 100, 1000, 5000, r.randrange(1 << 32)])) & 0xffffffff
                    scenario = r.choice([scenario, scenario + 0.25, scenario + 3.0, float(r.randrange(0, 4000))])
                o.write(SCENARIO_TIME, struct.pack('<f', scenario))
                self.p.probe_timer_clock(self.tick, scenario)
                count = s32(o.r32(self.manager))
                op = r.choice([0, 0, 0, 1, 2, 3, 4, 5, 5, 5, 6, 7])
                if op in (0, 1) and count >= 99:
                    continue  # the 100th: below
                adders = sum(actions[k_] == 3 and o.r32(o.r32(self.manager + 8 + 4 * j) + 8) == self.tobjs[k_]
                             for j in range(min(count, 99)) for k_ in range(n))
                if op == 5 and count + adders >= 100:
                    # Each event of an object that adds a timer adds one: the 100th, then a removal left waiting,
                    # would put the object over it (the port's FIX (A), docs/gui.md).
                    continue
                k = r.randrange(-1, n) if op in (2, 3, 7) else r.randrange(n)
                tid = r.randrange(0, 4)
                interval = r.choice([0, 1, 10, 100, 1000, r.randrange(1 << 32)])
                typ = r.choice([0, 0, 0, 0x12, 0x400, 7])
                param = r.choice([0, 1, -1, r.randrange(-1000, 1000)])
                flag = r.choice([0, 0, 0, 1])
                index = r.randrange(-1, count + 2)
                if op in (2, 3) and k < 0:
                    continue
                if op in (0, 1) and actions[k] == 2 and any(
                        o.r32(o.r32(self.manager + 8 + 4 * j) + 8) == self.tobjs[k] for j in range(min(count, 99))):
                    # One timer at most for an object whose event removes all its timers: with two, the event frees
                    # its own timer and another, and the original then writes into the freed block (guiHeap's free
                    # list), the port's FIX (A) (docs/gui.md). The kept quirk with one other removed still runs.
                    continue
                if op in (4, 6) and index < 0:
                    continue  # the port's guard (a negative index reads the counts as a timer)
                self.timer_op(op, r, what, k, tid, interval, typ, param, flag, index)
                calls += 1
            if rnd % 5 == 0:
                # Filled up: the 100th timer (in the first waiting removal's place, a quirk) and past it (-1). Past
                # here the original takes an object's address for a timer: the round ends.
                for _ in range(101 - s32(o.r32(self.manager))):
                    self.timer_op(0, r, f'timers round {rnd}: filling up', 0, 1, 1 << 30)
                    calls += 1
        return calls

    def timer_op(self, op, r, what, k=0, tid=0, interval=100, typ=0, param=0, flag=0, index=0):
        o, m = self.o, self.manager
        obj = self.tobjs[k] if k >= 0 else 0
        if op == 0:
            want = s32(o.call(TM_ADD, ecx=m, stack_args=(obj, tid, u(interval), u(typ), u(param), flag)))
        elif op == 1:
            want = s32(o.call(TM_ADD_UNIQUE, ecx=m, stack_args=(obj, tid, u(interval), u(typ), u(param), flag)))
        elif op == 2:
            o.call(TM_REMOVE, ecx=m, stack_args=(obj, tid))
            want = 0
        elif op == 3:
            o.call(TM_REMOVE_ALL, ecx=m, stack_args=(obj,))
            want = 0
        elif op == 4:
            o.call(TM_REMOVE_INDEX, ecx=m, stack_args=(u(index),))
            want = 0
        elif op == 5:
            o.call(TIMER_CALLBACK)
            want = 0
        elif op == 6:
            t = o.call(TM_GET_INDEX, ecx=m, stack_args=(u(index),))
            want = self.tindex(o.r32(t + 8)) if t else -1
        else:
            t = o.call(TM_GET, ecx=m, stack_args=(obj, tid))
            count = s32(o.r32(m))
            want = next((j for j in range(min(count, 99)) if o.r32(m + 8 + 4 * j) == t), -1) if t else -1
        got = self.p.probe_timer_op(op, k, index if op in (4, 6) else tid, interval, typ, param, flag)
        if got != want:
            fail(f'{what}: op {op} (object {k}, id {tid}, index {index}): {got}, the original {want}')
        a = self.orig_timers()
        b, log = self.port_timers()
        self.seen['events'] += (len(log) - len(self.last_log)) // 4
        self.last_log = log
        if a != b:
            fail(f'{what}: op {op} (object {k}, id {tid}, interval {interval}, type {typ:#x}, index {index}): '
                 f'the manager: port {b[:24]}... original {a[:24]}...')
        if log != self.tlog:
            at = next((j for j in range(min(len(log), len(self.tlog))) if log[j] != self.tlog[j]),
                      min(len(log), len(self.tlog)))
            before = len(self.last_log)
            fail(f'{what}: op {op}: the events (index, type, wParam, waiting) differ at {at} ({before} before this call, '
                 f'{len(log)} in the port, {len(self.tlog)} in the original): port {log[max(at - 8, 0):at + 12]}, '
                 f'original {self.tlog[max(at - 8, 0):at + 12]}')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 40
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 40)  # rounds, seed
    g = Gui()
    fonts = g.run_fonts(r)
    objects = g.run_objects(r, rounds)
    timers = g.run_timers(r, rounds)
    s = g.seen
    finish(True, f'OK: aFont {fonts} checks (26 fonts and none, {s["font elements"]} of them FontElements); '
                 f'aObject {objects} calls in {rounds} trees '
                 f'({s["found"]} objects found, {s["snaps"]} grid moves, {s["slides"]} slide steps, {s["iconized"]} '
                 f'iconized, {s["pixels"]} pixel compares); the timer manager {timers} calls in {rounds} runs '
                 f'({s["events"]} events sent, {s["waiting"]} with removals left waiting), against the original')


if __name__ == '__main__':
    main()
