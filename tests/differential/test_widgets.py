"""The interface's widgets against the original x86 (docs/gui.md): the buttons (aButton, aCloseButton, aToolButton,
aSpinnerButton, aTitleButton, aSpinner), the scroll bar, the title window and its bar, the menu, the tool bar and the
window bar.

    .venv/bin/python tests/differential/test_widgets.py [rounds] [seed]

Both sides run on real heaps at the same addresses (heaps.py): guiHeap, which every object, port, picture, callback
and timer comes from, and systemHeap, which art.pak's reads take from; art.pak (the buttons' and bars' pictures) is
read for real on both sides, the original's through winfiles.py's Win32 file calls. The fonts (blkfnt.fnt and
white.fnt) sit outside the heaps; the application and its timer manager are real.

Each of `rounds` (default 30) rounds makes a few widgets of random kinds, places and sizes on a 320 by 200 screen
(and loose buttons for the bars), then makes 120 random calls: events (the mouse's down, up and moves, drags held
across several, timers, paints, the scroll bar's and the windows' messages), draws, moves and resizes, and each
class's own calls (pictures, disabled and framed, the scroll range and position, titles and the title bar's buttons,
a menu's items, callbacks, messages, letters and data, the bars' buttons, sizes and rows), the timers' callback on
a clock moved on. After each call: its result; every object found from the screen (its class, aObject's fields, its
routines, ports, children, and its class's fields: pictures, callbacks, titles, items, buttons), the object with the
mouse, the application's callbacks, the timers and the routines' calls (a log on the screen and some widgets, and on
menu items); every port's pixels and the screen's; every 8 calls and at the end both heaps (their fields, and their
memory outside the blocks in use, whose contents are the objects: the port's live beside them). Last every widget
destroyed and deleted, and the heaps compared again.

What a block starts with is made the same on both sides: the original's objects are cleared at aObject's
constructor (the port's start from calloc; fields no init sets, such as the drag's start or a menu's shown flag,
would otherwise hold what the heap held), and a structure's block the original frees (an object, port, window, pane,
callback, timer) takes the port's bytes there (the port's structures live beside their blocks, docs/heaps.md, which
keep what they held), so a new picture's pixels start equal.

Left out: what crashes the original, guarded in the port (FIX (A), checked by gui_widget_guards in mcgtests): a
negative menu or bar index, a scroll bar 18 high dragged, 0 buttons to a row, a title bar with no window, a
separator's callback or message (it has none: both write through null), a button let go with no parent (its release
reads the parent's place), a title past 127 characters (the original's runs over the bar's buttons). Also a message
0xd (close) to anything but a whole widget (it destroys the part while its owner still holds it), a message to an
object already deleted, and the swoopy button's camera (no window here has one). docs/fixes.md.
"""
import atexit
import ctypes
import random
import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import SIGNATURES as FF_SIGNATURES  # noqa: E402
from heaps import FREE, SYSTEM_HEAP, Heaps, s32  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EAX  # noqa: E402
from original import ROOT, STUBS, finish  # noqa: E402
from winfiles import IMPORTS, Files, fst_entries  # noqa: E402

I32, U32, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_char_p
PI32 = ctypes.POINTER(I32)

W, H = 320, 200
GUI_HEAP_SIZE, SYSTEM_HEAP_SIZE = 0x400000, 0x200000
# Globals.
GUI_HEAP, SCREEN_PORT, SCREEN_WINDOW, APPLICATION = 0x007aae78, 0x007aa7d0, 0x007ab154, 0x007aae80
BLACK_FONT, WHITE_FONT, ART_FILE, MOUSE_THREAD = 0x007ab170, 0x007ab178, 0x007ab20c, 0x007bbbc0
# Functions.
OBJ_NEW, OBJ_CTOR, PORT_NEW, PORT_CTOR, PORT_INIT = 0x0060e4e0, 0x0060e440, 0x0060c400, 0x0060c440, 0x0060c470
TM_NEW, TM_CTOR, TM_INIT, TIMER_CALLBACK = 0x00615b40, 0x00615af0, 0x00615b80, 0x006158f0
FILE_NEW, PAK_CTOR, PAK_OPEN = 0x006453a0, 0x0064d110, 0x0064d170
RELEASE, ASSERT, FATAL = 0x006149e0, 0x00644250, 0x00644180
APP_VTABLE, OBJ_VTABLE = 0x0077af08, 0x0077add4
# Where the original takes a structure from guiHeap (the port's live beside their blocks, docs/heaps.md): the
# instructions after the heap's malloc calls in aPort's new, aPort::init's WINDOW and PANE, aObject's new,
# aCallback's new, aTimerManager's new and AddTimer's timer.
STRUCT_SITES = [0x0060c412, 0x0060c4c0, 0x0060c536, 0x0060e4f2, 0x0061578a, 0x00615b52, 0x00615cd6]
SPINNER_INIT, SPINNER_DESTROY = 0x0060a550, 0x0060a910
# Imports.
IS_BAD_READ_PTR, GET_TICK_COUNT, GET_MESSAGE_POS, MAP_WINDOW_POINTS = 0x0077a090, 0x0077a09c, 0x0077a28c, 0x0077a210
SET_CAPTURE, RELEASE_CAPTURE, CLIENT_TO_SCREEN, SET_CURSOR_POS = 0x0077a284, 0x0077a288, 0x0077a204, 0x0077a268
PT_IN_RECT, GET_CURSOR_POS = 0x0077a2ac, 0x0077a214

# The classes (probe_wg_make's kinds, wgClass's ids): name, vtable, size, constructor (None: aObject's and then the
# vtable written, as the original's `new` does inline).
CLASSES = [('aObject', OBJ_VTABLE, 0x4ac, None), ('aButton', 0x0077b1b8, 0x4c8, None),
           ('aCloseButton', 0x0077b7f0, 0x4c8, None), ('aToolButton', 0x0077a8d8, 0x4d8, None),
           ('aSpinnerButton', 0x0077a3e4, 0x4d8, None), ('aSpinner', None, 0x4b4, None),
           ('aScrollButton', 0x0077aca0, 0x4b0, None), ('aScrollArea', 0x0077ab6c, 0x4b0, None),
           ('aScrollBar', 0x0077aa38, 0x4c4, 0x0060d100), ('aTitleButton', 0x0077b6a8, 0x4c8, None),
           ('aTitleBar', 0x0077b574, 0x540, 0x00619380), ('aTitleWindow', 0x0077b440, 0x4c0, 0x00618d60),
           ('aMenu', 0x0077b938, 0x5b0, 0x00619fb0), ('aToolBar', 0x0077ba78, 0x538, 0x0061ab20),
           ('aWindowBar', 0x0077bbac, 0x524, 0x0061af00)]
