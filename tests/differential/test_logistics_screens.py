"""The logistics file list and generic screen (logistics/loggen.cpp, docs/logistics.md, L4) against the original x86, on
test_logistics_dialogs.py's heaps, pictures and compares: FileScrollPane and GenericScreen.

    .venv/bin/python tests/differential/test_logistics_screens.py [rounds] [seed]

Each of `rounds` (default 20) rounds writes a folder of save games (packet files made by the port's writers: the
planet, the mission number and the resource points), mpk and sol names, the two master mission files, and the
movie, and makes a few file lists and generic screens (a screen from a FIT file of random elements: the background,
buttons with every callback or none, a text box, a file list), then makes random calls: the lists' start folder,
getAllFiles (sorted or not, for .sav, .mpk and .sol), selection, multiplayer, the save pane, the mouse (clicks on
the rows, double clicks, the bar), draw, display, move, resize, ShowGUIWindow (the generic screen's buttons enabled
by the mission, the saves, the movie and the memory), keys, timers and deletes. After each call: its result, every
object found (aObject's fields, its ports, each class's own fields: the names, missions, operations and points, the
elements, the palette), the log (events, sounds, callbacks), the pixels and every 8 calls the heaps.
Each of the first four rounds ends with file lists 15 to 42 high (no tile of the bar's picture, one or two), with
lgWhiteFont and with none.
After the last round, filelist_corners.py's cases (MC1-441).

What the port stands in for (docs/fixes.md): the sound, Cancel and the screens' callbacks are logged stubs on both
sides, _findfirst and _findnext list the folder on the original's side; the Logistics' fields (the mission number
and the screens) are set on both sides.
"""
import ctypes
import os
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_widgets as tw  # noqa: E402
import test_logistics_controls as tc  # noqa: E402
import test_logistics_panes as tp  # noqa: E402
import test_logistics_dialogs as td  # noqa: E402
import filelist_corners as fc  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_widgets import CLASSES, Fail, u  # noqa: E402
from test_logistics_panes import LOBJ_NEW, LOBJ_VTABLE, Round, W, H, info, PANE_NEW, PANE_VTABLE, PANE_INIT0  # noqa: E402

I32 = ctypes.c_int32
S = ctypes.c_char_p
P = ctypes.c_void_p

FSP, GEN, SPL = 47, 48, 49
NAMES = {FSP: 'FileScrollPane', GEN: 'GenericScreen', SPL: 'MCSplashScreen'}
VTABLE = {FSP: 0x0078196c, GEN: 0x00781be0, SPL: 0x00781aac}
SIZE = {FSP: 0x550, GEN: 0x4dc, SPL: 0x4e4}
SPL_CTOR, SPL_INIT, SPL_SHOW_BLOCK = 0x006e4b70, 0x006e4d90, 0x006e61d0
SPLASH_ADDR = 0x008084f0
SPLASH_NAME = 0x008083f0
SPLASH_COUNT = 0x008084f4
# MCSplashScreen::init's "Callback" routines (0xc to 0x29 by number), and the events and toggles
MENU = {0xc: 0x00703950, 0xd: 0x00703a80, 0xe: 0x00703c90, 0xf: 0x00704920, 0x10: 0x00703690, 0x11: 0x00703810,
        0x12: 0x00704a90, 0x13: 0x00704bd0, 0x14: 0x00704dd0, 0x15: 0x007054f0, 0x16: 0x00705590, 0x17: 0x007055a0,
        0x18: 0x00705720, 0x19: 0x00705780, 0x23: 0x00702670, 0x24: 0x007026f0, 0x25: 0x00704eb0, 0x26: 0x00704fb0,
        0x28: 0x00700aa0, 0x29: 0x00701e80}
EVENTS = {100: 0x00705a50, 101: 0x00706090, 102: 0x007060b0, 103: 0x007060f0, 104: 0x00706130}
TOGGLES = {105: 0x00706170, 106: 0x007061d0, 107: 0x00706230}
FSP_INIT, GEN_INIT, GEN_PALETTE = 0x006e1ae0, 0x006e3a10, 0x006e3840
FIT_CTOR, FIT_DTOR, FIT_OPEN, FIT_CLOSE = 0x00649090, 0x006490d0, 0x00649ed0, 0x00649f50
SAVE_PATH, MISSION_PATH, MOVIE_PATH, MEMORY_STATUS, EMPTY_FILE = 0x007aa828, 0x0079433c, 0x007946ac, 0x007ab1e4, 0x0080864c
LG_BLACK, LG_GREY, LG_WHITE = 0x007ab1b8, 0x007ab1bc, 0x007ab1c0
IN_DEMO = 0x00808798
FINDFIRST, FINDNEXT, FINDCLOSE = 0x00761d90, 0x00761e5a, 0x00761f1f
CALLBACKS = [0x00700e50, 0x00701200, 0x00701b10, 0x007021f0, 0x00701570, 0x00702890, 0x00702bd0, 0x00702c20,
             0x00702c50, 0x00702fc0, 0x007034c0, 0x00703650]
CALLS = {
    500: (0x006e2860, 't'), 501: (0x006e2a50, 'ta'), 502: (0x006e33a0, 'a'), 503: (0x006e3510, 'a'),
    504: (0x006e27d0, 'ab', 'r'),
    700: (SPL_SHOW_BLOCK, 'a'),
}
WORDS = ['alpha', 'beta', 'gamma', 'delta', 'omega', 'Zulu', 'zulu', 'first', 'Second', 'x', 'save1', 'Camp', 'camp',
         'test']
