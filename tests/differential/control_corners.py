"""The corners of loggen.cpp's controls the rounds of test_logistics_controls.py don't reach (MC1-441): an lButton made with
the heap full at each of its blocks, its pictures there, missing and empty, with room and without, and drawn grabbed;
an lSlider whose thumb is refused, and one with no event routine; and the GameList's sessions: no session manager, an empty list, a link with no data,
a session deleted, and the selected game found again. docs/logistics.md."""
from pathlib import Path

import port_corners
from heaps import s32

PICTURES = (400, 401, 402, 403)  # setUpPicture, setOverPicture, setGrayPicture, setDownPicture
GRAB_OP, CURRENT_OP, DELETE_OP, DESTROY_OP, INIT_OP, SILENT_OP = 5, 8, 10, 11, 12, 13  # probe_pc_call's


class Corners(port_corners.Corners):
    def control(self, kind, x, y, w, h, hole=None):
        """A control made on both sides, the heap filled but for `hole`."""
        t = self.t
        what = f'corners {self.n}: kind {kind} made, hole {hole}'
        self.n += 1
        if hole is not None:
            self.fill(hole)
        between, slider = [], kind == 41 and hole is not None
        if slider:  # lSlider's constructor has the heap full; its init, the original's lObject's, needs its port
            between = self.taken
        k = t.make_c(kind, x, y, w, h, between)
        if hole is not None and not slider:
            self.empty()
        self.messages(what)
        t.compare(what, heaps=True)
        return k

    def again(self, k, x, y, w, h, hole):
        """Made object k's own init again (through its class), the heap filled but for `hole`."""
        t = self.t
        what = f'corners {self.n}: init again on {k}, hole {hole}'
        self.n += 1
        self.fill(hole)
        want = s32(t.vcall(t.made[k], 'init', x, y, w, h, 0))
        got = self.p.probe_pc_call(k, INIT_OP, x, y, w, h, b'')
        if got != want:
            t.fail(f'{what}: {got}, the original {want}')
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

    def run(self):
        self.buttons()
        self.sliders()
        self.games()
        self.t.compare('corners: the end', heaps=True)
        return self.n
