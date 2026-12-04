"""The start-up animation (aStartupWindow, never made in the game; docs/gui.md, "The start-up animation") against
the original x86, on test_widget_boxes.py's heaps, fonts (the line font) and art.pak, with sound.py's SoundSystem
and DirectSound on both sides.

    .venv/bin/python tests/differential/test_startup_window.py [runs] [seed]

A 640 by 480 screen. A SoundSystem made by its init on both, 0x22 sound bites (WAV images), the sound and music on,
no mission. Each of `runs` (default 6) runs seeds the C library's rand the same on both, makes the window (the whole
screen, or a smaller one at a place: doStatic's rows are still the screen's from its top left), reads its three
shape tables (art.pak's packets 0x2d to 0x2f, compared byte for byte), then shows it display by display through
the whole script and on into the static (0xd0 displays), the clock 33 ms on each and most times the sounds come to their end: sometimes with the sound system
taken away for a few displays (only the step counts on), the step set back or on (setState), doStatic and
endStatic called by themselves, hidden, and moved. After each call: every object (aObject's fields and the window's:
its tables there, step, pen and satellite), the globals (satPos, noiseSample, the line font's scale and scaled), the
screen's pixels, the SoundSystem's fields and channels, the DirectSound calls; the heaps every 16 displays and at
the end, after its destroy.

Left out: what reads past the rebuild's memory in the original, guarded in the port (FIX (A), checked by
gui_startup_guards in mcgtests): a display or destroy before setup (shape tables null or never set) and doStatic on
a window bigger than the screen (its rows copied past the screen's pixels). docs/fixes.md.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_widgets as tw  # noqa: E402

tw.W, tw.H = 640, 480  # before test_widget_boxes reads them
import test_widget_boxes as wb  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from sound import Both, System, bits, wav  # noqa: E402
from test_widgets import CLASSES, Fail, u  # noqa: E402

I32, P, U8 = ctypes.c_int32, ctypes.c_void_p, ctypes.c_uint8
STARTUP = 29
VTABLE, SIZE, CTOR = 0x0077be18, 0x4c8, 0x0061b940
SETUP, SET_STATE, DO_STATIC, END_STATIC = 123, 124, 125, 126
wb.CALLS.update({SETUP: (0x0061d4a0, '', 'r'), SET_STATE: (0x0061ba50, 'a'), DO_STATIC: (0x0061bb00, ''),
                 END_STATIC: (0x0061bbf0, '')})
SAT_POS, NOISE_SAMPLE, LINE_FONT = 0x007ab230, 0x007ab29c, 0x007aa824
SEEK_PACKET, PACKET_SIZE, ART_FILE = 0x0064d430, 0x0064d540, tw.ART_FILE
SOUND_SYSTEM = 0x00809454
USE_SOUND, USE_MUSIC, START_MUSIC, FRAME = 0x007a5460, 0x007a2f10, 0x00809410, 0x00794730
RAND_SEED = 0x007a7074
DISPLAYS = 0xd0

SIGNATURES = {
    'probe_sw_globals': ([ctypes.POINTER(I32)], I32),
    'probe_sw_table': ([I32, I32, ctypes.POINTER(U8), I32], I32),
    'probe_sw_sound': ([I32], None),
}


class Startup(wb.Boxes):
    def __init__(self):
        super().__init__()
        while len(CLASSES) < STARTUP:
            CLASSES.append((f'unused{len(CLASSES)}', -len(CLASSES), 0, None))
        CLASSES.append(('aStartupWindow', VTABLE, SIZE, CTOR))
        self.vtables = {c[1]: k for k, c in enumerate(CLASSES)}
        o, p = self.o, self.probe
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        self.seen.update(displays=0, static=0, silent=0, sounds=0)
        # The sound: its stand-ins on this emulator, a fresh renderer, then a SoundSystem on both.
        self.snd = Both(o, p)
        self.snd.reset()
        self.ss = System(self.snd)
        rng = random.Random(69)
        self.ss.bites([wav(22050, 1 + i % 2, 8 * (1 + i % 2), 200 + 53 * i, seed=i) for i in range(0x22)],
                      [rng.choice((1.0, 0.5, 0.75)) for _ in range(0x22)])
        self.ss.set(0x1f8, 2800.0)
        for addr, v in ((USE_SOUND, 1), (USE_MUSIC, 1), (START_MUSIC, 1), (FRAME, bits(0.1))):
            self.snd.set_global(addr, v)
        self.clock = 0
        self.snd.traces()
        # Each packet's size, from the original's art.pak.
        pak = o.r32(ART_FILE)
        self.sizes = []
        for packet in (0x2d, 0x2e, 0x2f):
            if s32(o.call(SEEK_PACKET, ecx=pak, stack_args=(packet,))) != 0:
                raise SystemExit(f'FAIL: art.pak has no packet {packet:#x}')
            self.sizes.append(o.call(PACKET_SIZE, ecx=pak))

    def check(self, what, port, orig):
        if port != orig:
            at = next((k for k in range(min(len(port), len(orig))) if port[k] != orig[k]), min(len(port), len(orig)))
            self.fail(f'{what} differ at {at}: port {port[max(at - 4, 0):at + 8]}, original {orig[max(at - 4, 0):at + 8]}')

    def orig_state(self, a):
        v = super().orig_state(a)
        if self.cls(a) == STARTUP:
            r32 = lambda off: s32(self.o.r32(a + off))  # noqa: E731
            v += [int(self.o.r32(a + off) != 0) for off in (0x4ac, 0x4b0, 0x4b4)]
            v += [r32(off) for off in (0x4b8, 0x4bc, 0x4c0, 0x4c4)]
        return v

    def compare_all(self, what, heaps=False):
        self.compare(what, heaps=heaps)
        o = self.o
        out = (I32 * 32)()
        n = self.probe.probe_sw_globals(out)
        lf = o.r32(LINE_FONT)
        orig = list(struct.unpack('<25i', o.read(SAT_POS, 24 * 4) + o.read(NOISE_SAMPLE, 4)))
        orig += [s32(o.r32(lf + 0x10)), s32(o.r32(lf + 0x18))]
        self.check(f'{what}: satPos, noiseSample and the line font', list(out[:n]), orig)
        pt, ot = self.snd.traces()
        self.check(f'{what}: the DirectSound calls', pt, ot)
        self.seen['sounds'] += sum(1 for m in ot if m[0] == 0x30)
        pf, of = self.ss.fields()
        self.check(f'{what}: the SoundSystem\'s fields', pf, of)
        for ch in range(18):
            pc, oc = self.snd.channel_fields(ch)
            self.check(f'{what}: channel {ch}', pc, oc)

    def tables(self, i, a, what):
        o = self.o
        for k, (off, n) in enumerate(zip((0x4ac, 0x4b0, 0x4b4), self.sizes)):
            buf = (U8 * n)()
            there = self.probe.probe_sw_table(i, k, buf, n)
            t = o.r32(a + off)
            if there != int(t != 0):
                self.fail(f'{what}: table {k}: port {there}, original {t:#x}')
            if t and bytes(buf) != o.read(t, n):
                self.fail(f'{what}: table {k}\'s bytes differ')

    def sound(self, on):
        """The sound system taken away or given back on both."""
        self.probe.probe_sw_sound(on)
        self.o.u32(SOUND_SYSTEM, self.ss.orig if on else 0)

    def advance(self):
        self.clock += 33
        self.snd.time(self.clock)


def run(t, r, n):
    seed = r.randrange(1 << 31)
    t.snd.set_global(RAND_SEED, seed)
    if n % 3 == 0:
        x, y, w, h = 0, 0, 640, 480
    else:
        w, h = r.randrange(100, 641), r.randrange(60, 481)
        x, y = r.randrange(0, 641 - w), r.randrange(0, 481 - h)
    k = t.make(STARTUP, x, y, w, h, None, False, False)
    a = t.made[k]
    i = t.index(a)
    what = f'run {n} ({x}, {y}, {w}, {h}, seed {seed})'
    t.op(SETUP, i, what=f'{what}: setup')
    t.compare_all(f'{what}: setup', heaps=True)
    t.tables(i, a, what)
    silent = 0
    for d in range(DISPLAYS):
        step = s32(t.o.r32(a + 0x4b8))
        at = f'{what}: display {d} (step {step:#x})'
        roll = r.random()
        if silent:
            silent -= 1
            if not silent:
                t.sound(1)
        elif roll < 0.02 and step < 0xa0:
            silent = r.randrange(1, 6)
            t.sound(0)
            t.seen['silent'] += 1
        elif roll < 0.04:
            back = max(step - r.randrange(1, 30), 0) if r.random() < 0.7 else step + r.randrange(1, 12)
            t.op(SET_STATE, i, back, what=f'{at}: setState({back:#x})')
            t.compare_all(f'{at}: setState({back:#x})')
        elif roll < 0.05:
            t.op(DO_STATIC, i, what=f'{at}: doStatic')
            t.compare_all(f'{at}: doStatic')
            t.seen['static'] += 1
        elif roll < 0.06:
            t.op(END_STATIC, i, what=f'{at}: endStatic')
            t.compare_all(f'{at}: endStatic')
        elif roll < 0.065:
            show = r.randrange(2)
            t.op(4, i, show, what=f'{at}: ShowGUIWindow({show})')
            t.compare_all(f'{at}: ShowGUIWindow({show})')
        t.advance()
        if r.random() < 0.6:  # the sounds playing come to their end (else a sound still playing isn't played again)
            for ch in range(1, 14):
                t.snd.end_sound(ch)
        t.op(59, i, what=at)
        t.seen['displays'] += 1
        t.compare_all(at, heaps=d % 16 == 15)
    if silent:
        t.sound(1)
    t.op(99, i, what=f'{what}: destroy')
    t.made[k] = 0
    t.probe.probe_wg_forget(k)
    t.walk()
    t.compare_all(f'{what}: destroyed', heaps=True)


def main():
    runs = int(sys.argv[1]) if len(sys.argv) > 1 else 6
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 69)
    t = Startup()
    try:
        for n in range(runs):
            run(t, r, n)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the start-up animation, {runs} runs, {s["displays"]} displays ({s["sounds"]} sounds played, '
                 f'{s["silent"]} stretches with no sound system, {s["static"]} doStatic calls by themselves, '
                 f'{s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