BUTTONS, TOOL_BUTTONS, TITLE_WINDOWS = {1, 2, 3, 4, 9}, {3, 4}, {11, 13}
# The routines' ids (wgRoutine): the paint and event routines the widgets set; 13 is the log's.
ROUTINES = [0x0060cda0, 0x0060ce80, 0x0060cfc0, 0x006188c0, 0x00618980, 0x00618a10, 0x00618a90, 0x00618b10,
            0x00618b80, 0x00618bb0, 0x00618c40, 0x00618cc0]
# The vtable slots called.
SLOT = {'init': 0x04, 'destroy': 0x08, 'moveTo': 0x1c, 'resize': 0x20, 'addChild': 0x28, 'globalX': 0x38,
        'globalY': 0x3c, 'draw': 0x40, 'handleEvent': 0x54, 'ShowGUIWindow': 0xfc, 'callback': 0x140,
        'rightCallback': 0x144, 'getUpPicture': 0x134, 'getDownPicture': 0x138, 'getGrayPicture': 0x13c}
# Each class's own calls (probe_wg_op's numbers): the original's address, and how its arguments go (a..e, the text,
# an object by index); 'r' when its result is compared (an index for a pointer: 'o').
CALLS = {
    5: (0x00609b50, 'a'), 6: (0x00609cb0, 'a'), 7: (0x00609c00, 'a'),
    10: (0x0060d7b0, 'a'), 11: (0x0060d7f0, 'a'), 12: (0x0060d820, ''),
    13: (0x006197f0, 't'), 14: (0x00619de0, 'a'), 15: (0x00619e30, 'a'), 16: (0x00619e50, 'a'),
    17: (0x00619e90, 'a'), 18: (0x00619f20, 'a', 'r'), 19: (0x006197a0, ''), 20: (0x00619360, 't'),
    21: (0x0061a660, 't', 'r'), 22: (0x0061a730, 't', 'r'), 23: (0x0061a780, 'a', 'r'), 24: (0x0061a860, '', 'r'),
    25: (0x0061a8c0, 'aL'), 26: (0x0061a8f0, 'aOc'), 27: (0x0061a920, 'at', 'r'), 28: (0x0061a9a0, ''),
    29: (0x0061aa80, 'ab'), 30: (0x0061aaa0, 'a', 'r'), 31: (0x0061aad0, 'ab'), 32: (0x0061ab00, 'a', 'c'),
    33: (0x0061a580, ''),
    34: (0x0061ac70, 'A', 'r'), 35: (0x0061acc0, 'a', 'r'), 36: (0x0061ad50, 'a', 'o'), 37: (0x0061ad70, 'a', 'r'),
    38: (0x0061ada0, 'a'), 39: (0x0061adc0, 'a'), 40: (0x0061ade0, ''), 41: (0x0061aee0, 'ab'),
    42: (0x0061b040, 'Ab', 'r'), 43: (0x0061b0b0, 'A', 'r'), 44: (0x0061b100, 'a', 'r'), 45: (0x0061b190, 'a', 'o'),
    46: (0x0061b1b0, 'a'), 47: (0x0061b1d0, 'a'), 48: (0x0061b1f0, ''), 49: (0x0061b2f0, 'ab'),
    55: (0x00609960, 't'), 56: (0x00609ac0, 't'), 57: (0x00609a10, 't'),
}
OBJ_DISPLAY, OBJ_SET_PAINT = 0x0060f790, 0x0060e990  # their vtable slots looked up in aObject's
# The pictures in art.pak the widgets use (and so are GIFs).
ART = [0x0c, 0x0d, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x25, 0x26, 0x27, 0x28, 0x29]
# Messages a callback or a menu item may post (nothing that closes or frees).
MESSAGES = [0x15, 0x16, 0x1a, 0x1b, 0x65, 0x66, 0x67, 0x68, 0x6c, 0x400]

SIGNATURES = {
    'probe_wg_setup': ([P, P, P, S, I32, S, I32, I32, I32, I32], None),
    'probe_wg_tick': ([U32], None),
    'probe_wg_make': ([I32, I32, I32, I32, I32, S, I32, I32], I32),
    'probe_wg_forget': ([I32], None),
    'probe_wg_walk': ([], I32),
    'probe_wg_made': ([I32], I32),
    'probe_wg_state': ([I32, PI32], I32),
    'probe_wg_pixels': ([I32, ctypes.c_void_p], I32),
    'probe_wg_app': ([PI32, I32], I32),
    'probe_wg_op': ([I32, I32, I32, I32, I32, I32, I32, ctypes.c_void_p], I32),
    'probe_set_heaps': ([P, P], None),
    'probe_pak_new': ([], P),
    'probe_pak_open': ([P, S, I32], I32),
}


class Fail(Exception):
    pass


def u(v):
    return v & 0xffffffff