SIGNATURES = {
    'probe_ls_setup': ([S, S, S], None),
    'probe_ls_white': ([I32], None),
    'probe_ls_write_master': ([S, I32, ctypes.POINTER(I32), ctypes.POINTER(I32)], None),
    'probe_ls_write_save': ([S, I32, I32, I32, I32], None),
    'probe_ls_write_script': ([S, S], None),
    'probe_ls_generic': ([S], I32),
    'probe_ls_splash': ([S], I32),
    'probe_ls_fill_headers': ([I32, I32, ctypes.c_uint32], None),
    'probe_ls_fill_element': ([I32, I32, ctypes.c_uint32], None),
    'probe_ls_fill_tab': ([I32, I32, ctypes.c_uint32], None),
    'probe_ls_callbacks': ([I32, ctypes.POINTER(I32)], None),
}


class Screens(td.Dialogs):
    def __init__(self):
        super().__init__()
        CLASSES.append((NAMES[GEN], VTABLE[GEN], SIZE[GEN], None))
        gen_cls = len(CLASSES) - 1
        CLASSES.append((NAMES[SPL], VTABLE[SPL], SIZE[SPL], None))
        spl_cls = len(CLASSES) - 1
        o, p = self.o, self.probe
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        self.vtables = {c[1]: k for k, c in enumerate(CLASSES)}
        self.vtables[VTABLE[FSP]] = tp.PANE  # (a scroll pane to the base states)
        tc.MINE = tc.MINE + (gen_cls, spl_cls)
        os.chdir(self.art_dir.name)
        logistics = o.alloc(0x1500)
        o.write(logistics, o.read(o.r32(0x00808634), 0x240) + bytes(0x1500 - 0x240))
        o.u32(0x00808634, logistics)
        for d in ('s', 'm', 'mv'):
            os.makedirs(d, exist_ok=True)
        art = Path(self.art_dir.name)
        made = random.Random(232)
        for name, (pw, ph) in (('splashscroll', (13, 14)), ('splashsupbup', (13, 15)), ('splashsdnbup', (13, 15))):
            td.tga(art / 'logart' / f'{name}.tga', pw, ph, made)
        for name, (pw, ph) in (('g_bg', (200, 150)), ('g_bg2', (120, 90)), ('g_up', (40, 20)), ('g_dn', (40, 20)), ('g_gr', (40, 20)),
                               ('g_ov', (40, 20))):
            td.tga(art / f'{name}.tga', pw, ph, made)
        (art / 'mv' / 'opening.smk').parent.mkdir(exist_ok=True)
        o.write(SAVE_PATH, b's/\0')
        o.write(MISSION_PATH, b'm/\0')
        o.write(MOVIE_PATH, b'mv/\0')
        p.probe_ls_setup(b's/', b'm/', b'mv/')
        o.u32(LG_BLACK, self.fonts_at[0])
        o.u32(LG_GREY, self.fonts_at[0])
        o.u32(LG_WHITE, self.fonts_at[1])
        self.meminfo = o.alloc(0x20)
        o.write(self.meminfo, bytes(0x20))
        o.u32(MEMORY_STATUS, self.meminfo)
        o.u32(self.meminfo + 8, 0x7fffffff)
        for k, addr in enumerate(CALLBACKS):
            o.stub_function(addr, (lambda code: lambda o_: (self.log.append(code), 0)[1])(30 + k if k < 11 else 41), 0)
        for n, addr in MENU.items():
            o.stub_function(addr, (lambda code: lambda o_: (self.log.append(code), 0)[1])(50 + n), 0)
        for code, addr in {**EVENTS}.items():
            o.stub_function(addr, (lambda code: lambda o_: (self.log.extend([code, s32(o_.r32(o_.arg(1)))]), 0)[1])(code), 0)
        for code, addr in TOGGLES.items():
            o.stub_function(addr, (lambda code: lambda o_: (self.log.append(code), 0)[1])(code), 0)
        o.stub_function(tw.ASSERT, lambda o_: o_.arg(0) or self.fail(f'the original asserted: {self.ctext(o_.arg(2))!r}'))
        self.finds = {}
        self.screens_ok = False
        self.gen_kind = {}

        def palette(o_):
            rgb = o_.arg(0)
            data = o_.read(rgb, 0x300)
            self.log.extend([11, sum((k + 1) * b for k, b in enumerate(data)) & 0x7fffffff, s32(o_.arg(1)), s32(o_.arg(2))])
            return 0

        o.stub_function(0x006151c0, palette, 12)
        o.stub_function(0x006b2ac0, lambda o_: (self.log.extend([12, s32(o_.arg(0)), s32(o_.arg(1))]), 0)[1], 8)
        o.stub_function(FINDFIRST, self.findfirst)
        o.stub_function(FINDNEXT, self.findnext)
        o.stub_function(FINDCLOSE, lambda o_: 0)
        self.seen.update(splashes=0, blocks=0, clicks=0, lists=0, short=0, screens=0, files=0, selects=0, shown=0)

    # --- _findfirst and _findnext over the folder, names matched without regard to case ---
    def findfirst(self, o_):
        pattern = self.ctext(o_.arg(0)).replace('\\', '/')
        folder, _, mask = pattern.rpartition('/')
        try:
            entries = sorted(os.listdir(folder or '.'), key=str.lower)
        except OSError:
            entries = []
        if mask.startswith('*'):
            tail = mask[1:].lower()
            names = [n for n in entries if n.lower().endswith(tail)]
        else:
            names = [n for n in entries if n.lower() == mask.lower()]
        if not names:
            return 0xffffffff
        handle = len(self.finds) + 1
        self.finds[handle] = names
        self.fill(o_.arg(1), names.pop(0))
        return handle

    def findnext(self, o_):
        names = self.finds.get(o_.arg(0), [])
        if not names:
            return 0xffffffff
        self.fill(o_.arg(1), names.pop(0))
        return 0

    def ctext(self, addr):
        out = bytearray()
        while True:
            b = self.o.read(addr + len(out), 1)[0]
            if b == 0:
                return out.decode('latin-1')
            out.append(b)

    def fill(self, at, name):
        self.o.write(at, bytes(0x118))
        self.o.write(at + 0x14, name.encode('latin-1') + b'\0')

    # --- the state ---
    def orig_state(self, a):
        c = None
        v = super().orig_state(a)
        o, r32 = self.o, self.o.r32
        if r32(a) == VTABLE[FSP]:
            c = FSP
        elif r32(a) == VTABLE[GEN]:
            c = GEN
        elif r32(a) == VTABLE[SPL]:
            c = SPL
        if c is None:
            return v
        at = lambda off: r32(a + off)  # noqa: E731
        sat = lambda off: s32(r32(a + off))  # noqa: E731
        if c == FSP:
            v += [sat(0x508), sat(0x50c), sat(0x538), sat(0x544), sat(0x54c), self.index(at(0x548)),
                  int(at(0x528) != 0), int(at(0x52c) != 0), int(at(0x530) != 0), int(at(0x534) != 0),
                  int(at(0x528) != 0)]
            v += self.lp_port(at(0x51c)) + self.lp_port(at(0x520))
            for off in (0x510, 0x514, 0x518):
                h = at(off)
                v.append(int(h != 0))
                if h:
                    v += self.lp_port(r32(h + 0x4ac))
                    v += [sat_of(o, h, 0x14), sat_of(o, h, 0x18), sat_of(o, h, 0xc), sat_of(o, h, 0x10)]
            v += self.text_of(at(0x524))
            count, names = sat(0x538), at(0x528)
            for k in range(count if names else 0):
                v += self.text_of(r32(names + 4 * k))
                if sat(0x50c) == 0 and at(0x52c) and at(0x530) and at(0x534):
                    v += [s32(r32(at(0x52c) + 4 * k)), s32(r32(at(0x530) + 4 * k)), s32(r32(at(0x534) + 4 * k))]
        else:
            v += [sat(0x4c0), sat(0x4c4), self.index(at(0x4cc)), self.index(at(0x4d0)), self.index(at(0x4d4)),
                  self.index(at(0x4d8)), int(at(0x4c8) != 0), int(at(0x4bc) != 0), int(at(0x4bc) != 0)]
            if at(0x4c8):
                v += list(o.read(at(0x4c8), 0x300))
            elements = at(0x4bc)
            for k in range(sat(0x4c0) if elements else 0):
                v.append(self.index(r32(elements + 4 * k)))
            if c == SPL:
                count, blocks = sat(0x4dc), at(0x4e0)
                v += [count, int(blocks != 0), int(blocks != 0), s32(r32(SPLASH_COUNT)), int(r32(SPLASH_ADDR) != 0)]
                v += self.lp_port(r32(SPLASH_ADDR))
                v += self.text_of(SPLASH_NAME)
                for k in range(count if blocks else 0):
                    block = r32(blocks + 4 * k)
                    v.append(int(block != 0))
                    if block:
                        v += list(o.read(block, max(sat(0x4c0), 0)))
        return v

    def white(self, on):
        self.o.u32(LG_WHITE, self.fonts_at[1] if on else 0)
        self.probe.probe_ls_white(on)

    # --- making ---
    def make_s(self, kind, x, y, w, h, script=None):
        o = self.o
        if kind == FSP:
            a = o.call(PANE_NEW, stack_args=(SIZE[kind],))
            o.call(tw.OBJ_CTOR, ecx=a)
            o.u32(a, PANE_VTABLE)
            o.call(PANE_INIT0, ecx=a)
            o.u32(a, VTABLE[kind])
            for off, value in ((0x524, 0), (0x528, 0), (0x52c, 0), (0x530, 0), (0x534, 0), (0x538, 0), (0x508, -1),
                               (0x548, 0), (0x510, 0), (0x514, 0), (0x518, 0), (0x50c, 0), (0x54c, 0)):
                o.u32(a + off, u(value))
            o.call(PANE_INIT0, ecx=a)
            o.call(FSP_INIT, ecx=a, stack_args=(u(x), u(y), u(w), u(h)))
            self.vcall(self.objs[0], 'addChild', a)
            o.u32(a + 0x4a0, self.log_event)
            self.made.append(a)
            got = self.probe.probe_lp_make(kind, x, y, w, h, None, 0, 0, 0, 0, 1)
            want = 0
            self.fill_headers(a, len(self.made) - 1, -1, 0x1234 + len(self.made))
        else:
            a = o.call(LOBJ_NEW, stack_args=(SIZE[kind],))
            o.call(tw.OBJ_CTOR, ecx=a)
            o.write(a + 0x4ac, bytes(SIZE[kind] - 0x4ac))
            o.u32(a, VTABLE[kind])
            if kind == SPL:
                o.call(SPL_CTOR, ecx=a)
            fit = o.alloc(0x60)
            o.write(fit, bytes(0x60))
            o.call(FIT_CTOR, ecx=fit)
            want = s32(o.call(FIT_OPEN, ecx=fit, stack_args=(self.cstr(script), 1, 0x32)))
            if want != 0:
                self.fail(f'the original could not open {script}')
            o.call(SPL_INIT if kind == SPL else GEN_INIT, ecx=a, stack_args=(fit,))
            o.call(FIT_CLOSE, ecx=fit)
            o.call(FIT_DTOR, ecx=fit)
            o.u32(a + 0x4a0, self.log_event)
            self.made.append(a)
            got = (self.probe.probe_ls_splash if kind == SPL else self.probe.probe_ls_generic)(script.encode())
            self.last_script = script
            want = len(self.made) - 1
            self.bind_children(a)
            for e in range(s32(o.r32(a + 0x4c0))):
                child = o.r32(o.r32(a + 0x4bc) + 4 * e)
                if o.r32(child) == VTABLE[FSP]:
                    self.fill_headers(child, len(self.made) - 1, e, 0x4321 + len(self.made) + e)
                elif o.r32(child) in (0x007816f0, LOBJ_VTABLE, 0x00781e5c, 0x00781f9c, 0x007820dc):  # a button or picture: its own picture holds what the heap left
                    self.fill_own(child, len(self.made) - 1, e, 0x9876 + len(self.made) + e)
                if o.r32(child) in (0x00781f9c, 0x00781e5c):  # a scrolling text or a game list: its tab's picture
                    self.fill_tab(child, len(self.made) - 1, e, 0x5432 + len(self.made) + e)
        if got != want:
            self.fail(f'make {NAMES[kind]}: the port gave {got}, the original {want}')
        self.walk()
        self.compare(f'make {NAMES[kind]}({x}, {y}, {w}, {h})', heaps=True)
        return len(self.made) - 1

    def fill_headers(self, a, index, element, seed):
        """The three header pictures of the file list at a set to the same generated bytes on both sides."""
        o = self.o
        state = seed
        for off in (0x510, 0x514, 0x518):
            port = o.r32(o.r32(a + off) + 0x4ac)
            if not port or not o.r32(port + 0xc) or not o.r32(o.r32(port + 0xc)):
                continue
            n = s32(o.r32(port + 4)) * s32(o.r32(port + 8))
            data = bytearray()
            for _ in range(n):
                state = (state * 1103515245 + 12345) & 0xffffffff
                data.append((state >> 16) & 0xff)
            o.write(o.r32(o.r32(port + 0xc)), data)
        self.probe.probe_ls_fill_headers(index, element, seed)

    def fill_own(self, child, index, element, seed):
        o = self.o
        port = o.r32(child + 0x4ac)
        if port and o.r32(port + 0xc) and o.r32(o.r32(port + 0xc)):
            state = seed
            data = bytearray()
            for _ in range(s32(o.r32(port + 4)) * s32(o.r32(port + 8))):
                state = (state * 1103515245 + 12345) & 0xffffffff
                data.append((state >> 16) & 0xff)
            o.write(o.r32(o.r32(port + 0xc)), data)
        self.probe.probe_ls_fill_element(index, element, seed)

    def fill_tab(self, child, index, element, seed):
        o = self.o
        tab = o.r32(child + 0x4d8)
        port = o.r32(tab + 0x4ac) if tab else 0
        if port and o.r32(port + 0xc) and o.r32(o.r32(port + 0xc)):
            state = seed
            data = bytearray()
            for _ in range(s32(o.r32(port + 4)) * s32(o.r32(port + 8))):
                state = (state * 1103515245 + 12345) & 0xffffffff
                data.append((state >> 16) & 0xff)
            o.write(o.r32(o.r32(port + 0xc)), data)
        self.probe.probe_ls_fill_tab(index, element, seed)

    def bind_children(self, a):
        """The original's callbacks of a generic screen's buttons: which of the 12 routines, then logging ones."""
        o, r32 = self.o, self.o.r32
        elements, n = r32(a + 0x4bc), s32(r32(a + 0x4c0))
        self.screen_callbacks = []
        for k in range(n):
            e = r32(elements + 4 * k)
            kinds = -1
            if r32(e) == 0x007816f0:  # lButton's vtable
                callback = self.vcall_at(e, 0x144)
                routine = r32(callback + 4)
                kinds = CALLBACKS.index(routine) if routine in CALLBACKS else -1
                for number, addr in MENU.items():
                    if routine == addr:
                        kinds = 100 + number
            self.screen_callbacks.append(kinds)
        got = (I32 * max(n, 1))()
        self.probe.probe_ls_callbacks(len(self.made) - 1, got)
        if list(got)[:n] != self.screen_callbacks:
            self.fail(f'the screen\'s callbacks: port {list(got)[:n]}, original {self.screen_callbacks}')

    # --- calls on both sides ---
    def op(self, op, i, a=0, b=0, c=0, d=0, e=0, text=None, what=''):
        return self.op_s(op, i, a, b, c, d, e, text, what)

    def op_s(self, op, i, a, b, c, d, e, text, what):
        if op not in CALLS and op not in (505, 506, 507, 508, 509, 701, 702, 703, 715):
            return super().op(op, i, a, b, c, d, e, text=text, what=what)
        o = self.o
        obj = self.objs[i] if i >= 0 else 0
        tbuf = ctypes.create_string_buffer((text or b'') + b'\0' + bytes(8), len(text or b'') + 9)
        taddr = o.alloc(len(text or b'') + 9)
        o.write(taddr, (text or b'') + b'\0' + bytes(8))
        want = 0
        if op in CALLS:
            addr, how, *res = CALLS[op]
            args = [{'a': u(a), 'b': u(b), 't': taddr}[ch] for ch in how]
            if op == 501:
                args = [taddr, u(a)]
            r = o.call(addr, ecx=obj, stack_args=args)
            if res == ['r']:
                want = s32(r)
        elif op == 505:
            o.u32(obj + 0x544, u(a))
        elif op == 506:
            self.set_log(a, b, c, d, e)
        elif op == 507:
            self.set_screens(a, b, c, d, e)
        elif op == 703:
            self.vcall(obj, 'init', a, b, c, d, taddr)
        elif op == 715:
            o.u32(obj + 0x474, self.objs[a] if a >= 0 else 0)
        elif op == 702:
            o.call(o.r32(o.r32(obj)), ecx=obj, stack_args=(1,))
        elif op == 701:
            g = o.r32(0x00808634)
            for off, k in ((0x4c0, a), (0x4c8, b)):
                o.u32(g + off, self.objs[k] if k >= 0 else 0)
        elif op == 508:
            want = int(o.call(GEN_PALETTE, ecx=obj, stack_args=(taddr,)) != 0)
        elif op == 509:
            o.u32(IN_DEMO, u(a))
            o.u32(self.meminfo + 8, u(b))
        got = self.probe.probe_wg_op(op, i, a, b, c, d, e, tbuf)
        if got != want:
            self.fail(f'{what}: op {op} on {i}: {got}, the original {want}')
        return want

    def set_log(self, mission, points, planet, solo, loading):
        o = self.o
        g = o.r32(0x00808634)  # globalLogPtr
        o.u32(g + 0xc, u(mission))
        o.u32(0x00808638, u(points))
        o.u32(0x00807fe8, u(planet))
        o.u32(0x0080865c, u(solo))
        o.u32(0x00808660, u(loading))

    def set_screens(self, main, file_a, file_b, file_c, current):
        o = self.o
        g = o.r32(0x00808634)
        for off, k in ((0x4cc, main), (0x4d4, file_a), (0x4d8, file_b), (0x4dc, file_c), (0x4b4, current)):
            o.u32(g + off, self.objs[k] if k >= 0 else 0)


