"""The cases the random events of test_logistics_brief.py leave out, on the briefing's mech blocks (MechBriefBlock, 0x006dd760 to
0x006df240): the refusal and the too heavy dialogs, the ticker's texts, the keys 1 to 3 on rows that are taken, full or
closed, occupied slots of each kind on both sides of the limit, the pane's edges, a watching parent, a network game's darkening,
and the blocks destroyed and deleted. Run after a round's steps, on the round's force.
"""
import ctypes
import random
import struct
from pathlib import Path

import test_widgets as tw
from heaps import s32
from test_logistics_panes import LOBJ_NEW
from test_widgets import u

I32 = ctypes.c_int32
DESTROY, LOBJ_DELETE, DRAW_BG = 0x006dd860, 0x00710d60, 0x006deb90
TICKER_CTOR, TICKER_INIT, TICKER_FONT, TICKER_VTABLE = 0x00729520, 0x00729570, 0x007297c0, 0x00782cac
DIALOG_VTABLE, DEACTIVATE = 0x00782a44, 0x006e0ba0
ADD_TIMER, REMOVE_TIMER, INTERSECT_RECT = 0x00615530, 0x006155f0, 0x0077a2a0
CLOADSTRING, MPLAYER = 0x0075aa30, 0x007a9e2c
CUR_TON, MAX_TON, DRAGGING, PRESSED = 0x008080a8, 0x008080ac, 0x008080b4, 0x008080b8
PARTS = (0x101, 0x103, 0x105, 0x107, 0x109, 0x10b, 0x10d, 0x10f)
REFUSED_HIT, REFUSED_PART, TOO_HEAVY, IN_SLOT, IN_PANE = 0x35d, 0x364, 0x4c, 0x21, 0x22
FAR = (0x3f0, 0x1f0)
NAN = float('nan')
SIGS = {
    'probe_bc_world': ([], None), 'probe_bc_dialog': ([ctypes.POINTER(I32)], I32), 'probe_bc_pixels': ([I32, ctypes.c_char_p], I32),
    'probe_bc_deactivate': ([I32], None), 'probe_bc_block': ([I32] * 5, I32), 'probe_bc_watch': ([I32] * 3, I32),
    'probe_bc_no_icon': ([], None), 'probe_bc_item': ([I32] * 4, None),
    'probe_load_strings': ([ctypes.c_char_p], I32), 'probe_cloadstring': ([ctypes.c_uint32, ctypes.c_char_p, I32], I32),
    'probe_lb_font': ([], None), 'probe_pb_ticker': ([ctypes.c_char_p], None), 'probe_s12_ticker': ([ctypes.c_char_p], I32),
}
ART = {'dbox_top': (200, 30), 'dbox_middle': (200, 14), 'dbox_bottom': (200, 30), 'bh_okay': (0x3f, 0xe), 'bg_okay': (0x3f, 0xe),
       'bh_cancel': (0x3f, 0xe), 'bg_cancel': (0x3f, 0xe)}


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