class Widgets(Heaps):
    def __init__(self):
        super().__init__()
        p, o = self.probe, self.o
        for name, (args, res) in {**SIGNATURES, **FF_SIGNATURES}.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        self.tick = 0
        self.seen = dict(events=0, pixels=0, heaps=0, logged=0, timers=0, grabs=0, pictures=0)
        # The Win32 file calls (not winfiles' allocators: the heaps here are real).
        files = Files(o)
        for name, fn in (('CreateFileA', files.create), ('GetFileSize', files.size), ('SetFilePointer', files.seek),
                         ('ReadFile', files.read), ('CloseHandle', files.close),
                         ('GetFileAttributesA', files.attributes)):
            slot, pops = IMPORTS[name]
            o.stub_import(slot, fn, pops)
        o.stub_function(ASSERT, lambda o_: o_.arg(0) or self.fail(f'the original asserted ({o_.arg(1):#x})'))
        o.stub_function(FATAL, lambda o_: self.fail(f'the original called Fatal({o_.arg(0):#x})'))
        o.stub_import(IS_BAD_READ_PTR, lambda o_: 0, 8)
        o.stub_import(GET_TICK_COUNT, lambda o_: self.tick, 0)
        o.stub_import(GET_MESSAGE_POS, lambda o_: 0, 0)
        o.stub_import(MAP_WINDOW_POINTS, lambda o_: 0, 16)
        o.stub_import(SET_CAPTURE, lambda o_: 0, 4)
        o.stub_import(RELEASE_CAPTURE, lambda o_: 1, 0)
        o.stub_import(CLIENT_TO_SCREEN, lambda o_: 1, 8)
        o.stub_import(SET_CURSOR_POS, lambda o_: 1, 8)
        o.stub_import(PT_IN_RECT, self.pt_in_rect, 12)
        o.stub_import(GET_CURSOR_POS, lambda o_: self.fail('the original asked for the cursor (an object with it '
                                                           'destroyed: never set here)'), 4)
        o.u32(MOUSE_THREAD, 0)
        # The routines the test gives: the event log (cdecl: object, event) and two menu callbacks.
        self.log = []
        self.sent = None
        self.log_event = self.routine(self.on_event)
        self.log_cb = [self.routine(lambda o_: self.log.extend([2, 0])),
                       self.routine(lambda o_: self.log.extend([2, 1]))]
        # aSpinner has no vtable in the exe (nothing makes one): aObject's, with its init and destroy.
        vt = o.alloc(0x200)
        o.write(vt, o.read(OBJ_VTABLE, 0x200))
        o.u32(vt + 4, SPINNER_INIT)
        o.u32(vt + 8, SPINNER_DESTROY)
        CLASSES[5] = ('aSpinner', vt, 0x4b4, None)
        self.vtables = {c[1]: k for k, c in enumerate(CLASSES)}
        slots = struct.unpack('<128I', o.read(OBJ_VTABLE, 0x200))
        SLOT['display'], SLOT['setPaintRoutine'] = 4 * slots.index(OBJ_DISPLAY), 4 * slots.index(OBJ_SET_PAINT)
        # The heaps, at the same addresses on both sides.
        self.sys = self.new_heap()
        a, b, _ = self.init(self.sys, SYSTEM_HEAP_SIZE, 'SystemHeap')
        self.gui = self.new_heap()
        c, d, _ = self.init(self.gui, GUI_HEAP_SIZE, 'GuiHeap')
        if (a, c) != (b, d):
            raise SystemExit(f'FAIL: the heaps\' init: original {a}, {c}, port {b}, {d}')
        o.u32(SYSTEM_HEAP, self.sys[0])
        o.u32(GUI_HEAP, self.gui[0])
        o.uc.hook_add(UC_HOOK_CODE, self.on_ctor, begin=OBJ_CTOR, end=OBJ_CTOR)
        o.uc.hook_add(UC_HOOK_CODE, self.on_free, begin=FREE, end=FREE)
        self.structs = set()
        for site in STRUCT_SITES:
            o.uc.hook_add(UC_HOOK_CODE, self.on_struct, begin=site, end=site)
        p.probe_set_heaps(self.sys[1], None)
        # art.pak, then the rest as probe_wg_setup makes it.
        art = str(next(f for f in (ROOT / 'game' / 'install' / 'data' / 'art').iterdir() if f.name.upper() == 'ART.PAK'))
        pak = o.call(FILE_NEW, stack_args=(0x6c,))
        o.call(PAK_CTOR, ecx=pak)
        a = s32(o.call(PAK_OPEN, ecx=pak, stack_args=(self.cstr(art), 1, 50)))
        port_pak = p.probe_pak_new()
        b = p.probe_pak_open(port_pak, art.encode(), 1)
        if a != b or a != 0:
            raise SystemExit(f'FAIL: open art.pak: original {a}, port {b}')
        # Pictures by file name: a few TGAs (aPort::init(name): an 18-byte header with the width at 0xc and the
        # height at 0xe, the 256-color palette, then the pixels as they are).
        self.pic_dir = tempfile.TemporaryDirectory(prefix='mcg-widgets-')
        made = random.Random(64)
        self.pics = []
        for k, (pw, ph) in enumerate(((16, 8), (24, 24), (5, 40), (60, 12))):
            head = bytearray(18)
            head[1], head[2], head[16] = 1, 1, 8
            struct.pack_into('<HHBhhhh', head, 3, 0, 256, 24, 0, 0, pw, ph)
            path = Path(self.pic_dir.name) / f'pic{k}.tga'
            path.write_bytes(bytes(head) + bytes(made.randrange(256) for _ in range(768 + pw * ph)))
            self.pics.append(str(path).encode())
        o.u32(ART_FILE, pak)
        fonts = self.fonts()
        self.fonts_at = []
        for data in fonts:
            f, d = o.alloc(0x104), o.alloc(len(data) + 0x10000)
            o.write(d, data)
            o.u32(f, d)
            o.write(f + 4, bytes(range(256)))
            self.fonts_at.append(f)
        o.u32(BLACK_FONT, self.fonts_at[0])
        o.u32(WHITE_FONT, self.fonts_at[1])
        self.app = app = o.alloc(0xb0c)
        o.u32(app, APP_VTABLE)
        o.u32(app + 0x8fc, W)
        o.u32(app + 0x900, H)
        o.u32(APPLICATION, app)
        m = o.call(TM_NEW, stack_args=(0x4b8,))
        o.call(TM_CTOR, ecx=m)
        o.u32(app + 0xae4, m)
        o.call(TM_INIT, ecx=m)
        port = o.call(PORT_NEW, stack_args=(0x14,))
        o.call(PORT_CTOR, ecx=port)
        o.u32(SCREEN_PORT, port)
        o.call(PORT_INIT, ecx=port, stack_args=(W, H))
        self.screen_buffer = o.alloc(W * H)
        o.write(self.screen_buffer, bytes([0x55]) * (W * H))
        o.u32(o.r32(port + 0xc), self.screen_buffer)
        screen = o.call(OBJ_NEW, stack_args=(0x4ac,))
        o.call(OBJ_CTOR, ecx=screen)
        self.vcall(screen, 'init', 0, 0, W, H, 0)
        o.u32(screen + 0x4a0, self.log_event)
        o.u32(SCREEN_WINDOW, screen)
        p.probe_wg_setup(self.gui[1], self.sys[1], port_pak, fonts[0], len(fonts[0]), fonts[1], len(fonts[1]), W, H,
                         0x55)
        atexit.register(p.probe_wg_unhook)
        self.objs = [screen]
        self.made = []      # the original's objects made (0: let go)
        self.walk()
        self.compare('setup')

    def fail(self, what):
        raise Fail(what)

    def routine(self, fn):
        """An address the original can call (cdecl): runs fn."""
        addr = STUBS + 16 * len(self.o.stubs)
        self.o.stubs[addr] = (fn, 0)
        return addr

    def block(self, ptr):
        """The heap pair a block in use is in, and its contents' size (or None)."""
        r32 = self.o.r32
        for pair in (self.gui, self.sys):
            base, size = r32(pair[0] + 4), r32(pair[0] + 0xc)
            if base + 8 <= ptr < base + size and r32(ptr - 8) & 1:
                return pair, (r32(ptr - 8) & ~1) - 8
        return None, 0

    def on_ctor(self, uc, addr, size, ud):
        """aObject's constructor: the original's block cleared first, as the port's object (calloc) starts."""
        pair, n = self.block(self.o.ecx)
        if pair:
            self.o.write(self.o.ecx, bytes(n))

    def on_struct(self, uc, addr, size, ud):
        self.structs.add(uc.reg_read(UC_X86_REG_EAX))

    def on_free(self, uc, addr, size, ud):
        """A structure's block freed: the original's given the port's bytes there (the port never writes its
        block, its structure lives beside), so what a later block starts with is the same on both sides."""
        o = self.o
        ptr = o.arg(0)
        if ptr not in self.structs:
            return
        self.structs.discard(ptr)
        pair, n = self.block(ptr)
        if pair and o.ecx == pair[0]:
            base = o.r32(pair[0] + 4)
            o.write(ptr, ctypes.string_at(self.probe.probe_heap_memory(pair[1]) + (ptr - base), n))

    @staticmethod
    def pt_in_rect(o):
        left, top, right, bottom = struct.unpack('<iiii', o.read(o.arg(0), 16))
        x, y = s32(o.arg(1)), s32(o.arg(2))
        return int(left <= x < right and top <= y < bottom)

    def on_event(self, o):
        e = o.read(o.arg(1), 0x28)
        typ, x, y, wparam, lparam = struct.unpack_from('<i', e, 0)[0], *struct.unpack_from('<iiIi', e, 0x14)
        sent = o.arg(1) == self.sent  # a posted message's wParam and lParam are the stack's (aEvent::clear)
        self.log.extend([1, self.index(o.arg(0)), typ, s32(wparam) if sent else -7, lparam if sent else -7, x, y])
        return 0

    def fonts(self):
        """blkfnt.fnt and white.fnt from MISC.FST (as aSystem::start loads them)."""
        p = self.probe
        path = next(f for f in (ROOT / 'game' / 'install').glob('*.[fF][sS][tT]') if f.name.upper() == 'MISC.FST')
        buf = ctypes.create_string_buffer(1 << 20)
        ff = p.probe_ff_new()
        if p.probe_ff_open(ff, str(path).encode()) != 0:
            raise SystemExit('FAIL: open MISC.FST')
        found = {}
        for _, _, size, name in fst_entries(path):
            short = name.split('\\')[-1].lower()
            if short in ('blkfnt.fnt', 'white.fnt'):
                i = p.probe_ff_openfast(ff, name.encode('latin-1'))
                n = p.probe_ff_read(ff, i, buf, size)
                p.probe_ff_closefast(ff, i)
                found[short] = buf.raw[:n]
        p.probe_ff_close(ff)
        return [found['blkfnt.fnt'], found['white.fnt']]

    # --- the original's side ---
    def vcall(self, obj, slot, *args):
        o = self.o
        return o.call(o.r32(o.r32(obj) + SLOT[slot]), ecx=obj, stack_args=[u(a) for a in args])

    def cls(self, a):
        return self.vtables.get(self.o.r32(a), 99)

    def index(self, a):
        if a == 0:
            return -1
        return self.objs.index(a) if a in self.objs else -2

    def pointers(self, a):
        o, r32 = self.o, self.o.r32
        for k in range(min(max(s32(r32(a + 0x470)), 0), 255)):
            self.find(r32(a + 0x74 + 4 * k))
        c = self.cls(a)
        offs = []
        if c == 5:
            offs = [0x4ac, 0x4b0]
        elif c == 8:
            offs = [0x4b0, 0x4b4, 0x4b8, 0x4bc, 0x4c0]
        elif c == 10:
            offs = [0x530, 0x534, 0x538, 0x53c]
        elif c in TITLE_WINDOWS:
            offs = [0x4ac, 0x4b0, 0x4b4, 0x4b8, 0x4bc]
            if c == 13:
                offs += [0x4c8 + 4 * k for k in range(min(max(s32(r32(a + 0x4c0)), 0), 25))]
        elif c == 14:
            offs = [0x4b4 + 4 * k for k in range(min(max(s32(r32(a + 0x4ac)), 0), 25))]
        for off in offs:
            self.find(o.r32(a + off))

    def find(self, a):
        if a == 0 or a in self.objs:
            return
        self.objs.append(a)
        self.pointers(a)

    def walk(self):
        self.objs = self.objs[:1]
        self.pointers(self.objs[0])
        for a in self.made:
            self.find(a)
        n = self.probe.probe_wg_walk()
        if n != len(self.objs):
            self.fail(f'{n} objects found in the port, {len(self.objs)} in the original')
        for k, a in enumerate(self.made):
            got = self.probe.probe_wg_made(k)
            if got != self.index(a):
                self.fail(f'made object {k}: index {got} in the port, {self.index(a)} in the original')

    def port_of(self, port):
        o = self.o
        return [-9, -9] if port == 0 else [s32(o.r32(port + 4)), s32(o.r32(port + 8))]

    def callback(self, cb):
        o = self.o
        if cb == 0:
            return [-9, -9, -9]
        return [s32(o.r32(cb + 8)), self.index(o.r32(cb + 0xc)), self.exec_id(o.r32(cb + 4))]

    def exec_id(self, f):
        if f == 0:
            return 0
        if f in self.log_cb:
            return 1 + self.log_cb.index(f)
        return 3 if f == TIMER_CALLBACK else 99

    def routine_id(self, f):
        if f == 0:
            return 0
        if f == self.log_event:
            return 13
        return ROUTINES.index(f) + 1 if f in ROUTINES else 99

    def font_id(self, f):
        return -1 if f == 0 else self.fonts_at.index(f) if f in self.fonts_at else -2

    def orig_state(self, a):
        o = self.o
        r32 = lambda off: s32(o.r32(a + off))  # noqa: E731
        c = self.cls(a)
        v = [c, r32(4)]
        f = o.r32(a + 8)
        v += [1, *struct.unpack('<iiii', o.read(f + 4, 16))] if f else [0, 0, 0, 0, 0]
        v += [r32(off) for off in (0x0c, 0x10, 0x14, 0x18, 0x1c, 0x50, 0x54, 0x5c, 0x60, 0x70, 0x470)]
        v += [self.index(o.r32(a + 0x474))]
        v += [r32(off) for off in (0x484, 0x488, 0x48c, 0x490, 0x494)] + [int(o.r32(a + 0x478) != 0)]
        v += [self.routine_id(o.r32(a + 0x49c)), self.routine_id(o.r32(a + 0x4a0))]
        v += self.port_of(o.r32(a + 0x498))
        if o.r32(a + 0x478):
            v += self.port_of(o.r32(a + 0x478))
        v += [self.index(o.r32(a + 0x74 + 4 * k)) for k in range(min(max(r32(0x470), 0), 255))]
        if c in BUTTONS:
            v += self.port_of(o.r32(a + 0x4ac)) + self.port_of(o.r32(a + 0x4b0)) + self.port_of(o.r32(a + 0x4b4))
            v += self.callback(o.r32(a + 0x4b8)) + self.callback(o.r32(a + 0x4bc)) + [r32(0x4c0), r32(0x4c4)]
            if c in TOOL_BUTTONS:
                v.append(r32(0x4c8))
        if c == 5:
            v += [self.index(o.r32(a + 0x4ac)), self.index(o.r32(a + 0x4b0))]
        if c in (6, 7):
            v.append(o.read(a + 0x4ac, 1)[0])
        if c == 8:
            v += list(struct.unpack('<hh', o.read(a + 0x4ac, 4)))
            v += [self.index(o.r32(a + off)) for off in (0x4b0, 0x4b4, 0x4b8, 0x4bc, 0x4c0)]
        if c == 10:
            v += [self.font_id(o.r32(a + 0x4ac))] + [self.index(o.r32(a + off)) for off in (0x530, 0x534, 0x538, 0x53c)]
            title = o.read(a + 0x4b0, 0x80)
            v += list(title[:title.index(0)] if 0 in title else title)
        if c in TITLE_WINDOWS:
            v += [self.index(o.r32(a + off)) for off in (0x4ac, 0x4b0, 0x4b4, 0x4b8, 0x4bc)]
        if c == 12:
            v += [r32(0x4ac), r32(0x4b0), r32(0x4b4), r32(0x4d8), self.font_id(o.r32(a + 0x540)), r32(0x544),
                  r32(0x5ac)]
            letters = o.read(a + 0x4bc, 25)
            for k in range(25):
                v += [letters[k], r32(0x4dc + 4 * k)] + self.callback(o.r32(a + 0x548 + 4 * k))
            items = o.r32(a + 0x4b8)
            v += list(o.read(items, 1000)) if items else [-1] * 1000
        if c in (13, 14):
            base = 0x4c0 if c == 13 else 0x4ac
            v += [r32(base), struct.unpack('<h', o.read(a + base + 4, 2))[0]]
            v += [r32(base + 0x6c), r32(base + 0x70), r32(base + 0x74)]
            v += [self.index(o.r32(a + base + 8 + 4 * k)) for k in range(25)]
        return v

    def orig_app(self):
        o, app = self.o, self.app
        n = s32(o.r32(app + 0x910))
        v = [self.index(o.r32(app + 0xaa0)), n]
        v += [self.exec_id(o.r32(o.r32(app + 0x914 + 4 * k) + 4)) if o.r32(app + 0x914 + 4 * k) else -1
              for k in range(n)]
        m = o.r32(app + 0xae4)
        count = s32(o.r32(m))
        v.append(count)
        for k in range(min(count, 99)):
            t = o.r32(m + 8 + 4 * k)
            interval, last, obj, tid, typ, param, flag = struct.unpack('<IIIh2xiii', o.read(t, 0x1c))
            v += [self.index(obj), tid, s32(interval), s32(last), typ, param, flag]
        v.append(len(self.log))
        v += self.log
        self.log = []
        return v

    # --- comparing ---
    def compare(self, what, heaps=False, pixels=True):
        p = self.probe
        buf = (I32 * 8192)()
        for i, a in enumerate(self.objs):
            want = self.orig_state(a)
            n = p.probe_wg_state(i, buf)
            got = list(buf[:n])
            if got != want:
                at = next((k for k in range(min(len(got), len(want))) if got[k] != want[k]), min(len(got), len(want)))
                self.fail(f'{what}: object {i} ({CLASSES[want[0]][0] if want[0] < len(CLASSES) else want[0]}) '
                          f'differs at {at}: port {got[max(at - 4, 0):at + 8]}, original {want[max(at - 4, 0):at + 8]}')
        n = p.probe_wg_app(buf, 8192)
        got, want = list(buf[:n]), self.orig_app()
        if got != want:
            at = next((k for k in range(min(len(got), len(want))) if got[k] != want[k]), min(len(got), len(want)))
            self.fail(f'{what}: the application (grabbed, callbacks, timers, log) differs at {at}: '
                      f'port {got[max(at - 6, 0):at + 10]}, original {want[max(at - 6, 0):at + 10]}')
        if pixels:
            self.compare_pixels(what)
        if heaps:
            self.compare_heap(self.gui, 'guiHeap', what)
            self.compare_heap(self.sys, 'systemHeap', what)
            self.seen['heaps'] += 1

    def compare_pixels(self, what):
        o, p = self.o, self.probe
        out = ctypes.create_string_buffer(W * H + 16)
        n = p.probe_wg_pixels(-1, out)
        if out.raw[:n] != o.read(self.screen_buffer, W * H):
            self.fail(f'{what}: the screen\'s pixels differ')
        for i, a in enumerate(self.objs):
            port = o.r32(a + 0x498)
            want = b''
            if port and o.r32(port + 0xc):
                size = s32(o.r32(port + 4)) * s32(o.r32(port + 8))
                buffer = o.r32(o.r32(port + 0xc))
                want = o.read(buffer, size) if buffer and size > 0 else b''
            out = ctypes.create_string_buffer(max(len(want), 1) + W * H)
            n = p.probe_wg_pixels(i, out)
            if out.raw[:n] != want:
                k = next((j for j in range(min(n, len(want))) if out.raw[j] != want[j]), min(n, len(want)))
                self.fail(f'{what}: object {i}\'s pixels differ at {k} of {len(want)} (port {n})')
            self.seen['pixels'] += 1

    def compare_heap(self, pair, name, what):
        orig, port = self.fields(pair)
        if orig != port:
            self.fail(f'{what}: {name}\'s fields: original {orig}, port {port}')
        r32 = self.o.r32
        heap = pair[0]
        base, size = r32(heap + 4), r32(heap + 0xc)
        a, c = (bytearray(x) for x in self.memory(pair, base, size))
        at, end = r32(heap + 0x1c), r32(heap + 0x20)
        while at < end:
            n = r32(at)
            if n & ~1 == 0:
                break
            skip = 8 if n & 1 else 16  # a block in use: its contents after the header; a free one: after its links
            lo, hi = at + skip - base, at + (n & ~1) - base
            if hi > lo:
                a[lo:hi] = c[lo:hi] = bytes(hi - lo)
            at += n & ~1
        if a != c:
            k = next(i for i in range(size) if a[i] != c[i])
            self.fail(f'{what}: {name}\'s memory at {base + k:#x}: original {a[k]:#x}, port {c[k]:#x}')

    # --- calls on both sides ---
    def make(self, kind, x, y, w, h, name, loose, logged):
        o = self.o
        _, vtable, size, ctor = CLASSES[kind]
        a = o.call(OBJ_NEW, stack_args=(size,))
        if ctor:
            o.call(ctor, ecx=a)
        else:
            o.call(OBJ_CTOR, ecx=a)
            o.u32(a, vtable)
        screen = self.objs[0]
        if kind == 5:
            o.u32(a + 0x474, screen)
        text = self.cstr(name) if name is not None else 0
        want = s32(self.vcall(a, 'init', x, y, w, h, text))
        if not loose:
            self.vcall(screen, 'addChild', a)
        if logged:
            o.u32(a + 0x4a0, self.log_event)
        self.made.append(a)
        got = self.probe.probe_wg_make(kind, x, y, w, h, name.encode('latin-1') if name is not None else None, loose,
                                       logged)
        if got != want:
            self.fail(f'make {CLASSES[kind][0]}: init gave {got}, the original {want}')
        self.walk()
        self.compare(f'make {CLASSES[kind][0]}({x}, {y}, {w}, {h}, {name!r})', heaps=True)
        return len(self.made) - 1

    def op(self, op, i, a=0, b=0, c=0, d=0, e=0, text=None, what=''):
        """One call on object i on both sides (probe_wg_op's numbers); compared after."""
        o = self.o
        obj = self.objs[i] if i >= 0 else 0
        tbuf = ctypes.create_string_buffer((text or b'') + b'\0' + bytes(8), len(text or b'') + 9)
        taddr = o.alloc(len(text or b'') + 9)
        o.write(taddr, (text or b'') + b'\0' + bytes(8))
        by = lambda k: self.objs[k] if k >= 0 else 0  # noqa: E731
        want = 0
        if op == 0:
            ev = self.sent = o.alloc(0x28)
            o.write(ev, struct.pack('<i4x8xhxxiiIi4x', a, 0, b, c, u(d), e))
            self.vcall(obj, 'handleEvent', ev)
            self.sent = None
        elif op == 1:
            self.vcall(obj, 'draw')
        elif op == 2:
            self.vcall(obj, 'moveTo', a, b, c)
        elif op == 3:
            self.vcall(obj, 'resize', a, b)
        elif op == 4:
            self.vcall(obj, 'ShowGUIWindow', a)
        elif op == 8:
            o.u32(obj + 0x4c0, u(a))
        elif op == 9:
            o.u32(obj + 0x4c4, u(a))
        elif op == 50:
            o.call(TIMER_CALLBACK)
        elif op in (51, 52):
            cb = self.vcall(obj, 'callback' if op == 51 else 'rightCallback')
            o.call(o.r32(o.r32(cb) + 4), ecx=cb, stack_args=(by(a), u(b)))
        elif op == 53:
            for k, v in enumerate((a, b, c, d)):
                o.u32(self.app + 0xaf8 + 4 * k, u(v))
        elif op == 54:
            o.call(RELEASE, ecx=self.app)
        elif op == 58:
            got = self.vcall(obj, ('getUpPicture', 'getDownPicture', 'getGrayPicture')[a])
            fields = [o.r32(obj + off) for off in (0x4ac, 0x4b0, 0x4b4)]
            want = 0 if got == 0 else fields.index(got) + 1 if got in fields else 9
        elif op == 59:
            self.vcall(obj, 'display')
        elif op == 60:
            self.vcall(obj, 'setPaintRoutine', ROUTINES[a - 1])
            self.vcall(obj, 'draw')
        elif op == 99:
            self.vcall(obj, 'destroy')
            o.call(o.r32(o.r32(obj)), ecx=obj, stack_args=(1,))
        else:
            addr, how, *res = CALLS[op]
            args = []
            for ch in how:
                args.append({'a': lambda: u(a), 'b': lambda: u(b), 'c': lambda: u(c), 't': lambda: taddr,
                             'O': lambda: by(b), 'A': lambda: by(a), 'L': lambda: self.log_cb[1 if b else 0]}[ch]())
            r = o.call(addr, ecx=obj, stack_args=args)
            if res == ['r']:
                want = s32(r)
            elif res == ['o']:
                want = self.index(r)
            elif res == ['c']:
                want = struct.unpack('<b', bytes([r & 0xff]))[0]
        got = self.probe.probe_wg_op(op, i, a, b, c, d, e, tbuf)
        if got != want:
            self.fail(f'{what}: op {op} on {i}: {got}, the original {want}')
        if text is not None and tbuf.raw[:len(text) + 1] != o.read(taddr, len(text) + 1):
            self.fail(f'{what}: op {op} on {i}: the text after: port {tbuf.raw[:len(text) + 1]!r}, '
                      f'original {o.read(taddr, len(text) + 1)!r}')
        return want