def sat_of(o, base, off):
    v = o.r32(base + off)
    return v - (1 << 32) if v & 0x80000000 else v


def mission_of(t):
    return s32(t.o.r32(t.o.r32(0x00808634) + 0xc))


def savepane(t, a):
    return s32(t.o.r32(a + 0x544)) != 0


def multi(t, a):
    return s32(t.o.r32(a + 0x50c)) != 0


def safe_mission(t, made, r):
    # The original reads a null name when a multiplayer list has a save pane and a mission (docs/fixes.md).
    lists = [t.made[k] for k in made if made[k] == FSP and t.made[k]]
    unsafe = any(multi(t, a) and savepane(t, a) for a in lists)
    return r.choice([-1] if unsafe else [-1, 0, 2])


def words(r, most):
    return ' '.join(r.choice(WORDS) for _ in range(r.randrange(1, most))).encode()


def write_folder(t, r, planet_masters):
    """The saves, the master files and the movie for a round: both sides read the same folder."""
    for d in ('s', 'm', 'mv'):
        for f in os.listdir(d):
            os.remove(os.path.join(d, f))
    names = set()
    for _ in range(r.randrange(0, 30)):
        names.add(r.choice(WORDS) + r.choice(['', '1', '2', '3', '_a', '_b']))
    for name in sorted(names):
        t.probe.probe_ls_write_save(f's/{name}.sav'.encode(), r.randrange(0, 2), r.randrange(0, 8), r.randrange(0, 5000),
                                    r.choice([1, 1, 1, 0]))
    for name in sorted(names)[:r.randrange(0, 4)]:
        Path(f's/{name}.MPK').write_bytes(b'x')
    for name in sorted(names)[:r.randrange(0, 4)]:
        t.probe.probe_ls_write_save(f's/{name}.sol'.encode(), r.randrange(0, 2), r.randrange(0, 8), r.randrange(0, 5000),
                                    r.choice([1, 1, 1, 0]))
    if r.random() < 0.5:
        Path('mv/opening.smk').write_bytes(b'x')
    for fit in ('mechcmdr1', 'xmechcmdr1'):
        ops = (I32 * 8)(*[r.randrange(0, 40) for _ in range(8)])
        ms = (I32 * 8)(*[r.randrange(0, 40) for _ in range(8)])
        t.probe.probe_ls_write_master(f'm/{fit}.fit'.encode(), 8, ops, ms)