class BriefCorners:
    def corner_setup(self):
        """The real ticker and refusal dialog on both sides, with the exe's own texts."""
        o, p, lg = self.o, self.probe, self.logistics
        for name, (args, res) in SIGS.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        exe = next(f for f in (tw.ROOT / 'game' / 'install').iterdir() if f.name.upper() == 'MCX.EXE')
        if not p.probe_load_strings(str(exe).encode()):
            raise SystemExit('FAIL: the port could not read the exe\'s strings')
        made = random.Random(409)
        for name, (w, h) in ART.items():
            head = bytearray(18)
            head[1], head[2], head[16] = 1, 1, 8
            struct.pack_into('<HHBhhhh', head, 3, 0, 256, 24, 0, 0, w, h)
            (Path(self.art_dir.name) / f'{name}.tga').write_bytes(
                bytes(head) + bytes(made.randrange(256) for _ in range(768 + w * h)))
        for addr, k in ((0x7ab1b8, 0), (0x7ab1c0, 1), (0x7ab1a0, 1), (0x7ab198, 0), (0x7ab1a4, 0), (0x7ab1b0, 1)):
            o.u32(addr, self.fonts_at[k])
        p.probe_lb_font()
        o.stub_import(tw.GET_CURSOR_POS, lambda o_: (o_.write(o_.arg(0), bytes(8)), 1)[1], 4)
        o.stub_import(INTERSECT_RECT, self.intersect, 12)
        o.stub_function(ADD_TIMER, lambda o_: 0, 0x18)
        o.stub_function(REMOVE_TIMER, lambda o_: 0, 8)
        o.stub_function(CLOADSTRING, self.exe_string, 0)
        ticker = o.call(LOBJ_NEW, stack_args=(0x5e0,))
        o.call(tw.OBJ_CTOR, ecx=ticker)
        o.u32(ticker, TICKER_VTABLE)
        o.call(TICKER_CTOR, ecx=ticker)
        o.call(TICKER_INIT, ecx=ticker, stack_args=(3, 3, 0xcd, 1, 0))
        o.call(TICKER_FONT, ecx=ticker, stack_args=(self.fonts_at[1],))
        o.u32(lg, ticker)
        dialog = o.call(LOBJ_NEW, stack_args=(0x4ec,))
        o.call(tw.OBJ_CTOR, ecx=dialog)
        o.write(dialog + 0x4ac, bytes(0x4ec - 0x4ac))
        o.u32(dialog, DIALOG_VTABLE)
        self.vc(dialog, 0x04, 0, 0, 0, 0, 0)
        o.u32(lg + 0x18a8, dialog)
        self.ticker, self.dialog = ticker, dialog
        self.network = o.alloc(16)
        p.probe_bc_world()
        self.cases = {}
        self.compare_heap(self.lheap, 'logisticsHeap', 'the ticker and the dialog')

    def exe_string(self, o_):
        buf = ctypes.create_string_buffer(0x400)
        n = max(self.probe.probe_cloadstring(o_.arg(1), buf, s32(o_.arg(3))), 0)
        self.o.write(o_.arg(2), buf.raw[:n] + b'\0')
        return n

    @staticmethod
    def intersect(o_):
        a, b = (struct.unpack('<4i', o_.read(o_.arg(k), 16)) for k in (1, 2))
        rect = max(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]), min(a[3], b[3])
        some = rect[0] < rect[2] and rect[1] < rect[3]
        o_.write(o_.arg(0), struct.pack('<4i', *rect) if some else bytes(16))
        return int(some)

    # --- helpers ---
    def text(self, number):
        buf = ctypes.create_string_buffer(0x400)
        self.probe.probe_cloadstring(number, buf, 0xfe)
        return buf.value

    def count(self, case):
        self.cases[case] = self.cases.get(case, 0) + 1

    def item(self, kind, i):
        return self.mech(i) if kind == 0 else self.vehicle(i)

    def block_of(self, kind, i):
        return self.o.r32(self.item(kind, i) + (0x24c if kind == 0 else 0xc8))

    def set_field(self, kind, i, off, value, size=4):
        self.o.write(self.item(kind, i) + off, struct.pack('<I', value & 0xffffffff)[:size])
        self.probe.probe_bs_poke(kind, i, off, value if value < 1 << 31 else value - (1 << 32), size)

    def slot(self, s, mech=-1, vehicle=-1, flag=1):
        o, p, lg = self.o, self.probe, self.logistics
        o.u32(lg + 0x240 + 4 * s, flag), p.probe_bs_set(3, s, flag)
        o.u32(lg + 0x2a0 + 8 * s, u(mech)), p.probe_bs_set(4, s, mech)
        o.u32(lg + 0x2a4 + 8 * s, u(vehicle)), p.probe_bs_set(5, s, vehicle)

    def hold(self, *keys):
        self.keys = set(keys)
        for vk in (0x31, 0x32, 0x33):
            self.probe.probe_bs_set(8, vk, int(vk in self.keys))

    def spot(self, kind, i):
        b = self.block_of(kind, i)
        return s32(self.vc(b, 0x38)) + 5, s32(self.vc(b, 0x3c)) + 5

    def ev(self, kind, i, typ, at, key=0):
        self.event(kind, i, typ, *at, key)
        self.check(f'{self.case}: event {typ} at {at} on {"mech" if kind == 0 else "vehicle"} {i}')

    def press(self, kind, i, typ=1):
        self.ev(kind, i, typ, self.spot(kind, i))
        if not self.drag_on():
            self.fail(f'{self.case}: the press started no drag')

    def put(self, kind, i, s):
        self.press(kind, i)
        self.ev(kind, i, 4, self.middle(s))
        if s32(self.o.r32(self.logistics + 0x2a0 + 8 * s + 4 * kind)) != i:
            self.fail(f'{self.case}: slot {s} did not take it')

    @staticmethod
    def middle(s):
        return 0x100 + 0x3c * (s % 4) + 20, 0x20 + 0x34 * (s // 4) + 20

    def drop_icon(self):
        o, icon = self.o, self.o.r32(self.logistics + 0x189c)
        if icon:
            if o.r32(icon + 0x474):
                self.vc(o.r32(icon + 0x474), 0x2c, icon)
            self.vc(icon, 0, 1)
            o.u32(self.logistics + 0x189c, 0)
        self.probe.probe_bc_no_icon()

    def drop_block(self, kind, i, how=1):
        """Block i deleted: by its deleting destructor (1), by it without the delete, then freed (0), or destroyed first (2)."""
        o, b = self.o, self.block_of(kind, i)
        if o.r32(b + 0x474):
            self.vc(o.r32(b + 0x474), 0x2c, b)
        if how == 2:
            o.call(DESTROY, ecx=b)
            if o.r32(b + 0x4bc) or o.r32(b + 0x4c0):
                self.fail(f'{self.case}: the original\'s destroyed block still has its mech or vehicle')
        self.vc(b, 0, int(how != 0))
        if how == 0:
            o.call(LOBJ_DELETE, stack_args=(b,))
        o.u32(self.item(kind, i) + (0x24c if kind == 0 else 0xc8), 0)
        if not self.probe.probe_bc_block(*self.pair(kind, i), 3 if how == 2 else 0, 0, 0):
            self.fail(f'{self.case}: the port\'s destroyed block still has its mech or vehicle')

    @staticmethod
    def pair(kind, i):
        return (i, -1) if kind == 0 else (-1, i)

    def end_drag(self):
        o = self.o
        grabbed = o.r32(self.app + 0xaa0)
        for kind, n in ((0, self.nm), (1, self.nv)):
            for i in range(n):
                if grabbed and self.block_of(kind, i) == grabbed:
                    self.ev(kind, i, 6 if o.r32(PRESSED) else 4, FAR)
        if o.r32(self.app + 0xaa0):
            self.fail(f'{self.case}: something still has the mouse')
        self.drop_icon()

    def reset(self, case):
        """Everything back in the pane: no drag, no key, the slots open and empty, no limit reached."""
        o, p = self.o, self.probe
        self.case = f'{self.where}, {case}'
        self.hold()
        self.end_drag()
        for a, k in ((DRAGGING, 0), (PRESSED, 1)):
            o.u32(a, 0), p.probe_bs_set(7, k, 0)
        for s in range(12):
            self.slot(s)
        for i in range(self.nm):
            for off, value in ((0x78, 0), (0x84, 1), (0xb4, i % self.nw), (0x24, bits(25.0))):
                self.set_field(0, i, off, value)
            for off in PARTS:
                self.set_field(0, i, off, 1, 1)
        for i in range(self.nv):
            for off, value in ((0x78, 0), (0x84, 1), (0x24, bits(20.0))):
                self.set_field(1, i, off, value)
        self.limit(1000, 0)
        self.set_global(CUR_TON, 0, 0)
        self.set_global(self.scr + 0x4c8, 0, 6)
        o.call(0x006dd410, ecx=self.scr)
        p.probe_bs_call(0)
        self.check(self.case)
        self.last = None

    def limit(self, tons, off):
        self.set_global(MAX_TON, tons, 1)
        self.set_global(self.logistics + 0x18bc, off, 2)

    def component(self, m, n, form, hit):
        """Item n of mech m becomes a component of that form (or of another, for -form), hit or not."""
        o = self.o
        a = o.r32(o.r32(self.mech(m) + 0x8c))
        for _ in range(n):
            a = o.r32(a + 0x44)
        number = next(k for k in range(1, len(self.forms)) if (self.forms[k] == form if form > 0 else self.forms[k] != -form))
        o.write(a, bytes([number]))
        o.write(o.r32(a + 0x38) + 1, bytes([hit]))
        self.probe.probe_bc_item(m, n, number, hit)

    def items(self, m):
        o, n = self.o, 0
        a = o.r32(o.r32(self.mech(m) + 0x8c))
        while a:
            if not o.r32(a + 0x38):
                return 0
            n, a = n + 1, o.r32(a + 0x44)
        return n

    def port_pixels(self, port):
        o = self.o
        bitmap = o.r32(port + 0xc) if port else 0
        if not bitmap or not o.r32(bitmap):
            return None
        return bytes(o.read(o.r32(bitmap), s32(o.r32(port + 4)) * s32(o.r32(port + 8))))

    def answer(self, number):
        """The dialog is up with that text, the same on both sides (0: it is not up); then its button's end of it."""
        o, p, d = self.o, self.probe, self.dialog
        r = lambda a: s32(o.r32(a))  # noqa: E731
        up = o.r32(self.app + 0xaa0) == d
        if up != (number != 0):
            self.fail(f'{self.case}: the original\'s dialog is {"up" if up else "not up"}')
        want = [r(d + 0x4bc), r(d + 0x4c0), int(r(d + 0x4c8) != 0)] + [r(d + a) for a in (0x4cc, 0x14, 0x18, 0xc, 0x10, 0x54)] + [int(up)]
        first = o.r32(d + 0x4d8)
        for b in (first, o.r32(d + 0x4dc)):
            want += [r(b + a) for a in (0x14, 0x18, 0xc, 0x10, 0x54, 0x4d4, 0x4bc)]
        text, at = b'', o.r32(d + 0x4c4)
        while at and o.read(at, 1) != b'\0':
            text, at = text + bytes(o.read(at, 1)), at + 1
        out = (I32 * 1024)()
        got = list(out[:p.probe_bc_dialog(out)])
        if got != want + list(text):
            self.fail(f'{self.case}: the dialog differs: port {got}, original {want + list(text)}')
        if not number:
            return
        if text != self.text(number) or not text:
            self.fail(f'{self.case}: the original says {text!r}, not {number:#x}')
        for which, port in enumerate((o.r32(d + 0x4ac), o.r32(first + 0x4ac), o.r32(first + 0x4c0), o.r32(first + 0x4c4))):
            buf = ctypes.create_string_buffer(0x40000)
            n = p.probe_bc_pixels(which, buf)
            if (None if n < 0 else buf.raw[:n]) != self.port_pixels(port):
                self.fail(f'{self.case}: the dialog\'s pixels differ ({which}: 0 its own, 1 its button\'s, 2 and 3 its pictures\')')
        o.call(DEACTIVATE, ecx=d, stack_args=(0,))
        p.probe_bc_deactivate(0)

    # --- the cases ---
    def corners(self, rnd):
        """False when the round's force is too small: it takes two mechs with components and two vehicles."""
        self.where = f'round {rnd} corners'
        self.case = self.where
        mechs = [i for i in range(self.nm) if self.items(i)]
        if len(mechs) < 2 or self.nv < 2 or max(self.items(i) for i in mechs) < 2:
            return False
        mechs.sort(key=self.items, reverse=True)
        for m in mechs:
            many = self.items(m) > 1
            if many:
                self.component(m, 0, -4, 1)  # passed over: only a form 4 one is asked whether it is hit
            self.component(m, int(many), 4, 0)
        self.refusals(mechs[0])
        self.tickers(mechs[0])
        self.leftovers(mechs[0])
        self.key_rows(mechs)
        self.tonnage(mechs)
        self.edges(mechs[0])
        self.watched(mechs[0])
        self.network_game(mechs[0])
        self.deletes(mechs[0])
        self.reset('the end')
        self.compare_heap(self.lheap, 'logisticsHeap', self.case)
        self.count('rounds')
        return True

    def refusals(self, m):
        for k, off in enumerate((0,) + PARTS):
            self.reset(f'refused for {off:#x}')
            if off:
                self.set_field(0, m, off, 0, 1)
            else:
                self.component(m, 1, 4, 1)
            self.ev(0, m, 3 if k % 2 else 1, self.spot(0, m))
            self.answer(REFUSED_PART if off else REFUSED_HIT)
            self.component(m, 1, 4, 0)
            self.count('refusals')

    def tickers(self, m):
        for kind, i in ((0, m), (1, 0)):
            self.reset(f'the ticker, {kind}')
            for number in (IN_PANE, IN_SLOT):
                if number == IN_SLOT:
                    self.put(kind, i, 5)
                for key in (1, 0):
                    self.say(b'-')
                    self.ev(kind, i, 7, self.spot(kind, i), key)
                    self.heard(b'-' if key else self.text(number))
            self.say(b'-')
            self.press(kind, i, 3)
            self.ev(kind, i, 7, self.spot(kind, i))  # the mouse is taken: no text
            self.heard(b'-')
            self.count('tickers')

    def say(self, text):
        self.o.write(self.ticker + 0x4bc, text + b'\0')
        self.probe.probe_pb_ticker(text)

    def heard(self, text):
        buf = ctypes.create_string_buffer(0x400)
        self.probe.probe_s12_ticker(buf)
        want = bytes(self.o.read(self.ticker + 0x4bc, 0x100)).split(b'\0')[0]
        if want != text or buf.value != want:
            self.fail(f'{self.case}: the ticker says {buf.value!r}, the original\'s {want!r}, and it should be {text!r}')

    def leftovers(self, m):
        """A box shown before with no parent left, a drop with no icon, and events 8 and 9 on a block being dragged."""
        for kind, i in ((0, m), (1, 0)):
            self.reset(f'the leftovers, {kind}')
            self.press(kind, i)
            self.ev(kind, i, 4, FAR)
            box = self.o.r32(self.scr + 0x4fc)
            if not box or not self.o.r32(box + 0x474):
                self.fail(f'{self.case}: no box is shown')
            self.vc(self.scr, 0x2c, box)
            self.probe.probe_bs_boxparent(*self.pair(kind, i), 0)
            self.press(kind, i)
            for typ in (8, 9):
                self.ev(kind, i, typ, FAR)
            self.drop_icon()
            self.ev(kind, i, 4, self.middle(6))
            self.press(kind, i, 3)
            for typ in (8, 9):
                self.ev(kind, i, typ, FAR)
            self.end_drag()
            self.put(kind, i, 6)
            for typ, other in ((1, 3), (3, 1)):  # the other button's press during a drag is dropped
                self.press(kind, i, typ)
                self.ev(kind, i, other, self.spot(kind, i))
                self.ev(kind, i, 4 if typ == 1 else 6, self.middle(6) if typ == 1 else FAR)
            self.count('leftovers')

    def key_rows(self, mechs):
        """The right button: each key and none, with the row's slots free, taken, full or closed (or only its first), and all of them."""
        n = 0
        for key in (0, 0x31, 0x32, 0x33):
            row = max(key - 0x31, 0)
            for state in ('free', 'taken', 'full', 'closed', 'first closed', 'all full', 'all closed'):
                kind, n = n % 2, n + 1
                i = mechs[0] if kind == 0 else 0
                self.reset(f'the row for key {key:#x} {state}')
                spare = (mechs[1], -1), (-1, 1)
                for s in range(12):
                    here = s // 4 == row
                    if state == 'all full' or here and (state == 'full' or state == 'taken' and s % 4 < 2):
                        self.slot(s, *spare[s % 2])
                    if state == 'all closed' or here and (state == 'closed' or state == 'first closed' and s % 4 == 0):
                        self.slot(s, flag=0)
                self.hold(*([key] if key else []))
                self.press(kind, i, 3)
                self.ev(kind, i, 6, FAR)
                self.answer(0)
                self.count('rows placed' if s32(self.o.r32(self.item(kind, i) + 0x78)) else 'rows refused')

    def tonnage(self, mechs):
        """A mech and a vehicle under, at and over the limit and of no weight a number can say, with the limit and without,
        dropped on a free slot, on a mech's and on a vehicle's (its block there or gone), and placed with a key."""
        limit = 30
        for kind in (0, 1):
            i = mechs[0] if kind == 0 else 0
            for tons, off in ((29.0, 0), (30.0, 0), (30.5, 0), (35.0, 0), (NAN, 0), (35.0, 1), (NAN, 1)):
                for where in ('free', 'key', 'mech', 'vehicle', 'bare mech', 'bare vehicle'):
                    if where.startswith('bare') and tons not in (29.0, 35.0):
                        continue
                    self.reset(f'{"mech" if kind == 0 else "vehicle"} of {tons} tons on {where}, limit off {off}')
                    old = (0, mechs[1]) if where.endswith('mech') else (1, 1)
                    if where not in ('free', 'key'):
                        self.put(*old, 5)
                    self.set_field(kind, i, 0x24, bits(tons))
                    self.limit(limit, off)
                    self.press(kind, i, 3 if where == 'key' else 1)
                    if where.startswith('bare'):
                        self.drop_block(*old)
                    if where == 'key':
                        self.hold(0x33)  # the last row: the original scans the rows after it with a point it never set
                        self.ev(kind, i, 6, FAR)
                    else:
                        self.ev(kind, i, 4, self.middle(5))
                    placed = s32(self.o.r32(self.item(kind, i) + 0x78)) != 0
                    self.answer(0 if placed else TOO_HEAVY)
                    if tons in (29.0, 30.0) and not placed or tons in (30.5, 35.0) and not off and placed:
                        self.fail(f'{self.case}: placed is {placed}')
                    self.count('fits' if placed else 'too heavy')

    def edges(self, m):
        """A drop just inside and just outside each side of the pane."""
        o, pane = self.o, self.pane
        left, top = s32(self.vc(pane, 0x38)), s32(self.vc(pane, 0x3c))
        right, bottom = left + s32(o.r32(pane + 0xc)), top + s32(o.r32(pane + 0x10))
        x, y = left + 9, top + 9
        self.reset('the pane\'s edges')
        for n, at in enumerate(((left, y), (left + 1, y), (right - 1, y), (right, y), (x, top), (x, top + 1), (x, bottom - 1), (x, bottom))):
            kind, i = (0, m) if n % 2 else (1, 0)
            self.press(kind, i)
            self.ev(kind, i, 4, at)
            self.count('edges')

    def watched(self, m):
        """The events a block hands to its parent."""
        o, p = self.o, self.probe
        for kind, i in ((0, m), (1, 0)):
            self.reset(f'watched, {kind}')
            b = self.block_of(kind, i)
            own = o.r32(b + 0x474)
            o.u32(b + 0x474, self.watcher())
            p.probe_bc_watch(*self.pair(kind, i), 1)
            for typ in (8, 9, 2, 8):
                self.event(kind, i, typ, *self.spot(kind, i), 0)
            o.u32(b + 0x474, own)
            got, want, self.handed = p.probe_bc_watch(*self.pair(kind, i), 0), self.handed, 0
            if got != want or want != 0x898:
                self.fail(f'{self.case}: the parent got {got:x}, the original\'s {want:x}')
            self.check(self.case)
            self.count('watched')

    def network_game(self, m):
        """drawBackground in a network game: a block whose mech or vehicle is in the list, and one whose isn't."""
        o, p, lg = self.o, self.probe, self.logistics
        lists = (0x1cc, self.mlists[self.mech_handles[1]], self.mlists[self.mech_handles[0]]), \
                (0x1d0, self.lists[1][self.vehicle_handles[1]], self.lists[1][self.vehicle_handles[0]])
        for kind, i in ((0, m), (1, 0)):
            self.reset(f'a network game, {kind}')
            self.put(kind, i, 2)
            looks = []
            for network, other in ((0, 0), (1, 0), (1, 1)):
                for off, b_list, a_list in lists:
                    if o.r32(lg + off) != b_list:
                        self.fail(f'{self.case}: +{off:#x} is not the B list')
                    o.u32(lg + off, a_list if other else b_list)
                o.u32(MPLAYER, self.network if network else 0)
                o.call(DRAW_BG, ecx=self.block_of(kind, i))
                o.u32(MPLAYER, 0)
                for off, b_list, _ in lists:
                    o.u32(lg + off, b_list)
                p.probe_bc_block(*self.pair(kind, i), 1, network, other)
                self.check(f'{self.case}: network {network}, the other lists {other}')
                looks.append(bytes(self.orig_pixels(self.scr)))
            if looks[0] != looks[1] or looks[1] == looks[2]:
                self.fail(f'{self.case}: only the block of the other list should be darker')
            self.count('darkened')

    def deletes(self, m):
        for kind, i in ((0, m), (1, 0)):
            for how in (0, 1, 2):
                self.reset(f'deleted, {kind} {how}')
                self.drop_block(kind, i, how)
                self.check(self.case, heap=True)
                self.count('deletes')