def random_text(r, most):
    pool = [c for c in range(0x20, 0x7f)] * 3 + [0x20] * 30 + [0x3a] * 10
    return bytes(r.choice(pool) for _ in range(r.randrange(0, most)))


class Round:
    def __init__(self, t, r, n):
        self.t, self.r, self.n = t, r, n
        self.destroyed = set()  # made objects closed by their message (0xd): no more calls but the last delete
        self.used = set()       # loose buttons put in a bar once (never again: a bar deletes what it lists)

    def made_alive(self):
        return [k for k, a in enumerate(self.t.made) if a]

    def bars_buttons(self):
        """Each bar (made index) and the made buttons it lists, up to its count."""
        t, o = self.t, self.t.o
        out = {}
        for k in self.made_alive():
            a = t.made[k]
            c = t.cls(a)
            if c in (13, 14):
                base = 0x4c0 if c == 13 else 0x4ac
                n = min(max(s32(o.r32(a + base)), 0), 25)
                listed = {o.r32(a + base + 8 + 4 * j) for j in range(n)}
                out[k] = [j for j in self.made_alive() if t.made[j] in listed]
        return out

    def forget(self, k):
        self.t.made[k] = 0
        self.t.probe.probe_wg_forget(k)

    def after(self, before, what):
        """The made objects the call let go of (a bar closed deletes its buttons), then the lists and everything
        compared."""
        t, o = self.t, self.t.o
        for k in self.made_alive():
            if k not in self.destroyed and o.r32(t.made[k] + 0x498) == 0 and t.cls(t.made[k]) != 7:
                self.destroyed.add(k)
                for j in before.get(k, []):
                    self.forget(j)
        t.walk()
        t.compare(what, heaps=self.n % 8 == 0)
        self.n += 1

    def call(self, op, i, *args, text=None, what=''):
        before = self.bars_buttons()
        want = self.t.op(op, i, *args, text=text, what=what)
        self.after(before, what or f'op {op}')
        return want

    def live(self, k):
        return k not in self.destroyed and self.t.made[k] != 0

    def objects(self):
        """The listed objects calls may go to: not a closed one or anything it held."""
        t = self.t
        gone = {t.made[k] for k in self.destroyed}
        return [i for i, a in enumerate(t.objs) if a not in gone and (t.o.r32(a + 0x498) or t.cls(a) == 7)]


