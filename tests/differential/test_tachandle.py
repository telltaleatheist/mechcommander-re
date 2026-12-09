"""TacticalMap::SetDisplayType (0x744e10) and handleEvent (0x742600) (MC1-208, docs/tacmap.md) against the original x86:
the real functions on both sides, on the maps test_tacinit.py makes (its heaps, fonts, application, screen, art).

    .venv/bin/python tests/differential/test_tachandle.py [seed]

Each case makes a map as test_tacinit.py does, then on both sides: SetDisplayType with every type (0 to 3, and 4, 7
and -1, which only draw), each compared in full (the map's words, ports' pixels, children, the application's log,
the screen's pixels); then random events (every kind the map reads: a left down, left up, the timer's 1, 4, 5 and
other words, zoom in and out, and others) at points in and around each of its rectangles, in each display type, with
the map's blink and click words, the grabbed object and the focused chat input set: the map and children as above,
the application's grabbed object and timers, the interface's order words, the camera's changeTarget calls and
position (a main holder, pane and camera stood in for on both sides), and the samples and draws logged.

Not reached: the video window's pilot (the radio message's stop and delete), SetID's own work (the map shows no
object) and TogglePalette's pushed palette buttons are compared as words only.
"""
import atexit
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_tacinit import G, Init, TAC_SIZE  # noqa: E402
from test_widgets import Fail, u  # noqa: E402

I32 = ctypes.c_int32
THE_INTERFACE, MAIN_HOLDER, GAME_MAP, MAP_BLOCKS, LAND = 0x007ab1dc, 0x007f0924, 0x00807fd8, 0x00809ee0, 0x00809f64
HANDLE_EVENT, SET_DISPLAY_TYPE, PLAY_SAMPLE, ADD_TIMER, REMOVE_TIMERS = 0x00742600, 0x00744e10, 0x0073a6f0, 0x00615530, 0x00615640
HOLDER_VTABLE, AOBJ_VTABLE, CAMERA_VTABLE = 0x007803e4, 0x0077add4, 0x0078069c
EVENTS = [1, 1, 1, 1, 4, 4, 4, 4, 0x13, 0x13, 0x13, 0x13, 0x1a, 0x1b, 7, 3, 6, 9, 0x11]
TIMER_WORDS = [1, 1, 4, 4, 5, 5, 0, 2, 7]
SIGNATURES = {
    'probe_th_env': ([I32], None), 'probe_th_unhook': ([], None), 'probe_th_poke': ([I32, I32, I32, I32, I32, I32], None),
    'probe_th_display': ([I32], None), 'probe_th_event': ([I32, I32, I32, I32], None),
    'probe_th_state': ([ctypes.POINTER(I32)], None), 'probe_th_taller': ([I32, I32], None),
}


