"""The corners of loggen.cpp's controls the rounds of test_logistics_controls.py don't reach (MC1-441): an lButton made with
the heap full at each of its blocks, its pictures there, missing and empty, with room and without, and drawn grabbed;
an lSlider whose thumb is refused, and one with no event routine; and the GameList's sessions: no session manager, an empty list, a link with no data,
a session deleted, and the selected game found again. Then the lScrollTextObject and its tab: init with and without a
name and refused at each block, drawing, printing to the end of its buffer, sizes, clicks and the tab's drag.
docs/logistics.md."""
import ctypes
import struct
from pathlib import Path

import port_corners
from heaps import s32
from test_widgets import u

PICTURES = (400, 401, 402, 403)  # setUpPicture, setOverPicture, setGrayPicture, setDownPicture
GRAB_OP, CURRENT_OP, DELETE_OP, DESTROY_OP, INIT_OP, SILENT_OP = 5, 8, 10, 11, 12, 13  # probe_pc_call's
PRINT_OP, WRAP_OP, LINE_OP, FIRST_OP = 14, 15, 16, 17
ASCROLL_CALC, CALC = 0x00617860, 0x006e6dd0  # aScrollTextObject's CalcFirstPixel, lScrollTextObject's
HEIGHT_SLOT, Y_SLOT, BOTTOM_SLOT = 0x10, 0x18, 0x124
COLORS = (0x0b, 0x0c, 0x10, 0x19, 0x1f, 0xef, 0xf2, 0x30)  # each of draw's line colors, and another