def run_round(t, r, rnd, calls):
    o = t.o
    rd = Round(t, r, calls)
    t.tick = r.randrange(1 << 31)
    t.probe.probe_wg_tick(t.tick)
    rd.call(53, -1, r.randrange(-20, 40), r.randrange(-20, 40), r.randrange(200, W + 40), r.randrange(120, H + 40),
            what=f'round {rnd}: scroll rect')
    kinds = r.sample([0, 1, 2, 3, 4, 5, 8, 9, 11, 12, 13, 14], r.randrange(3, 7))
    if r.random() < 0.6:
        kinds.append(r.choice([8, 11, 12, 13, 14]))
    for kind in kinds:
        x, y = r.randrange(-10, W - 20), r.randrange(-10, H - 20)
        w = r.randrange(20, 160)
        h = r.randrange(40, 160) if kind == 8 else r.randrange(10, 130)
        name = random_text(r, 30).decode() if r.random() < 0.5 else None
        k = t.make(kind, x, y, w, h, name, 0, int(kind in (11, 13, 14) or r.random() < 0.3))
        if kind in (13, 14):
            for _ in range(r.randrange(2, 7)):
                bk = r.choice([3, 4]) if kind == 13 else r.choice([1, 2, 3, 9])
                t.make(bk, 0, 0, r.randrange(8, 40), r.randrange(8, 40), None, 1, int(r.random() < 0.3))
    n = 0
    tries = 0
    while n < 120 and tries < 2000:
        tries += 1
        alive = rd.made_alive()
        objs = rd.objects()
        if not objs:
            break
        i = r.choice(objs)
        a = t.objs[i]
        c = t.cls(a)
        what = f'round {rnd} call {n}'
        choice = r.random()
        gx = s32(t.vcall(a, 'globalX'))
        gy = s32(t.vcall(a, 'globalY'))
        w, h = s32(o.r32(a + 0xc)), s32(o.r32(a + 0x10))
        px, py = gx + r.randrange(-4, max(w, 1) + 4), gy + r.randrange(-4, max(h, 1) + 4)
        if choice < 0.45 and a != t.objs[0] and o.r32(a + 0x474) == 0:
            continue  # no parent (a loose button, one a bar let go): its release reads its parent's place
        if choice < 0.35:
            # A gesture: down on it, moves, up, each to the object with the mouse (or this one).
            right = r.random() < 0.2
            rd.call(0, i, 3 if right else 1, px, py, what=f'{what}: down')
            for _ in range(r.randrange(0, 5)):
                g = o.r32(t.app + 0xaa0)
                j = t.index(g) if g else i
                if j < 0:
                    break
                px, py = px + r.randrange(-30, 31), py + r.randrange(-30, 31)
                rd.call(0, j, 7, px, py, what=f'{what}: move')
                t.seen['grabs'] += g != 0
            g = o.r32(t.app + 0xaa0)
            j = t.index(g) if g else i
            if j >= 0 and j in rd.objects():
                rd.call(0, j, 6 if right else 4, px, py, what=f'{what}: up')
            t.seen['events'] += 1
        elif choice < 0.45:
            typ = r.choice([0xc, 0x13, 0x13, 0x10, 0x12, 0x1a, 0x1b, 0x65, 0x66, 0x67, 0x68, 0x6a, 0x6b, 0x6c, 8, 9])
            if typ == 0x10 and c == 11:
                continue  # a double click normalizes: fine, but the title window's isn't resized by it (kept simple)
            rd.call(0, i, typ, px, py, r.choice([1, 2, 4, 5, r.randrange(0, 8)]), r.randrange(-20, 300), what=what)
            t.seen['events'] += 1
        elif choice < 0.5:
            t.tick = (t.tick + r.choice([0, 100, 250, 1000, 1200, 5000])) & 0xffffffff
            t.probe.probe_wg_tick(t.tick)
            rd.call(50, -1, what=f'{what}: timers')
            t.seen['timers'] += 1
        elif choice < 0.56:
            rd.call(1, i, what=f'{what}: draw')
        elif choice < 0.6:
            if a == t.objs[0]:
                continue
            if r.random() < 0.5:
                rd.call(2, i, r.randrange(-20, W), r.randrange(-20, H), r.choice([0, 0, 1]), what=f'{what}: moveTo')
            else:
                if c == 8:
                    continue  # its areas keep the old height (aScrollBar has no resize): fine, but the tab's track
                    # then runs past it and a later drag can divide by zero
                rd.call(3, i, r.randrange(4, 200), r.randrange(4, 160), what=f'{what}: resize')
        elif choice < 0.61:
            if c not in (7,):
                rd.call(59, i, what=f'{what}: display')
        elif choice < 0.63:
            if c not in (0, 5, 6, 7) and a != t.objs[0]:
                rd.call(4, i, r.choice([0, 1]), what=f'{what}: ShowGUIWindow')
        elif choice < 0.66:
            if a != t.objs[0] and r.random() < 0.3:
                cand = [j for j in rd.objects() if t.cls(t.objs[j]) in (8, 12)] + [0]
                tgt = r.choice(cand)
                if c in BUTTONS:
                    rd.call(51 if r.random() < 0.7 else 52, i, tgt, r.choice(MESSAGES), what=f'{what}: callback')
        else:
            rich = [j for j in objs if t.cls(t.objs[j]) in (0, 8, 10, 12, 13, 14) and t.objs[j] != t.objs[0] and
                    t.o.r32(t.objs[j] + 0x498)]
            if rich and r.random() < 0.6:
                i = r.choice(rich)
                a = t.objs[i]
                c = t.cls(a)
            class_call(t, rd, r, i, a, c, what)
        n += 1
    # Every widget destroyed and deleted (a bar deletes what it lists), then the heaps.
    while True:
        owned = {j for v in rd.bars_buttons().values() for j in v if v}
        left = [k for k in rd.made_alive() if k not in owned]
        if not left:
            break
        k = left[0]
        before = rd.bars_buttons()
        i = t.index(t.made[k])
        t.op(99, i, what=f'round {rnd}: delete made {k}')
        rd.forget(k)
        for j in before.get(k, []):
            rd.forget(j)
        t.walk()
        t.compare(f'round {rnd}: delete made {k}')
    t.compare(f'round {rnd}: the end', heaps=True)
    return rd.n