class Handle(Init):
    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        atexit.register(p.probe_th_unhook)  # the seams (tacticalMapHooks.sound) let go at exit

        def stand(fn, pop):
            addr = o.code(b'\xc3')
            o.stub_function(addr, fn, pop)
            return addr

        def vtable(base, slots, over):
            vt = o.alloc(4 * slots)
            o.write(vt, o.read(base, 4 * slots))
            for off, addr in over.items():
                o.u32(vt + off, addr)
            return vt

        self.iface = o.alloc(0x200)
        o.u32(THE_INTERFACE, self.iface)
        self.camera = o.alloc(0x200)
        o.u32(self.camera, vtable(CAMERA_VTABLE, 0x10, {0x20: stand(
            lambda o_: self.log.extend([0x7420, int(o_.arg(0) != 0), s32(o_.arg(1))]) or 0, 8)}))
        self.pane = o.alloc(0x500)
        o.u32(self.pane, vtable(AOBJ_VTABLE, 0x48, {0x100: stand(lambda o_: self.camera, 0)}))
        self.holder = o.alloc(0x500)
        o.u32(self.holder, vtable(HOLDER_VTABLE, 0x60, {0x154: stand(lambda o_: self.pane, 0)}))
        o.u32(MAIN_HOLDER, self.holder)
        for at in (GAME_MAP, MAP_BLOCKS, LAND):  # (a map with no rows: tacMapToWorld's elevation is 0)
            o.u32(at, o.alloc(0x100))
        o.stub_function(PLAY_SAMPLE, lambda o_: self.log.extend([PLAY_SAMPLE, s32(o_.arg(0))]) or 0, 0x14)
        self.ops = 0

    def port_extras(self):
        out = (I32 * 18)()
        self.probe.probe_th_state(out)
        return list(out[:18])

    def orig_extras(self, a):
        o = self.o
        return [s32(o.r32(self.iface + 0xa0)), s32(o.r32(self.iface + 0x18)),
                *struct.unpack('<3i', o.read(self.camera + 0xbc, 12)), *struct.unpack('<12i', o.read(a + 0x4dc, 0x30)), int(o.r32(self.app + 0xaa4) != 0)]

    def check(self, a, what):
        self.walk()
        self.compare(what)
        got, want = self.port_extras(), self.orig_extras(a)
        if got != want:
            self.fail(f'{what}: the interface words and the camera: port {got}, original {want}')
        self.ops += 1

    def display(self, a, type_, what):
        self.probe.probe_th_display(type_)
        self.o.call(SET_DISPLAY_TYPE, ecx=a, stack_args=(u(type_),))
        self.check(a, f'{what}: SetDisplayType({type_})')

    def fill(self, a, times):
        # A canvas three times as tall in both text views (the briefing at +0x740, the salvage text at +0x73c), so a
        # click on the scroll bar moves something.
        o = self.o
        for which, off in ((0, 0x740), (1, 0x73c)):
            view = o.r32(a + off)
            self.probe.probe_th_taller(which, times)
            o.u32(o.r32(view + 0x498) + 8, times * s32(o.r32(view + 0x10)))

    def case(self, r, *args):
        super().case(r, *args)
        o, p = self.o, self.probe
        a = self.made[-1]
        scroll = r.choice([5, 10, 33, 100])
        p.probe_th_env(scroll)
        o.write(self.iface + 0xae, struct.pack('<h', scroll))
        o.write(self.iface + 0xa0, bytes(8))
        o.write(self.camera + 0xbc, bytes(12))
        for t in r.sample([0, 1, 2, 3, 4, 7, -1, 3, 2, 1, 0], 11):
            self.display(a, t, f'case {self.cases - 1}')
        for _ in range(220):
            word, blink, grabbed, text = r.choice([-1, 0]), r.choice([-1, 0]), r.choice([0, 1]), r.choice([0, 1])
            showing, timer = r.choice([-1, -1, 0]), r.choice([0, 0, 7])
            p.probe_th_poke(word, blink, grabbed, text, showing, timer)
            o.call(REMOVE_TIMERS, ecx=self.app, stack_args=(a,))
            o.u32(a + 0x54, u(showing))
            if timer:
                o.call(ADD_TIMER, ecx=self.app, stack_args=(a, 1, timer, 0, 0, 0))
            o.u32(self.app + 0xaa0, a if grabbed else 0)
            chat = o.r32(a + 0x7bc)
            o.u32(self.app + 0xaa4, o.r32(chat + 0x4ac) if text and chat else 0)
            o.u32(a + 0x7c0, u(word))
            o.u32(a + 0x80c, u(blink))
            self.display(a, r.choice([0, 1, 2, 3, 3, 2, 1]), f'case {self.cases - 1}')
            gx, gy = s32(self.vcall(a, 'globalX')), s32(self.vcall(a, 'globalY'))
            rects = [struct.unpack('<4i', o.read(a + off, 16)) for off in (0x4ac, 0x4bc, 0x4cc, 0x4dc, 0x4ec, 0x4fc)]
            left, top, right, bottom = r.choice(rects)
            kind = r.choice(EVENTS)
            x = r.choice([left - 1, left, (left + right) // 2, right - 1, right, r.randrange(-5, 210), r.randrange(0x8d, 0xa0)]) + gx
            y = r.choice([top - 1, top, (top + bottom) // 2, bottom - 1, bottom, r.randrange(-5, 260),
                          0xe0, 0xe1, 0xdf, 0x1b, 0x1c, r.randrange(0, 0x1c)]) + gy
            if kind == 4 and grabbed and r.random() < 0.6:  # (the click-up on the tab bar's corner)
                x, y = r.choice([0x8b, 0x8c, 0x8d, 0x90]) + gx, r.choice([0x1b, 0x1c, 0, 5]) + gy
            if kind == 1 and r.random() < 0.4:  # (a click on the scroll bar)
                bar = rects[5]
                x, y = r.randrange(bar[0], bar[2]) + gx, r.randrange(bar[1], bar[3]) + gy
            param = r.choice(TIMER_WORDS) if kind == 0x13 else r.randrange(0, 9)
            event = o.alloc(0x28)
            o.u32(event, kind)
            o.u32(event + 0x14, u(x))
            o.u32(event + 0x18, u(y))
            o.u32(event + 0x1c, u(param))
            self.fill(a, 3)
            p.probe_th_event(kind, x, y, param)
            o.call(HANDLE_EVENT, ecx=a, stack_args=(event,))
            self.fill(a, 1)
            self.check(a, f'case {self.cases - 1}: event {kind:#x} at ({x - gx}, {y - gy}) word {param}, type '
                       f'{s32(o.r32(a + 0x7c4))}, grabbed {grabbed}, blink {blink}, text {text}')


def main():
    r = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 208)
    t = Handle()
    try:
        for side, blocks, meters, alignment, network, only45 in [
                (6, 5, 11.0, 1, 0, 0), (7, 4, 7.5, -1, 0, 1), (5, 6, 3.25, 1, 1, 0), (6, 4, 21.5, -1, 1, 1),
                (4, 3, 0.5, -1, 1, 0), (5, 4, 4.0, 1, 0, 1)]:
            t.case(r, side, blocks, meters, alignment, network, only45)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    finish(True, f'OK: TacticalMap::SetDisplayType and handleEvent, {t.cases} maps, {t.ops} comparisons, against the original')


if __name__ == '__main__':
    main()