def script_for(r, with_list, main=False):
    """The FIT of a generic screen: the background, buttons (each callback, or none), a text box and a file list."""
    lines = ['B|Elements', 'L|NumElements|%d']
    elements = []

    def element(kind, extra):
        # (a list under 40 high: the original writes the thumb past the bar, docs/fixes.md)
        n = len(elements)
        elements.append(1)
        lines.append(f'B|Element{n}')
        lines.append(f'L|ElementType|{kind}')
        x, y = r.randrange(0, 120), r.randrange(0, 100)
        lines.extend([f'L|Left|{x}', f'L|Top|{y}', f'L|Width|{r.randrange(30, 180)}', f'L|Height|{r.randrange(45, 100) if kind == 5 else r.randrange(16, 120)}'])
        lines.extend(extra)

    element(0, ['S|NormalArt|g_bg.tga', f'O|UseBackPalette|{r.randrange(2)}'])
    for _ in range(11 if main else r.randrange(2, 9)):
        art = lambda n: r.choice([n, 'NONE', n])  # noqa: E731
        cb = r.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, None])
        extra = [f'S|NormalArt|{art("g_up.tga")}', f'S|GreyArt|{art("g_gr.tga")}', f'S|PressArt|{art("g_dn.tga")}',
                 f'S|OverArt|{art("g_ov.tga")}', f'L|OverSFX|{r.randrange(-1, 30)}', f'L|PressSFX|{r.randrange(0, 30)}']
        if cb is not None:
            extra.append(f'L|Callback|{cb}')
        element(1, extra)
    if r.random() < 0.6 and not main:
        element(4, ['S|NormalArt|g_up.tga'])
    if with_list:
        element(1, ['S|NormalArt|g_up.tga', 'S|GreyArt|g_gr.tga', 'S|PressArt|g_dn.tga', 'S|OverArt|g_ov.tga',
                    'L|OverSFX|1', 'L|PressSFX|2', f'L|Callback|{r.choice([8, 9])}'])
        if r.random() < 0.6:
            element(1, ['S|NormalArt|g_up.tga', 'S|GreyArt|g_gr.tga', 'S|PressArt|g_dn.tga', 'S|OverArt|g_ov.tga',
                        'L|OverSFX|1', 'L|PressSFX|2', 'L|Callback|10'])
        element(5, ['S|NormalArt|g_up.tga', f'O|SavePane|{r.randrange(2)}'])
    lines[1] = lines[1] % len(elements)
    return '\n'.join(lines)