def class_call(t, rd, r, i, a, c, what):
    o = t.o
    if c == 0:
        if a != t.objs[0] and o.r32(a + 0x498):
            rd.call(60, i, r.choice([3, 6, 7, 8, 9, 10, 11, 12]), what=f'{what}: paint')  # the paint routines
    elif c in BUTTONS:
        k = r.random()
        if k < 0.3:
            rd.call(r.choice([5, 6, 7]), i, r.choice(ART), what=f'{what}: picture')
            t.seen['pictures'] += 1
        elif k < 0.4:
            rd.call(r.choice([55, 56, 57]), i, text=r.choice(t.pics), what=f'{what}: picture by name')
            t.seen['pictures'] += 1
        elif k < 0.45:
            rd.call(58, i, r.randrange(3), what=f'{what}: get picture')
        elif k < 0.7:
            rd.call(8, i, r.choice([0, 0, 1, -1]), what=f'{what}: disabled')
        else:
            rd.call(9, i, r.choice([0, -1, 1]), what=f'{what}: framed')
    elif c == 8:
        k = r.randrange(3)
        if k == 0:
            rd.call(10, i, r.choice([0, 1, 5, 10, r.randrange(0, 300)]), what=f'{what}: SetScrollMax')
        elif k == 1:
            rd.call(11, i, r.randrange(-20, 320), what=f'{what}: SetScrollPos')
        else:
            rd.call(12, i, what=f'{what}: ResizeAreas')
    elif c == 10:
        k = r.randrange(7)
        if k == 0:
            rd.call(13, i, text=random_text(r, 128), what=f'{what}: setTitle')
        elif k == 5:
            rd.call(18, i, r.randrange(-20, 300), what=f'{what}: ResizeOK')
        elif k == 6:
            rd.call(19, i, what=f'{what}: SetZoomCallbacks')
        else:
            rd.call(13 + k, i, r.choice([0, 1, 2]), what=f'{what}: show')
    elif c in TITLE_WINDOWS and r.random() < 0.3:
        rd.call(20, i, text=random_text(r, 128), what=f'{what}: setTitle')
    elif c == 12:
        count = s32(o.r32(a + 0x4b0))
        idx = r.randrange(0, count + 2)
        k = r.randrange(14)
        if k in (7, 8) and min(idx, 24) < count and o.r32(a + 0x548 + 4 * min(idx, 24)) == 0:
            return  # a separator has no callback: SetCallback and SetMessage on it write through null
        if k < 4:
            item = b'::::' if r.random() < 0.15 else random_text(r, 50)
            rd.call(21, i, text=item, what=f'{what}: AddItem')
        elif k == 4:
            items = o.r32(a + 0x4b8)
            text = o.read(items + 0x28 * min(idx, 24), 0x28).split(b'\0')[0] if count and r.random() < 0.7 else \
                random_text(r, 10)
            rd.call(22, i, text=text.swapcase() if r.random() < 0.5 else text, what=f'{what}: RemoveItem(text)')
        elif k == 5:
            rd.call(23, i, idx, what=f'{what}: RemoveItem')
        elif k == 6:
            rd.call(24, i, what=f'{what}: AddSeparator')
        elif k == 7:
            rd.call(25, i, min(idx, 24), r.randrange(2), what=f'{what}: SetCallback')
        elif k == 8:
            cand = [j for j in rd.objects() if t.cls(t.objs[j]) in (8, 12)] + [0]
            rd.call(26, i, min(idx, 24), r.choice(cand), r.choice(MESSAGES), what=f'{what}: SetMessage')
        elif k == 9:
            rd.call(27, i, idx, text=random_text(r, 50), what=f'{what}: ChangeItemString')
        elif k == 10:
            rd.call(28, i, what=f'{what}: KeepOnScreen')
        elif k == 11:
            rd.call(r.choice([29, 30]), i, min(idx, 24), r.randrange(-5, 1000), what=f'{what}: item data')
        elif k == 12:
            rd.call(r.choice([31, 32]), i, min(idx, 24), r.choice([0, 0x41, 0x7a, 0xe9]), what=f'{what}: letter')
        else:
            rd.call(r.choice([33, 4]), i, 1, what=f'{what}: ResizeMenu/Show')
    elif c in (13, 14):
        base = 0x4c0 if c == 13 else 0x4ac
        count = s32(o.r32(a + base))
        k = r.randrange(8)
        first = 34 if c == 13 else 42
        loose = [j for j in rd.made_alive() if j not in rd.used and o.r32(t.made[j] + 0x474) == 0 and
                 t.cls(t.made[j]) in (TOOL_BUTTONS if c == 13 else BUTTONS)]
        if k == 0 and loose:
            j = r.choice(loose)
            rd.used.add(j)
            bi = t.index(t.made[j])
            if c == 13:
                rd.call(34, i, bi, what=f'{what}: AddButton')
            elif r.random() < 0.5:
                rd.call(43, i, bi, what=f'{what}: AddButton')
            else:
                rd.call(42, i, bi, r.randrange(0, count + 2), what=f'{what}: InsertButton')
        elif k == 1:
            rd.call(first + 1 if c == 13 else 44, i, r.randrange(0, count + 2), what=f'{what}: RemoveButton')
        elif k == 2:
            rd.call(36 if c == 13 else 45, i, r.randrange(0, 27), what=f'{what}: GetButton')
        elif k == 3 and c == 13:
            rd.call(37, i, r.randrange(0, 27), what=f'{what}: IsPushed')
        elif k == 4:
            rd.call(38 if c == 13 else 46, i, r.choice([0, 1, 2]), what=f'{what}: SetHorizontal')
        elif k == 5:
            rd.call(39 if c == 13 else 47, i, r.randrange(1, 9), what=f'{what}: SetMaxLength')
        elif k == 6:
            rd.call(40 if c == 13 else 48, i, what=f'{what}: PlaceButtons')
        else:
            rd.call(41 if c == 13 else 49, i, r.randrange(6, 40), r.randrange(6, 40), what=f'{what}: SetButtonSize')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 30
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 64)
    t = Widgets()
    calls = 0
    try:
        for rnd in range(rounds):
            calls = run_round(t, r, rnd, calls)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the widgets, {calls} calls in {rounds} rounds ({s["events"]} events and gestures, '
                 f'{s["grabs"]} moves with the mouse held, {s["timers"]} timer frames, {s["pictures"]} pictures, '
                 f'{s["pixels"]} pixel compares, {s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
