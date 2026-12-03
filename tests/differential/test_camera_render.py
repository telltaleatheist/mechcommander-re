"""Camera::render against the original x86 (docs/camera.md, "Drawing a frame"): on three maps, frames drawn through
the camera's own render, in the screen's pane and in a view window's (a smaller pane: the camera's sizes and its
projection's sin and cos redone), at both zooms (every sprite frame let go when it changes), with the camera circle
(the window's object's point, or none), the paused and asked screens (darkened, pause.shp and asked.shp read from
ART.FST into the object cache the first time) and a frame drawn again (gRestartRender). Compared after each: the
screen's pixels, the camera's fields, the draw list, the craters' and objects' renders (stood in for on both sides:
step 5's), lastZoom, currentScaleFactor, MaxObjectsDrawn, dumpedRecent, the pane put back and the shapes loaded.
The original's draw list is stood in for (drawing.py), so its sort and draw are counted, not run: no grid lines.

    .venv/bin/python tests/differential/test_camera_render.py
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from drawing import HEIGHT, WIDTH, WINDOW_AT, Drawing  # noqa: E402
from fastfiles import FAST_FILES, FF_INIT, MAX_FAST_FILES, archives  # noqa: E402
from heaps import OBJECT_CACHE  # noqa: E402
from original import finish  # noqa: E402
from terrain import HEAP_CTOR, HEAP_INIT, I32, P, U32, Fail, f32, s32  # noqa: E402

MAPS = ('Achilles', 'Bakwoods', 'm0506')

CAM_RENDER = 0x006af420
CRATER_RENDER, OBJECT_RENDER = 0x006b4580, 0x0068e520
POOL_RESET, LIST_RESET, LIST_SORT, LIST_DRAW = 0x006b19a0, 0x006b17b0, 0x006b16e0, 0x006b1610
CRATER_MANAGER, OBJECT_LIST, SPRITE_MANAGER = 0x007f09b4, 0x007e3718, 0x007d871c
RESTART_RENDER, DUMPED_RECENT, SCREEN_PORT, ART_PATH = 0x007d8714, 0x007d8718, 0x007aa7d0, 0x007ab080
GAME_PAUSED, GAME_ASKED, DRAW_CIRCLE = 0x007ab160, 0x007ab164, 0x007f092c
PAUSE_SHAPE, ASKED_SHAPE, SCALE_FACTOR, LAST_ZOOM = 0x007f0930, 0x007f0934, 0x007f093c, 0x007f0940
MAX_DRAWN, GLOBAL_PANE, GLOBAL_WINDOW = 0x007f0954, 0x007f09c8, 0x007f09cc
OBJECT_CACHE_SIZE = 0x200000
# The view window's pane (the port's probePanes[1]): inside the screen.
PANE2 = (40, 30, WIDTH - 41, HEIGHT - 61)


class CameraRender(Drawing):
    def __init__(self, rng):
        super().__init__(rng)
        o, p = self.o, self.probe
        p.probe_cr_setup.argtypes, p.probe_cr_setup.restype = [ctypes.c_char_p, P], I32
        p.probe_cr_render.argtypes = [I32] * 8 + [ctypes.POINTER(U32)]
        p.probe_cr_render.restype = None
        p.probe_heap_new.restype = P
        p.probe_heap_init.argtypes, p.probe_heap_init.restype = [P, U32, U32, ctypes.c_char_p], I32
        p.probe_heap_next_address.argtypes = [U32]
        # The object cache, next in the region on both sides.
        at = self.next_reserve
        cache = o.alloc(0x40)
        self.call(HEAP_CTOR, ecx=cache)
        a = s32(self.call(HEAP_INIT, ecx=cache, args=(OBJECT_CACHE_SIZE, 0)))
        port_cache = p.probe_heap_new()
        c = p.probe_heap_init(port_cache, at, OBJECT_CACHE_SIZE, None)
        if a != c:
            raise SystemExit(f'FAIL: objectCache init: original {a}, port {c}')
        o.u32(OBJECT_CACHE, cache)
        p.probe_heap_next_address(self.next_reserve)
        self.after_setup = (self.next_reserve,)  # kept over the maps: the shapes stay in it
        # ART.FST in a second fast file slot (the terrain's kept), artPath.
        slots = o.alloc(8)
        o.u32(slots, o.r32(o.r32(FAST_FILES)))
        o.u32(FAST_FILES, slots)
        o.u32(MAX_FAST_FILES, 2)
        fst = str(archives()['ART.FST'])
        o.write(ART_PATH, b'data\\art\\\0')
        a, c = s32(self.call(FF_INIT, args=(self.cstr(fst),))), p.probe_cr_setup(fst.encode(), port_cache)
        if a != c:
            raise SystemExit(f'FAIL: FastFileInit ART.FST: original {a}, port {c}')
        # The stood-in parts: the craters and objects counted, the list's reset, sort and draw.
        self.counts = {'craters': 0, 'objects': 0, 'sorts': 0, 'draws': 0}
        self.restart = 0

        def count(name):
            def f(o):
                self.counts[name] += 1
                if name == 'objects' and self.restart:
                    self.restart = 0
                    o.u32(RESTART_RENDER, 1)
                return 0
            return f
        o.stub_function(CRATER_RENDER, count('craters'), 0)
        o.stub_function(OBJECT_RENDER, count('objects'), 0)
        o.stub_function(LIST_SORT, count('sorts'), 0)
        o.stub_function(LIST_DRAW, count('draws'), 0)
        o.stub_function(POOL_RESET, lambda o: 0, 0)

        def reset(o):
            self.groups[:] = [(0, 1, [])]
            return 0
        o.stub_function(LIST_RESET, reset, 0)
        o.u32(CRATER_MANAGER, o.alloc(0x40))
        o.u32(OBJECT_LIST, o.alloc(0x40))
        o.u32(SPRITE_MANAGER, o.alloc(0x100))  # no frames: dumpALL only sets dumpedRecent
        port = o.alloc(0x20)
        o.u32(port + 0x10, self.opane)
        o.u32(SCREEN_PORT, port)
        # The view window: its pane (vtable +0x24) and its object (+0x4dc), whose vtable +0x38 and +0x3c are taken
        # from the window's +0x4ec and +0x4f0 for the circle's point.
        self.opane2 = o.alloc(20)
        o.write(self.opane2, struct.pack('<Iiiii', o.r32(self.opane), *PANE2))
        p.probe_vfx_pane(1, 0, *PANE2)
        self.owin, vt = o.alloc(0x500), o.alloc(0x100)
        for slot in range(0, 0x100, 4):
            o.stub_import(vt + slot, lambda o: 0, 0)
        o.stub_import(vt + 0x24, lambda o: self.opane2, 0)
        o.u32(self.owin, vt)
        self.oobj, ovt = o.alloc(0x10), o.alloc(0x100)
        for slot in range(0, 0x100, 4):
            o.stub_import(ovt + slot, lambda o: 0, 0)
        o.stub_import(ovt + 0x38, lambda o: 5, 0)
        o.stub_import(ovt + 0x3c, lambda o: 7, 0)
        o.u32(self.oobj, ovt)
        self.seen = {'window': 0, 'circle': 0, 'circle without a point': 0, 'paused': 0, 'asked': 0, 'restarted': 0,
                     'zoom changes': 0, 'sizes redone': 0}

    def frame(self, what, window, has, x, y, circle, paused, asked, restart):
        o, p = self.o, self.probe
        if window:
            o.u32(self.owin + 0x4dc, self.oobj if has else 0)
            o.u32(self.owin + 0x4ec, (x + 5) & 0xffffffff)
            o.u32(self.owin + 0x4f0, (y + 7) & 0xffffffff)
        o.u32(self.camera + 0xdc, self.owin if window else 0)
        o.u32(DRAW_CIRCLE, circle)
        o.u32(GAME_PAUSED, paused)
        o.u32(GAME_ASKED, asked)
        o.u32(DUMPED_RECENT, 0)
        o.u32(GLOBAL_PANE, self.opane)
        for k in self.counts:
            self.counts[k] = 0
        self.restart = restart
        zoom_before, width_before = o.r32(LAST_ZOOM), o.r32(self.camera + 0x14)
        self.call(CAM_RENDER, ecx=self.camera)
        out = (U32 * 10)()
        p.probe_cr_render(window, has, x, y, circle, paused, asked, restart, out)
        orig = [self.counts['craters'], self.counts['objects'], o.r32(LAST_ZOOM), o.r32(SCALE_FACTOR),
                o.r32(MAX_DRAWN), o.r32(DUMPED_RECENT), o.r32(RESTART_RENDER), int(o.r32(GLOBAL_PANE) == self.opane2),
                int(o.r32(PAUSE_SHAPE) != 0), int(o.r32(ASKED_SHAPE) != 0)]
        self.check(f'{what}: craters, objects, lastZoom, currentScaleFactor, MaxObjectsDrawn, dumpedRecent, '
                   f'gRestartRender, the window\'s pane left, the shapes loaded', orig, list(out))
        if self.counts['sorts'] != 1 or self.counts['draws'] != 1:
            raise Fail(f'{what}: the original sorted {self.counts["sorts"]} and drew {self.counts["draws"]} times')
        a, c = o.read(WINDOW_AT, WIDTH * HEIGHT), self.pbuf.raw
        if a != c:
            k = next(i for i in range(len(a)) if a[i] != c[i])
            diff = sum(1 for i in range(len(a)) if a[i] != c[i])
            raise Fail(f'{what}: the screen differs at ({k % WIDTH}, {k // WIDTH}): original {a[k]}, port {c[k]} '
                       f'({diff} pixels)')
        # The window's pointer is compared as set or not (drawing.py's CAMERA_POINTERS).
        self.compare_camera(f'{what}: the camera after render', True)
        self.compare_list(what)
        self.compare_window(f'{what}: after render')
        self.seen['window'] += window
        self.seen['circle'] += circle and has
        self.seen['circle without a point'] += circle and not has
        self.seen['paused'] += paused
        self.seen['asked'] += asked
        self.seen['restarted'] += restart
        self.seen['zoom changes'] += o.r32(LAST_ZOOM) != zoom_before
        self.seen['sizes redone'] += o.r32(self.camera + 0x14) != width_before


def camera(b, name, rng, frames):
    h = b.half()
    b.world(revealed=1)
    b.new_camera(scale=100)
    b.new_window(f'{name}')
    for k in range(frames):
        what = f'{name} frame {k}'
        if rng.random() < 0.15:
            b.set_camera(scale=rng.choice((1, 100)))
        x, y = rng.uniform(-0.8 * h, 0.8 * h), rng.uniform(-0.8 * h, 0.8 * h)
        b.set_position(what, f32(x), f32(y), f32(rng.uniform(-50, 400)))
        b.update(what)
        window = int(rng.random() < 0.5)
        has = int(window and rng.random() < 0.8)
        # With no window the original reads the circle's object through address 0x4dc (a fault): not drawn then.
        circle = int(window and rng.random() < 0.6)
        px, py = rng.randrange(-40, WIDTH + 40), rng.randrange(-40, HEIGHT + 40)
        paused = int(rng.random() < 0.08)
        asked = int(rng.random() < 0.08)
        restart = int(rng.random() < 0.1)
        b.frame(what, window, has, px, py, circle, paused, asked, restart)


def main():
    rng = random.Random(4810)
    try:
        b = CameraRender(rng)
        done = 0
        for name in MAPS:
            r = b.load(name)
            if r == 0:
                camera(b, name, rng, 60)
            b.unload(name, r == 0)
            done += 1
    except Fail as e:
        finish(False, f'FAIL: {e}')
    finish(True, f'{done} maps, {b.calls} calls into the original, frames seen {b.seen} ({b.height_aligned} heights '
                 f'within 1e-5, not bit for bit): the port matched the original')


if __name__ == '__main__':
    main()