MENU_CALLBACKS = [0, 1, 2, 3, 4, 5, 6, 7, 11] + sorted(MENU)


def splash_script(r):
    """The FIT of a splash screen: the background, then buttons (every callback), text, a picture, a scrolling text, a game
    list, sliders and a file list, and the blocks that show some of them. (No tool buttons: docs/logistics.md.)"""
    lines = ['B|Elements', 'L|NumElements|%d']
    n = [0]

    def element(kind, extra):
        lines.append(f'B|Element{n[0]}')
        n[0] += 1
        lines.append(f'L|ElementType|{kind}')
        lines.extend([f'L|Left|{r.randrange(0, 120)}', f'L|Top|{r.randrange(0, 100)}', f'L|Width|{r.randrange(30, 180)}',
                      f'L|Height|{r.randrange(45, 100) if kind in (5, 7, 8) else r.randrange(16, 120)}'])
        lines.extend(extra)

    element(0, [f'S|NormalArt|{r.choice(["g_bg.tga", "g_bg.tga", "g_bg2.tga"])}', f'O|UseBackPalette|{r.randrange(2)}'])
    for _ in range(r.randrange(4, 12)):
        pick = r.random()
        art = lambda a: r.choice([a, 'NONE', a])  # noqa: E731
        if pick < 0.55:
            extra = [f'S|NormalArt|{art("g_up.tga")}', f'S|GreyArt|{art("g_gr.tga")}', f'S|PressArt|{art("g_dn.tga")}',
                     f'S|OverArt|{art("g_ov.tga")}', f'L|OverSFX|{r.randrange(-1, 30)}', f'L|PressSFX|{r.randrange(0, 30)}']
            if r.random() < 0.9:
                extra.append(f'L|Callback|{r.choice(MENU_CALLBACKS + [8, 9, 10])}')
            element(1, extra)
        elif pick < 0.65:
            element(4, ['S|NormalArt|g_up.tga'])
        elif pick < 0.75:
            element(6, ['S|NormalArt|g_up.tga'])
        elif pick < 0.83:
            element(7, ['S|NormalArt|g_up.tga', f'O|Scrolling|{r.randrange(2)}'])
        elif pick < 0.9:
            element(8, ['S|NormalArt|g_up.tga'])
        else:
            element(9, ['S|NormalArt|g_up.tga', f'L|MinValue|{r.randrange(0, 20)}', f'L|MaxValue|{r.randrange(20, 200)}',
                        f'L|Callback|{r.choice([0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0])}'])
    if r.random() < 0.3:
        element(5, ['S|NormalArt|g_up.tga', f'O|SavePane|{r.randrange(2)}'])
    count = n[0]
    lines[1] = lines[1] % count
    if r.random() < 0.8:
        blocks = r.randrange(1, 5)
        lines.extend(['B|Blocks', f'L|Block Count|{blocks}'])
        for k in range(blocks):
            lines.append(f'U|Block{k}|' + ','.join(str(r.randrange(0, count) if r.random() < 0.6 else 0) for _ in range(count)))
    return '\n'.join(lines)


