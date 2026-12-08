"""ScrollScreen against the original x86 (docs/gui.md, "ScrollScreen"): the view scrolled by the keys or by the
cursor at the screen's edges, and the tactical map by its keys, on drawing.py's camera over a real map.

    .venv/bin/python tests/differential/test_scroll_screen.py [steps] [seed]

The camera is drawing.py's on both sides (Camera::init, a window on the map, a frame drawn), mainHolder's on the
original's side (its vtable's +0x154 and the window's +0x100 stood in for; or no holder, or no camera); its view
window's point at +0x4c0 the port's through scrollHooks. theInterface's directions, speeds and edge wait, the screen's
scroll box, the scenario and its turn, frameLength, the cursor (GetCursorPos; MapWindowPoints leaves it), the clock
(GetTickCount) and scrollWait are set the same on both sides, at random each step (the view's direction the mouse
half the time, with the cursor inside the box, on its edges and past each); the tactical map's scrollMap is
recorded.

After each step: scrollWait, the tactical map's scrolls, the camera's fields (its height, the ground's, within 1e-5
as test_camera.py does) and the view window's point, bit for bit.

Left out: a camera with no view window (the original reads through null at 0x4c0; FIX (A), checked by
gui_shell_leftover_guards in mcgtests).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from drawing import APPLICATION, HEIGHT, SCENARIO, TURN, WIDTH, Drawing  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail, bits, f32, s32  # noqa: E402

I32, U32 = ctypes.c_int32, ctypes.c_uint32
SCROLL_SCREEN = 0x00611cd0
THE_INTERFACE, MAIN_HOLDER, TACTICAL_MAP, SCROLL_WAIT, FRAME_LENGTH = 0x007ab1dc, 0x007f0924, 0x00809ef4, \
    0x007ab12c, 0x00794730
GET_CURSOR_POS, MAP_WINDOW_POINTS, PT_IN_RECT, GET_TICK_COUNT = 0x0077a214, 0x0077a210, 0x0077a2ac, 0x0077a09c
MAPS = ('Achilles', 'm0506')


def fbits(v):
    return struct.unpack('<i', struct.pack('<f', v))[0]


def ffrom(u):
    return struct.unpack('<f', struct.pack('<I', u & 0xffffffff))[0]


class Scroll:
    def __init__(self, b):
        self.b = b
        o, p = b.o, b.probe
        p.probe_sl_scroll.argtypes, p.probe_sl_scroll.restype = [ctypes.POINTER(I32), ctypes.POINTER(U32)], None
        # The application, its size as drawing.py's (its vtable), with the scroll box.
        old = o.r32(APPLICATION)
        self.app = o.alloc(0xb0c)
        o.u32(self.app, o.r32(old))
        o.u32(APPLICATION, self.app)
        self.iface = o.alloc(0x100)
        # mainHolder: its +0x154 the window (or 0), the window's +0x100 the camera (or 0).
        self.holder, self.win = o.alloc(8), o.alloc(8)
        hv, wv = o.alloc(0x200), o.alloc(0x200)
        o.u32(self.holder, hv)
        o.u32(self.win, wv)
        self.holder_gives, self.win_gives = self.win, b.camera
        get_win, get_cam = o.code(b'\xc3'), o.code(b'\xc3')
        o.stub_function(get_win, lambda o_: self.holder_gives, 0)
        o.stub_function(get_cam, lambda o_: self.win_gives, 0)
        o.u32(hv + 0x154, get_win)
        o.u32(wv + 0x100, get_cam)
        self.view = o.alloc(0x500)
        self.tactical = o.alloc(0x540)
        self.cursor, self.tick = (0, 0), 0
        o.stub_import(GET_CURSOR_POS, self.get_cursor_pos, 4)
        o.stub_import(MAP_WINDOW_POINTS, lambda o_: 0, 16)
        o.stub_import(PT_IN_RECT, self.pt_in_rect, 12)
        o.stub_import(GET_TICK_COUNT, lambda o_: self.tick, 0)
        self.seen = dict(moved=0, mouse=0, waited=0, maps=0, no_camera=0)

    def get_cursor_pos(self, o):
        o.write(o.arg(0), struct.pack('<ii', *self.cursor))
        return 1

    @staticmethod
    def pt_in_rect(o):
        left, top, right, bottom = struct.unpack('<iiii', o.read(o.arg(0), 16))
        x, y = s32(o.arg(1)), s32(o.arg(2))
        return int(left <= x < right and top <= y < bottom)

    def step(self, what, rng):
        b, o = self.b, self.b.o
        box = [rng.randrange(0, 30), rng.randrange(0, 30), rng.randrange(WIDTH - 30, WIDTH + 1),
               rng.randrange(HEIGHT - 30, HEIGHT + 1)]
        iface, scenario = int(rng.random() < 0.97), int(rng.random() < 0.8)
        turn = rng.choice((0, 4, 5, 6, 50))
        view = -1 if rng.random() < 0.5 else rng.choice((0, 1, 2, 3, 4, 5, 6, 7, 7, 8, 100, -2))
        mapd = rng.choice((-1, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, -5))
        speed = rng.choice((0, 1, 2, 3, 7, 10, 25, -9, -32768, 32767, rng.randrange(-200, 200)))
        mstep = rng.choice((0, 1, 5, -3, rng.randrange(-40, 40)))
        wait = rng.choice((0, 100, 250, 1000, -100, rng.randrange(-32768, 32768)))
        holder = rng.choices((2, 1, 0), (0.9, 0.05, 0.05))[0]  # 2 a camera, 1 a holder with no window, 0 none
        x = rng.choice((box[0] - 1, box[0], box[2] - 1, box[2], box[2] + 1, rng.randrange(-5, WIDTH + 5),
                        rng.randrange(box[0], box[2])))
        y = rng.choice((box[1] - 1, box[1], box[3] - 1, box[3], box[3] + 1, rng.randrange(-5, HEIGHT + 5),
                        rng.randrange(box[1], box[3])))
        self.tick = (self.tick + rng.choice((0, 1, 33, 99, 100, 101, 250, 1000, rng.randrange(1 << 20)))) & 0xffffffff
        if rng.random() < 0.05:
            self.tick = rng.choice((0xffffff00, 0, 5))
        wait_now = o.r32(SCROLL_WAIT) if rng.random() < 0.8 else rng.choice((0, self.tick, self.tick - 50,
                                                                              0xfffffff0))
        tactical = int(rng.random() < 0.8)
        frame = f32(rng.choice((1 / 30, 0.05, 0.033333, 0.0, rng.uniform(0.001, 0.2))))
        px, py = f32(rng.uniform(-50, WIDTH + 50)), f32(rng.uniform(-50, HEIGHT + 50))
        if rng.random() < 0.1:
            b.set_camera(scale=rng.choice((100, 1)))
        # The original's side.
        o.write(self.app + 0xaf8, struct.pack('<4i', *box))
        o.u32(THE_INTERFACE, self.iface if iface else 0)
        o.u32(SCENARIO, b.oscenario if scenario else 0)
        o.u32(TURN, turn)
        o.write(self.iface + 0x10, struct.pack('<ii', view, mapd))
        o.write(self.iface + 0xaa, struct.pack('<hhh', speed, mstep, wait))
        o.u32(MAIN_HOLDER, self.holder if holder else 0)
        self.holder_gives = self.win if holder == 2 else 0
        o.u32(b.camera + 0xdc, self.view)
        self.cursor = (x, y)
        o.u32(SCROLL_WAIT, wait_now & 0xffffffff)
        o.u32(TACTICAL_MAP, self.tactical if tactical else 0)
        o.write(FRAME_LENGTH, struct.pack('<f', frame))
        o.write(self.view + 0x4c0, struct.pack('<2f', px, py))
        # The map (the real scrollMap on both sides): a 100000-wide map at zoom 1, scrolled from 50000, 50000.
        o.write(self.tactical + 0x518, struct.pack('<i', 1))
        o.write(self.tactical + 0x520, struct.pack('<2i', 50000, 50000))
        o.write(self.tactical + 0x534, struct.pack('<2i', 100000, 100000))
        b.call(SCROLL_SCREEN)
        # The port's.
        args = (I32 * 22)(*box, iface, scenario, turn, view, mapd, speed, mstep, wait, int(holder == 2), 1, x, y,
                          s32(self.tick), s32(wait_now), tactical, fbits(frame), fbits(px), fbits(py))
        out = (U32 * 8)()
        b.probe.probe_sl_scroll(args, out)
        o.u32(SCENARIO, b.oscenario)
        o.u32(TACTICAL_MAP, 0)  # (the terrain's destroy deletes one)
        state = f'{what} (box {box}, interface {iface}, scenario {scenario}, turn {turn}, view {view}, map {mapd}, ' \
                f'speed {speed}, step {mstep}, wait {wait}, holder {holder}, cursor ({x}, {y}), tick {self.tick}, ' \
                f'scrollWait {wait_now & 0xffffffff}, map {tactical}, frame {frame!r})'
        if o.r32(SCROLL_WAIT) != out[0]:
            raise Fail(f'{state}: scrollWait: original {o.r32(SCROLL_WAIT)}, port {out[0]}')
        orig_scroll = struct.unpack('<2i', o.read(self.tactical + 0x520, 8))
        port_scroll = (s32(out[3]), s32(out[4]))
        if tactical and orig_scroll != port_scroll:
            raise Fail(f'{state}: the tactical map\'s scroll: original {orig_scroll}, port {port_scroll}')
        b.compare_camera(f'{state}: the camera', True)
        if o.read(self.view + 0x4c0, 8) != struct.pack('<II', out[1], out[2]):
            raise Fail(f'{state}: the view\'s point: original {struct.unpack("<2f", o.read(self.view + 0x4c0, 8))}, '
                       f'port {(ffrom(out[1]), ffrom(out[2]))}')
        moved = struct.pack('<2f', px, py) != o.read(self.view + 0x4c0, 8)
        outside = not (box[0] <= x < box[2] and box[1] <= y < box[3])
        self.seen['moved'] += moved
        self.seen['mouse'] += moved and view == -1
        self.seen['waited'] += holder == 2 and iface and view == -1 and outside and wait_now != 0 and not moved
        self.seen['maps'] += int(bool(tactical) and orig_scroll != (50000, 50000))
        self.seen['no_camera'] += holder != 2


def main():
    steps = int(sys.argv[1]) if len(sys.argv) > 1 else 3000
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 75)
    try:
        b = Drawing(rng)
        s = Scroll(b)
        for name in MAPS:
            r = b.load(name)
            if r != 0:
                raise Fail(f'{name}: the map would not load ({r})')
            b.world(revealed=1)
            b.new_camera(scale=rng.choice((100, 1)))
            b.new_window(name)
            h = b.half()
            b.set_position(f'{name}: the start', f32(rng.uniform(-h / 2, h / 2)), f32(rng.uniform(-h / 2, h / 2)),
                           0.0)
            b.update(f'{name}: the start')
            b.render(f'{name}: the start', 4, 0)
            for k in range(steps // len(MAPS)):
                s.step(f'{name} step {k}', rng)
                if k % 50 == 49:
                    b.update(f'{name} step {k}: update')
            b.unload(name, True)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    seen = ', '.join(f'{v} {k.replace("_", " ")}' for k, v in s.seen.items())
    finish(True, f'OK: {steps} steps on {len(MAPS)} maps ({seen}): the port matched the original')


if __name__ == '__main__':
    main()