class Corners(port_corners.Corners):
    def control(self, kind, x, y, w, h, hole=None, name=None):
        """A control made on both sides, the heap filled but for `hole`."""
        t = self.t
        what = f'corners {self.n}: kind {kind} made, hole {hole}'
        self.n += 1
        if hole is not None:
            self.fill(hole)
        between, slider = [], kind == 41 and hole is not None
        if slider:  # lSlider's constructor has the heap full; its init, the original's lObject's, needs its port
            between = self.taken
        k = t.make_c(kind, x, y, w, h, between, name=name)
        if hole is not None and not slider:
            self.empty()
        self.messages(what)
        t.compare(what, heaps=True)
        return k

    def again(self, k, x, y, w, h, hole, name=None):
        """Made object k's own init again (through its class), the heap filled but for `hole`."""
        t = self.t
        what = f'corners {self.n}: init again on {k}, hole {hole}'
        self.n += 1
        if hole is not None:
            self.fill(hole)
        want = s32(t.vcall(t.made[k], 'init', x, y, w, h, t.cstr(name.decode()) if name else 0))
        got = self.p.probe_pc_call(k, INIT_OP, x, y, w, h, name or b'')
        if got != want:
            t.fail(f'{what}: {got}, the original {want}')
        if hole is not None:
            self.empty()
        self.settle()
        self.messages(what)
        t.compare(what, heaps=True)

    def on(self, op, k, *args, text=None, hole=None, what=''):
        """One of the controls' calls on made object k; its result."""
        t = self.t
        what = f'corners {self.n}: {what or op} on {k} {args} {text} hole {hole}'
        self.n += 1
        if hole is not None:
            self.fill(hole)
        want = t.op(op, t.index(t.made[k]), *args, text=text, what=what)
        if hole is not None:
            self.empty()
        self.settle()
        self.messages(what)
        t.compare(what, heaps=True)
        return want

    def buttons(self):
        w, h = 20, 15
        bits = (w * h + 0xb) & ~3
        # Destroyed and made again. Refused at its window, its pixels, its pane, the object's own pane, then at the callback.
        for hole in (0x1c, 0x1c * 2, 0x1c * 2 + bits, 0x1c * 3 + bits, 0x1c * 4 + bits):
            k = self.control(37, 30, 40, w, h)
            self.call(k, DESTROY_OP)
            self.again(k, 30, 40, w, h, hole)
            if hole == 0x1c * 4 + bits:
                self.on(1, k, what='draw with no callback')
            self.call(k, DELETE_OP)
        # Each picture there, missing, empty and there again; then with no room for its port, and for its file.
        k = self.control(37, 30, 40, w, h)
        for op in PICTURES:
            for name in (b'small.tga', b'missing.tga', b'missing.tga', b'small.tga', b'empty.tga'):
                self.on(op, k, text=name, what='picture')
                self.on(1, k, what='draw')
            for name in (b'small.tga', b'missing.tga', b'empty.tga'):
                for hole in (0, 0x1c):
                    self.on(op, k, text=name, hole=hole, what='picture')
        for op in PICTURES:
            self.on(op, k, text=self.t.names[op - 400].encode(), what='picture')
        # Drawn grabbed or not, current or not, over, pressed and disabled.
        other = self.control(37, 90, 80, w, h)
        for held, current in ((0, 0), (1, 0), (1, 1), (0, 1)):
            self.call(k if held else other, GRAB_OP)
            self.call(k if current else other, CURRENT_OP)
            for over in (404, 405):
                self.on(over, k, what='enter or leave')
                self.on(1, k, what='draw')
        self.call(other, DELETE_OP)
        self.call(k, DELETE_OP)

    def sliders(self):
        thumb = Path(self.t.art_dir.name) / 'prefs_02.tga'
        data = thumb.read_bytes()
        block = 0x4cc + 8
        for there in (data, b'', None):
            if there is None:
                thumb.unlink()
            else:
                thumb.write_bytes(there)
            for hole in (block, block + 0x1c, None):
                if hole is None and there:
                    continue  # the rounds' slider
                k = self.control(41, 30, 40, 60, 12, hole=hole)
                self.on(99, k, what='delete')
        thumb.write_bytes(data)
        # With no event routine: pressed, moved, released, and an event that isn't the mouse's.
        k = self.control(41, 30, 40, 60, 12)
        a = self.t.made[k]
        self.on(441, k, 5, 45, what='range')
        self.o.u32(a + 0x4a0, 0)
        self.p.probe_pc_call(k, SILENT_OP, 0, 0, 0, 0, b'')
        x, y = s32(self.t.vcall(a, 'globalX')), s32(self.t.vcall(a, 'globalY'))
        for kind, right in ((1, 12), (7, 30), (4, 21), (3, 21)):
            self.on(0, k, kind, x + right, y + 4, 0, 0, what='no event routine')
        self.on(99, k, what='delete')

    def games(self):
        t, o = self.t, self.o
        guid = lambda n: (n, 7, 0, n * 3)  # noqa: E731
        full = lambda n, name=0: (guid(n), 4, n % 5, 1, name)  # noqa: E731
        gone = lambda n: (guid(n), 4, 1, 0, 1)  # noqa: E731
        none = (guid(0), 0, 0, 0, 99)
        k = self.control(40, 20, 20, 140, 100)
        self.on(428, k, 0x73, 0, what='columns')
        self.on(4, k, 1, what='show')

        def tell(what):
            self.on(0, k, 0x13, 0, 0, 0, 0, what=what)

        def click(row):
            a = t.made[k]
            x, y = s32(t.vcall(a, 'globalX')), s32(t.vcall(a, 'globalY'))
            high = o.call(0x0060aae0, ecx=t.fonts_at[0]) + 4
            self.on(0, k, 1, x + 3, y + row * high + 1, 0, 0, what=f'click row {row}')

        for on, sessions, what in [
                (0, [full(1)], 'no network game'), (2, [full(1)], 'no session manager'), (1, [], 'no sessions'),
                (1, [none, full(1)], 'a first link with no data'), (1, [full(1), none, full(2)], 'a later one'),
                (1, [gone(3), full(1), full(2)], 'a session with no players'),
                (1, [full(1), gone(3), full(2)], 'a later one with none'), (1, [gone(3), gone(4), full(2)], 'two')]:
            t.set_sessions(on, sessions)
            tell(what)
            tell(what + ', again')
        # The selected game found again, first, last and moved; then gone.
        for row in (0, 1, 2):
            t.set_sessions(1, [full(1), full(2, 1), full(3, 2)])
            tell('three games')
            click(row)
            tell('the selected one kept')
            t.set_sessions(1, [full(3, 2), full(1), full(2, 1)])
            tell('the selected one moved')
            t.set_sessions(1, [full(5), full(6)])
            tell('the selected one gone')
        self.on(99, k, what='delete')
        t.set_sessions(0, [])

    # --- the scroll text (0x006e6260 to 0x006e7110) ---
    def direct(self, k, op, addr, a, b, stack, what):
        """A call with a null pointer, which probe_wg_op can't pass: probe_pc_call's op."""
        t = self.t
        what = f'corners {self.n}: {what} on {k} ({a}, {b})'
        self.n += 1
        want = self.o.call(addr, ecx=t.made[k], stack_args=stack)
        got = self.p.probe_pc_call(k, op, a, b, 0, 0, b'')
        if op == LINE_OP and got != s32(want):
            t.fail(f'{what}: {got}, the original {s32(want)}')
        self.settle()
        self.messages(what)
        t.compare(what, heaps=True)

    def null_print(self, k):
        self.direct(k, PRINT_OP, 0x006e6b60, 0x1f, 0, (0, 0x1f), 'Print(null)')

    def tab_event(self, k, kind, y, drag=False, what=''):
        """An event to the scroll tab at the screen's row y. drag: a move with the tab grabbed, where the original
        takes its box's +0x4c8 for the tab and calls aScrollTextObject's CalcFirstPixel: for this one call the tab's
        address is there, that function jumps to lScrollTextObject's, and the port's bug-fix switch is on."""
        t, o = self.t, self.o
        what = f'corners {self.n}: tab event {kind} at {y} on {k} {what}'
        self.n += 1
        a = t.made[k]
        tab = o.r32(a + 0x4d8)
        x = s32(t.vcall(tab, 'globalX')) + 1
        if drag:
            second, code = o.r32(a + 0x4c8), o.read(ASCROLL_CALC, 5)
            o.u32(a + 0x4c8, tab)
            o.write(ASCROLL_CALC, b'\xe9' + struct.pack('<i', CALC - ASCROLL_CALC - 5))
            o.uc.ctl_remove_cache(ASCROLL_CALC, ASCROLL_CALC + 5)
            was = self.p.probe_sc_fixes(1)
        t.op(0, t.index(tab), kind, x, y, 0, 0, what=what)
        if drag:
            self.p.probe_sc_fixes(was)
            o.u32(a + 0x4c8, second)
            o.write(ASCROLL_CALC, code)
            o.uc.ctl_remove_cache(ASCROLL_CALC, ASCROLL_CALC + 5)
        self.settle()
        self.messages(what)
        t.compare(what, heaps=True)

    def lines(self, k, count, text=b'line'):
        for n in range(count):
            self.on(420, k, 0, COLORS[n % len(COLORS)], text=text + b' %d' % n, what='print')

    def scroll_init(self):
        w, h = 60, 60
        bits = (w * h + 0xb) & ~3
        for name in (None, b'title'):
            # Destroyed and made again. Its own window, pixels, pane or the object's pane refused; then, with room for
            # the bar's object and its port's first block, only the rest of the bar's port. (With no room for the object
            # the original calls Fatal and goes on through null; with none for that block its lObject::init crashes.)
            bar = 0x1c * 4 + bits + ((0x4bc + 0xb) & ~3) + 0x1c
            for hole in (0x1c, 0x1c * 2, 0x1c * 2 + bits, 0x1c * 3 + bits, bar, None):
                k = self.control(39, 30, 40, w, h, name=name)
                self.call(k, DESTROY_OP)
                self.again(k, 30, 40, w, h, hole, name=name)
                if hole == bar:
                    self.no_buffer(k)
                elif hole is None:
                    self.on(1, k, what='draw')
                self.call(k, DELETE_OP)
            # Too low for the bar: no buffer, the bar no child.
            k = self.control(39, 30, 40, w, h, name=name)
            self.lines(k, 3)
            self.call(k, DESTROY_OP)
            self.again(k, 30, 40, w, 20, None, name=name)
            self.no_buffer(k)
            self.call(k, DELETE_OP)

    def no_buffer(self, k):
        """A scroll text whose init stopped at the bar: it has its port, no text and no children."""
        self.on(1, k, what='draw with no buffer')
        self.on(59, k, what='display with no children')
        for line in (0, 1, -1):
            self.on(427, k, line, 20, text=b'x' * 24, what='a line of no buffer')

    def scroll_draw(self):
        k = self.control(39, 30, 40, 80, 60)
        self.lines(k, 3)
        # Highlights: none, the first, the third, one past what line + 1 holds.
        for line in (0, 2, 0x7fffffff, -1):
            self.on(429, k, 0, line, 5, what='highlight')
            self.on(1, k, what='draw')
        # Two children beside the bar.
        for x in (3, 20):
            child = self.t.make_l(27, x, 4, 10, 10, logged=1, loose=1)
            self.on_object_text(113, child, 'pane0.tga')  # a background: its draw and display show
            self.on(4, child, -1, what='show the child')
            self.t.op(111, self.t.index(self.t.made[k]), self.t.index(self.t.made[child]), what='corners: a child')
        self.on(1, k, what='draw three children')
        self.on(59, k, what='display three children')
        # Hidden, sliding or not; destroyed, so with no port.
        for slide in (0, 4):
            # The port changed since the screen was: a display shows whether it copied.
            self.lines(k, 1, b'hidden %d' % slide)
            self.on(1, k, what='draw')
            self.set(k, hidden=1, slide=slide)
            self.on(59, k, what=f'display hidden, slide {slide}')
        self.set(k)
        self.call(k, DESTROY_OP)
        self.set(k)
        self.on(59, k, what='display with no port')
        self.call(k, DELETE_OP)
        # A line too long, cut with no newline: drawn, read back and past it.
        for name in (None, b'title'):
            k = self.control(39, 30, 40, 80, 60, name=name)
            self.on(422, k, what='clear')
            self.on(420, k, 0, 0x1f, text=b'a' * 0x1100, what='a line past the buffer')
            self.on(1, k, what='draw the cut line')
            for line, size in ((1, 20), (2, 20), (3, 20)):
                self.on(427, k, line, size, text=b'x' * 24, what='the cut line')
            # The buffer just full, two or three short of it, and the calls then.
            for length in (0xfff, 0xffc, 0xffb, 0xffa):
                self.on(422, k, what='clear')
                self.on(420, k, 0, 0x1f, text=b'b' * length, what=f'a line of {length:#x}')
                if length == 0xffa:
                    self.null_print(k)
                self.on(420, k, 0, 0xc, text=b'zz', what='print at the end')
                self.on(1, k, what='draw at the end')
            self.call(k, DELETE_OP)

    def scroll_lines(self):
        for name in (None, b'title'):
            k = self.control(39, 30, 40, 80, 60, name=name)
            self.null_print(k)
            self.on(423, k, what='ResetPortSize, the content lower')
            # Null lines raise the content without the port.
            for _ in range(8):
                self.null_print(k)
            self.on(423, k, what='ResetPortSize, the content higher')
            self.on(423, k, what='ResetPortSize again')
            self.on(422, k, what='clear')
            self.lines(k, 2)
            self.lines(k, 8)
            self.on(421, k, -1, 0x1f, text=b'a sentence long enough to be cut at more than one of its spaces',
                    what='wrapped to its width')
            self.on(421, k, 40, 0xc, text=b'nospacesatallinthisonewhichistoowide', what='wrapped, no space')
            self.direct(k, WRAP_OP, 0x006e6cb0, 0x1f, 40, (0, 0x1f, 40), 'PrintWrapped(null)')
            self.direct(k, WRAP_OP, 0x006e6cb0, 0x1f, -1, (0, 0x1f, u(-1)), 'PrintWrapped(null, its width)')
            for line, size in ((0, 20), (1, 20), (3, 3), (3, 1), (3, 0), (3, -1), (-1, 20), (200, 20)):
                self.on(427, k, line, size, text=b'x' * 24, what='getTextLine')
            for line in (1, 200):
                self.direct(k, LINE_OP, 0x006e7090, line, 20, (line, 0, 20), 'getTextLine(out null)')
            self.call(k, DELETE_OP)

    def scroll_sizes(self):
        for name in (None, b'title'):
            for count in (1, 12):
                k = self.control(39, 30, 40, 80, 60, name=name)
                self.lines(k, count)
                for w, h in ((0, 60), (-1, 60), (80, 0), (80, -1), (80, 60), (80, 50), (70, 50), (70, 33), (70, 400),
                             (90, 60)):
                    self.on(3, k, w, h, what='resize')
                    self.on(425, k, what='PositionScrollTab')
                    self.on(424, k, 7, what='CalcFirstPixel')
                    self.on(1, k, what='draw')
                    self.on(59, k, what='display')
                self.call(k, DELETE_OP)
        # A box so low that the bar has no travel and the tab is under 3; then content far higher than the box.
        for h, count in ((33, 12), (31, 3), (34, 60), (60, 120)):
            k = self.control(39, 30, 40, 80, h, name=b'title')
            self.lines(k, count)
            for y in (0, 1, 9):
                self.on(424, k, y, what='CalcFirstPixel')
                self.on(425, k, what='PositionScrollTab')
            self.call(k, DELETE_OP)

    def scroll_clicks(self):
        k = self.control(39, 30, 40, 80, 60, name=b'title')
        self.on(426, k, 1, 0, what='a click, nothing to scroll')
        self.lines(k, 14)

        def click(which, y):
            self.on(426, k, which, y, what='ReceiveClick')
            self.on(59, k, what='display')

        def first(pixel):
            self.o.u32(self.t.made[k] + 0x4bc, pixel)
            self.p.probe_pc_call(k, FIRST_OP, pixel, 0, 0, 0, b'')
            self.on(425, k, what='PositionScrollTab')

        tab = self.o.r32(self.t.made[k] + 0x4d8)
        for pixel in (0, 3, 70, 1000):
            for which in (-1, 1, 2):
                first(pixel)
                click(which, 0)
            for where in ('above', 'top', 'bottom', 'below'):
                first(pixel)
                top, bottom = s32(self.t.vcall_at(tab, Y_SLOT)), s32(self.t.vcall_at(tab, BOTTOM_SLOT))
                click(0, {'above': top - 1, 'top': top, 'bottom': bottom, 'below': bottom + 1}[where])
        self.call(k, DELETE_OP)

    def scroll_tab(self):
        k = self.control(39, 30, 40, 80, 100, name=b'title')
        self.lines(k, 20)
        top = s32(self.t.vcall(self.t.made[k], 'globalY'))
        tab = self.o.r32(self.t.made[k] + 0x4d8)
        for kind in (7, 3, 4):
            self.tab_event(k, kind, top + 20, what='nothing grabbed')
        start = 2
        self.tab_event(k, 1, s32(self.t.vcall(tab, 'globalY')) + start)
        self.tab_event(k, 3, top + 20)
        high = s32(self.t.vcall_at(tab, HEIGHT_SLOT))
        for y in (-20, 14, 15, 16, 40, 100 - 16 - high, 100 - 15 - high, 200, 30):
            self.tab_event(k, 7, top + y + start, drag=True)
            self.on(1, k, what='draw')
            self.on(59, k, what='display')
        self.tab_event(k, 4, top + 40)
        self.tab_event(k, 7, top + 40, what='released')
        self.call(k, DELETE_OP)

    def scroll(self):
        self.p.probe_sc_fixes.argtypes, self.p.probe_sc_fixes.restype = [ctypes.c_int32], ctypes.c_int32
        self.scroll_init()
        self.scroll_draw()
        self.scroll_lines()
        self.scroll_sizes()
        self.scroll_clicks()
        self.scroll_tab()

    def run(self):
        self.buttons()
        self.sliders()
        self.games()
        self.scroll()
        self.t.compare('corners: the end', heaps=True)
        return self.n