def run_round(t, r, rnd, calls):
    rd = Round(t, calls)
    t.tick = r.randrange(1 << 31)
    t.probe.probe_wg_tick(t.tick)
    write_folder(t, r, None)
    made = {}
    mission = r.choice([-1, 0, 1, 5])  # (no list exists yet)
    rd.call(506, -1, mission, r.randrange(0, 4000), r.randrange(0, 2), r.choice([0, 1]), r.choice([0, 1]),
            what=f'round {rnd}: the Logistics')
    for _ in range(r.randrange(1, 3)):
        w, h = r.randrange(80, 220), r.randrange(45, 150)
        k = t.make_s(FSP, r.randrange(0, 100), r.randrange(0, 60), w, h)
        made[k] = FSP
        t.seen['lists'] += 1
        i = t.index(t.made[k])
        rd.call(505, i, r.choice([0, 1] if mission_of(t) <= -1 else [0, 1]), what=f'round {rnd}: the save pane')
        rd.call(500, i, text=b's/', what=f'round {rnd}: the start folder')
    for _ in range(r.randrange(1, 3)):
        script = f'g{rnd}_{len(made)}.fit'
        main = r.random() < 0.35
        listed = not main and r.random() < 0.8
        t.probe.probe_ls_write_script(script.encode(), script_for(r, listed, main).encode())
        k = t.make_s(GEN, 0, 0, 0, 0, script=script)
        made[k] = GEN
        t.gen_kind[k] = 'main' if main else 'list' if listed else 'plain'
        t.seen['screens'] += 1
    for _ in range(r.randrange(1, 3)):
        script = f's{rnd}_{len(made)}.fit'
        t.probe.probe_ls_write_script(script.encode(), splash_script(r).encode())
        k = t.make_s(SPL, 0, 0, 0, 0, script=script)
        made[k] = SPL
        t.gen_kind[k] = 'splash'
        t.seen['splashes'] += 1
    n = tries = 0
    while n < 90 and tries < 3000:
        tries += 1
        alive = [k for k in rd.alive() if k in made]
        if not alive:
            break
        k = r.choice(alive)
        a = t.made[k]
        i = t.index(a)
        if i < 0:
            continue
        kind = made[k]
        c, gx, gy, w, h, _, _ = info(t, a)
        what = f'round {rnd} call {n} ({NAMES[kind]})'
        x = r.random()
        px, py = gx + r.randrange(-4, w + 4), gy + r.randrange(-4, h + 4)
        if kind == FSP and r.random() < 0.7:
            lh = s32(t.o.r32(a + 0x54c)) or 14
            px = gx + r.randrange(0, max(w - 13, 1))
            py = gy + r.randrange(0, lh * max(s32(t.o.r32(a + 0x538)), 1) + 4)
        if kind == FSP:
            if x < 0.05:
                rd.call(1, i, what=f'{what}: draw')
            elif x < 0.09:
                rd.call(59, i, what=f'{what}: display')
            elif x < 0.12:
                rd.call(2, i, r.randrange(-20, W), r.randrange(-20, H), r.choice([0, 0, 1]), what=f'{what}: moveTo')
            elif x < 0.15:
                rd.call(4, i, r.choice([0, 1]), what=f'{what}: ShowGUIWindow')
            elif x < 0.2:
                rd.call(500, i, text=b's/', what=f'{what}: start folder')
            elif x < 0.32:
                rd.call(501, i, r.choice([0, 1]), text=r.choice([b'.mpk', b'.MPK'] if multi(t, a) else [b'.sav', b'.sol', b'.SAV']), what=f'{what}: files')
                t.seen['files'] += 1
            elif x < 0.47:
                count = s32(t.o.r32(a + 0x538))
                rd.call(502, i, r.randrange(-2, count + 2), what=f'{what}: select')
                t.seen['selects'] += 1
            elif x < 0.52:
                rd.call(503, i, r.choice([0, 1] if not (savepane(t, a) and mission_of(t) > -1) else [0]), what=f'{what}: multiplayer')
            elif x < 0.56:
                rd.call(505, i, r.choice([0, 1] if not (multi(t, a) and mission_of(t) > -1) else [0]), what=f'{what}: save pane')
            elif x < 0.6:
                rd.call(504, i, px - gx, py - gy, what=f'{what}: file at')
            elif x < 0.64:
                rd.call(506, -1, safe_mission(t, made, r), r.randrange(0, 4000), r.randrange(0, 2), r.choice([0, 1]),
                        r.choice([0, 1]), what=f'{what}: the Logistics')
            elif x < 0.95:
                typ = r.choice([1, 1, 4, 7, 0x13, 0x1e, 3])
                if typ == 0x1e:
                    rd.call(0, i, typ, px, py, r.choice([1, 2]), r.randrange(-1, 5), what=f'{what}: event {typ:#x}')
                else:
                    rd.call(0, i, typ, px, py, 0, 0, what=f'{what}: event {typ:#x}')
            else:
                t.tick = (t.tick + r.choice([100, 450, 1000])) & 0xffffffff
                t.probe.probe_wg_tick(t.tick)
                rd.call(50, -1, what=f'{what}: timers')
        else:
            kids = [t.index(t.o.r32(t.o.r32(a + 0x4bc) + 4 * q)) for q in range(s32(t.o.r32(a + 0x4c0)))]
            y = r.random()
            if kind == SPL and r.random() < 0.25:
                if r.random() < 0.6:
                    rd.call(700, i, r.randrange(0, max(s32(t.o.r32(a + 0x4dc)), 0) + 2), what=f'{what}: showBlock')
                    t.seen['blocks'] += 1
                else:
                    pool = [t.index(t.made[q]) for q in made if made[q] == SPL and t.made[q]]
                    rd.call(701, -1, r.choice(pool + [-1]), r.choice(pool + [-1]), what=f'{what}: the splash screens')
                continue
            if x < 0.06:
                rd.call(1, i, what=f'{what}: draw')
            elif x < 0.18 and t.screens_ok and t.gen_kind[k] != 'plain':
                rd.call(4, i, r.choice([0, 1, 1]), what=f'{what}: ShowGUIWindow')
                t.seen['shown'] += 1
            elif x < 0.3:
                # The original reads the first file screen's list (+0x4cc) when the current screen is one of the file
                # screens (a null one included): that screen is one with a list.
                gens = [t.index(t.made[q]) for q in made if made[q] == GEN and t.made[q]]
                with_list = [t.index(t.made[q]) for q in made if made[q] == GEN and t.made[q] and t.gen_kind[q] == 'list']
                mains = [t.index(t.made[q]) for q in made if made[q] == GEN and t.made[q] and t.gen_kind[q] == 'main']
                if with_list:
                    pick = lambda pool: r.choice(pool + [-1])  # noqa: E731
                    rd.call(507, -1, r.choice(mains + [-1]), r.choice(with_list), pick(with_list), pick(gens), pick(gens + [i]),
                            what=f'{what}: the screens')
                    t.screens_ok = True
                else:
                    continue
            elif x < 0.38:
                rd.call(506, -1, safe_mission(t, made, r), r.randrange(0, 4000), r.randrange(0, 2), r.choice([0, 1]),
                        r.choice([0, 1]), what=f'{what}: the Logistics')
            elif x < 0.44:
                rd.call(509, -1, r.choice([0, 1]), r.choice([1000, 29999999, 30000000, 64000000]),
                        what=f'{what}: demo and memory')
                if t.screens_ok and t.gen_kind[k] == 'main':
                    rd.call(4, i, 1, what=f'{what}: ShowGUIWindow after the memory')
            elif x < 0.5:
                rd.call(508, i, text=r.choice([b'g_bg.tga', b'g_up.tga', b'logart/splashscroll.tga']), what=f'{what}: palette')
            elif x < 0.6:
                rd.call(490, i, r.choice([0x1b, 0x1b, 0xd, r.randrange(256)]), what=f'{what}: key')
            elif x < 0.9 and [q for q in kids if q >= 0]:
                kid = r.choice([q for q in kids if q >= 0])
                kc, kx, ky, kw, kh, _, _ = info(t, t.objs[kid])
                if kind == SPL and t.o.r32(t.objs[kid]) == VTABLE[FSP]:
                    continue  # (a click on a row runs the file screens' actions: built, not driven)
                if t.o.r32(t.objs[kid]) == VTABLE[FSP]:
                    lh = s32(t.o.r32(t.objs[kid] + 0x54c)) or 14
                    typ = r.choice([1, 1, 0x10, 0x10, 4, 7, 0x13])
                    sel = s32(t.o.r32(t.objs[kid] + 0x508))
                    cnt = s32(t.o.r32(t.objs[kid] + 0x538))
                    if typ == 0x10 and sel < 0 and cnt > 0:
                        rd.call(502, kid, r.randrange(0, cnt), what=f'{what}: list select')
                        sel = s32(t.o.r32(t.objs[kid] + 0x508))
                    if typ == 0x10 and sel >= 0:
                        # (a click on the selected row: the file's action button)
                        off = int(struct.unpack('<f', struct.pack('<I', t.o.r32(t.objs[kid] + 0x504)))[0] * 2)
                        rd.call(0, kid, typ, kx + 3, ky + lh * sel + 2 - off, 0, 0, what=f'{what}: list click on the selection')
                        t.seen['clicks'] += 1
                    else:
                        rd.call(0, kid, typ, kx + r.randrange(0, max(kw - 13, 1)),
                                ky + r.randrange(0, lh * max(s32(t.o.r32(t.objs[kid] + 0x538)), 1) + 3), 0, 0,
                                what=f'{what}: list event {typ:#x}')
                else:
                    typ = r.choice([1, 1, 4, 7, 0x10])
                    rd.call(0, kid, typ, kx + r.randrange(-2, kw + 2), ky + r.randrange(-2, kh + 2), 0, 0,
                            what=f'{what}: element event {typ:#x}')
            else:
                continue
        n += 1
    t.screens_ok = False
    while rd.alive():
        k = rd.alive()[0]
        rd.call(702 if made.get(k) == SPL else 99, t.index(t.made[k]), what=f'round {rnd}: delete made {k}')
    if rnd < 4:
        # File lists too short for a tile of the bar's picture (14 high), at one tile and at two, with the row's font
        # and with none (the row's height is then left as the heap gave it: 0 here).
        for h in (15, 27, 28, 41, 42):
            for font in (1, 0):
                t.white(font)
                k = t.make_s(FSP, 5, 5, 60, h)
                t.white(1)
                t.seen['short'] += 1
                rd.call(99, t.index(t.made[k]), what=f'round {rnd}: delete the list {h} high, font {font}')
    t.compare(f'round {rnd}: the end', heaps=True)
    return rd.n


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 20
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 232)
    t = Screens()
    calls = 0
    try:
        for rnd in range(rounds):
            calls = run_round(t, r, rnd, calls)
        corners = fc.Corners(t, write_folder)
        corners.run(Round(t, calls))
        calls += corners.n
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the logistics file list and generic screen, {calls} calls in {rounds} rounds ({s["lists"]} lists, {s["short"]} short, '
                 f'{s["screens"]} screens, {s["splashes"]} splash screens, {s["blocks"]} showBlock calls, {s["files"]} file scans, {s["selects"]} selections, {s["shown"]} shows, {s["clicks"]} clicks on a selection, '
                 f'{s["deleted"]} objects deleted by a call, {s["lpixels"]} logistics pixel compares, {s["heaps"]} heap '
                 f'compares; corners: {", ".join(f"{s[c]} {c}" for c in fc.CASES)}), against the original')


if __name__ == '__main__':
    main()
