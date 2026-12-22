"""The repair screen's own screen (logistics\\logrep.cpp, docs/logistics.md, L22): RepairScreen's init, drawBackground,
ShowGUIWindow, display (the resource points and the clock), handleEvent (the hover tips and pictures, the clicks, the keys, the
timer) and destroy against the original x86 running the real functions, on test_logistics_briefscreen.py's world. The calls the
screen makes into the mech lab's inventory screen, the other screens' set-ups, the exit routine, the cheat codes and the sounds
are logged on both sides. The lists, selection and blocks are in test_logistics_replists.py.

    python3 -I tests/differential/test_logistics_repscreen.py [rounds] [seed]
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_brief as tbr  # noqa: E402
import test_logistics_briefscreen as tbs  # noqa: E402
import test_widgets as tw  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_logistics_panes import LOBJ_NEW  # noqa: E402
from test_widgets import Fail, u  # noqa: E402

I32, S = ctypes.c_int32, ctypes.c_char_p
SCREEN_VTABLE = 0x00783048
DESTROY = 0x007075e0
INIT, DRAW_BG, SHOW, HANDLE, DELETE, DISPLAY = 0x00707410, 0x007082d0, 0x00708c60, 0x007083a0, 0x006f0350, 0x00708ca0
MOUSE_DOWN, BLINK = 0x0080867c, 0x00808678
RES_STATE = 0x007ab1e0
EXTERNALS = {  # address: (log code, arguments, what it pops)
    0x00709950: (80, 1, 4), 0x00709b20: (81, 2, 8), 0x00709f60: (82, 2, 8), 0x0070a230: (83, 2, 8), 0x0070a500: (84, 2, 8),
    0x00709de0: (85, 0, 0), 0x0070a8f0: (86, 0, 0), 0x0070aaa0: (87, 0, 0), 0x0070a7c0: (88, 0, 0), 0x006f3dc0: (72, 1, 4), 0x006f3780: (73, 1, 4),
}
SIGS = {
    'probe_rep_hooks': ([], None), 'probe_rep_hover': ([I32, S], None), 'probe_rep_make': ([], None),
    'probe_rep_call': ([I32, I32], None), 'probe_rep_event': ([I32] * 6, None), 'probe_rep_misc': ([I32, I32], None),
    'probe_rep_dump': ([ctypes.POINTER(I32)], I32), 'probe_rep_pixels': ([S], I32), 'probe_rep_free': ([], None),
    'probe_rep_display': ([I32, I32], None),
}
RECTS = ((2, 2, 0xd1, 0xd), (2, 0x10, 0xd1, 0x21), (2, 0x22, 0xd1, 0x33), (2, 0x34, 0xd1, 0x45), (2, 0x46, 0xd1, 0x57),
         (0x20c, 2, 0x24d, 0xd), (0x19b, 4, 0x24a, 0xf), (0xc6, 0x66, 0xd1, 0x95), (0xc6, 0x97, 0xd1, 0xef),
         (0xc6, 0xf1, 0xd1, 0x140), (0xc6, 0x141, 0xcf, 0x17c), (7, 0x6a, 0xb3, 0x178), (0x270, 0x10, 0x27d, 0x1dd),
         (0xd3, 0x10, 0x270, 0x1dd), (2, 0x34, 0xd1, 0x45), (2, 0x22, 0xd1, 0x32), (2, 0x10, 0xd1, 0x21), (0xc2, 0x67, 0xd1, 0x95),
         (0xc2, 0x96, 0xd1, 0xf1), (0xc2, 0xf2, 0xd1, 0x140), (0xc2, 0x141, 0xd1, 0x17c))


def edge_point(r):
    """A point on or one off the edge of one of the screen's rectangles."""
    left, top, right, bottom = r.choice(RECTS)
    x = r.choice((left - 1, left, right - 1, right, r.randrange(left, right)))
    y = r.choice((top - 1, top, bottom - 1, bottom, r.randrange(top, bottom)))
    return x, y


class Purchase(tbs.Screen):
    def __init__(self):
        super().__init__()
        o, p, lg = self.o, self.probe, self.logistics
        for name, (args, res) in SIGS.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        art = Path(self.art_dir.name)
        made = random.Random(257)
        for name, (w, h) in (('lsrbk00', (0x280, 0x1e0)), ('lsrbk01', (0x1aa, 0x1cc))):
            self.tga(art / 'logart' / f'{name}.tga', w, h, made)
        for at, (code, n, pops) in EXTERNALS.items():
            self.external(at, code, n, pops)

        def strtime(o_):  # __strtime: "hh:mm:ss" into the buffer, which it returns
            o_.write(o_.arg(0), b'12:34:56\0')
            return o_.arg(0)
        o.stub_function(0x00761fe8, strtime, 0)
        for k, off in enumerate((0x1150, 0x1154, 0x1160, 0x1100, 0x1104)):
            port = self.new_lport()
            o.call(tbr.LPORT_INIT, ecx=port, stack_args=(40, 12, u(-1)))
            pixels = bytes(made.randrange(1, 256) for _ in range(40 * 12))
            o.write(o.r32(o.r32(port + 0xc)), pixels)
            o.u32(lg + off, port)
            p.probe_rep_hover(k, pixels)
        p.probe_rep_hooks()
        self.seen.update(displays=0, screens=0, hovers=0, clicks=0, keys=0, timers=0, events=0, backgrounds=0, shows=0, setups=0, others=0, corners=0)

    def memory(self, pair, address, size):
        return super().memory(pair, address, size)

    def make_repair(self):
        o = self.o
        scr = o.call(LOBJ_NEW, stack_args=(0x4d4,))
        o.call(tw.OBJ_CTOR, ecx=scr)
        o.u32(scr, SCREEN_VTABLE)
        o.write(scr + 0x4bc, bytes(0x4d4 - 0x4bc))
        o.u32(MOUSE_DOWN, 0)
        o.u32(BLINK, 0)
        self.fs = scr
        o.call(INIT, ecx=scr)
        self.saved_current = o.r32(self.logistics + 0x4b4)
        o.u32(self.logistics + 0x4b4, scr)
        self.probe.probe_rep_make()
        self.cmp_repair('init', heap=True)

    def cmp_repair(self, what, heap=False):
        o, p = self.o, self.probe
        out = (I32 * 8192)()
        n = p.probe_s12_log(out, 8192)
        got, want = list(out[:n]), self.l12log
        self.l12log = []
        for code, name in ((81, 'setups'), (82, 'setups'), (83, 'setups'), (84, 'setups'), (62, 'others'), (63, 'others'),
                           (65, 'others'), (64, 'others'), (72, 'others')):
            self.seen[name] += got.count(code)
        if got != want:
            k = next((j for j in range(min(len(got), len(want))) if got[j] != want[j]), min(len(got), len(want)))
            self.fail(f'{what}: the calls differ at {k}: port {got[max(0, k - 6):k + 6]}, original {want[max(0, k - 6):k + 6]}')
        n = p.probe_bs_log(out, 8192, 1)
        got, want = list(out[:n]), self.blog
        self.blog = []
        if got != want:
            self.fail(f'{what}: the sounds differ: port {got[:12]}, original {want[:12]}')
        fs, lg = self.fs, self.logistics
        r = lambda a: s32(o.r32(a))  # noqa: E731
        want = [r(fs + 0x54), r(fs + 0x4bc), r(fs + 0x4c0), r(fs + 0x470), r(MOUSE_DOWN), r(BLINK), r(tbs.RESOURCE), r(lg + 0x490)]
        want += [int(o.r32(fs + off) != 0) for off in (0x4cc, 0x4d0)]
        for off in (0x4c4, 0x4c8):
            pane = o.r32(fs + off)
            want.append(int(pane != 0))
            if pane:
                want += [r(pane + 0xc), r(pane + 0x10), r(pane + 0x14), r(pane + 0x18), r(pane + 0x54), int(o.r32(pane + 0x474) == fs)]
        n = p.probe_rep_dump(out)
        got = list(out[:n])
        if got != want:
            k = next((j for j in range(min(len(got), len(want))) if got[j] != want[j]), 0)
            self.fail(f'{what}: the state differs at {k}: port {got}, original {want}')
        buf = ctypes.create_string_buffer(0x280 * 0x1e0 + 16)
        n = p.probe_rep_pixels(buf)
        got = None if n < 0 else buf.raw[:n]
        want = self.orig_pixels(fs)
        if got != want:
            k = next((j for j in range(min(len(got or b''), len(want or b''))) if got[j] != want[j]), None)
            bad = [j for j in range(min(len(got or b''), len(want or b''))) if got[j] != want[j]]
            box = (min(j % 640 for j in bad), min(j // 640 for j in bad), max(j % 640 for j in bad), max(j // 640 for j in bad)) if bad else None
            self.fail(f'{what}: the pixels differ at {k} ({len(bad)} bytes in {box}): port {None if got is None else len(got)} bytes, original '
                      f'{None if want is None else len(want)}')
        text = ctypes.create_string_buffer(0x200)
        p.probe_s12_ticker(text)
        want = o.read(self.ticker + 0x4bc, 0x100).split(b'\0')[0]
        if text.value != want:
            self.fail(f'{what}: the ticker reads {text.value!r}, the original {want!r}')
        if heap:
            self.compare_heap(self.lheap, 'logisticsHeap', what)

    def evp(self, typ, x, y, key=0, w=0, scan=0):
        o = self.o
        ev = o.alloc(0x30)
        o.write(ev, bytes(0x30))
        o.u32(ev, typ)
        o.write(ev + 0xe, bytes([key]))
        o.write(ev + 0x10, struct.pack('<h', scan))
        o.u32(ev + 0x14, u(x))
        o.u32(ev + 0x18, u(y))
        o.u32(ev + 0x1c, w)
        o.call(HANDLE, ecx=self.fs, stack_args=(ev,))
        self.probe.probe_rep_event(typ, x, y, key, w, scan)
        self.seen['events'] += 1

    def misc_p(self, what, value, addr):
        self.o.u32(addr, value & 0xffffffff)
        self.probe.probe_rep_misc(what, value)

    def corners(self, r):
        o, p = self.o, self.probe
        self.mp_world(False, 0, 1, b'Alpha', r)
        self.misc_p(0, 0, self.logistics + 0x490)
        self.make_repair()
        for on in (0, 1):  # another screen on, then this one
            o.u32(self.logistics + 0x4b4, self.fs if on else self.saved_current)
            p.probe_rep_misc(5, on)
            for typ, x, y, key, w, scan in ((7, 0x20, 0x38, 0, 0, 0), (1, 0x20, 0x38, 0, 0, 0), (4, 0x20, 0x38, 0, 0, 0), (1, 0xc8, 0x70, 0, 0, 0),
                                            (8, 5, 5, 0x41, 0, 0x1c), (0x13, 5, 5, 0, 6, 0), (0x13, 5, 5, 0, 6, 0)):
                self.evp(typ, x, y, key, w, scan)
                self.cmp_repair(f'corners: event {typ:#x} at {x:#x}, {y:#x}, this screen on: {on}')
        for keys in ((), (0x11,), (0x12,), (0x11, 0x12)):
            self.keys = set(keys)
            for vk in (0x11, 0x12):
                p.probe_bs_set(8, vk, int(vk in self.keys))
                p.probe_s12_misc(9, vk)
            for key in (0xbb, 0x41):
                self.evp(9, 5, 5, key)
                self.cmp_repair(f'corners: key {key:#x} with {keys} down')
        self.keys = set()
        for vk in (0x11, 0x12):
            p.probe_bs_set(8, vk, 0)
            p.probe_s12_misc(9, vk)
        for k in range(2):  # the second finds every part gone
            o.call(DESTROY, ecx=self.fs)
            p.probe_rep_call(2, 0)
            self.cmp_repair(f'corners: destroy {k + 1}', heap=True)
        self.end('corners')
        self.seen['corners'] += 1

    def end(self, what):
        o = self.o
        o.call(DELETE, ecx=self.fs, stack_args=(1,))
        self.probe.probe_rep_free()
        o.u32(self.logistics + 0x4b4, self.saved_current)
        self.compare_heap(self.lheap, 'logisticsHeap', f'{what}: the screen freed')
        o.u32(tbs.MPLAYER, 0)
        self.probe.probe_s12_mp(0, 0, 0, b'', 0)

    def step_p(self, r, rnd, k):
        o, p = self.o, self.probe
        what = f'round {rnd} step {k}'
        roll = r.random()
        if roll < 0.06:
            o.call(DRAW_BG, ecx=self.fs)
            p.probe_rep_call(0, 0)
            self.seen['backgrounds'] += 1
        elif roll < 0.1:
            v = r.choice((0, -1))
            o.call(SHOW, ecx=self.fs, stack_args=(u(v),))
            p.probe_rep_call(1, v)
            self.seen['shows'] += 1
        elif roll < 0.18:
            self.misc_p(0, r.randrange(4), self.logistics + 0x490)
        elif roll < 0.22:
            self.misc_p(3, r.choice((0, 500, 100000)), tbs.RESOURCE)
        elif roll < 0.28:
            self.keys = set(r.sample((0x11, 0x12), r.choice((0, 1, 2, 2))))
            for vk in (0x11, 0x12):
                p.probe_bs_set(8, vk, int(vk in self.keys))
                p.probe_s12_misc(9, vk)
        elif roll < 0.5:
            x, y = edge_point(r) if r.random() < 0.6 else (r.randrange(0, 0x290), r.randrange(0, 0x1f0))
            self.evp(7, x, y)
            self.seen['hovers'] += 1
        elif roll < 0.8:
            x, y = edge_point(r) if r.random() < 0.7 else (r.randrange(0, 0x290), r.randrange(0, 0x1f0))
            self.evp(1, x, y)
            self.evp(4, x, y)
            self.seen['clicks'] += 1
        elif roll < 0.9:
            key = r.choice((0x1b, 0x41, 0xbb, 0x1b))
            self.evp(r.choice((8, 9)), 5, 5, key, 0, r.choice((0x1c, 0x2a, 0x30)))
            self.seen['keys'] += 1
        elif roll < 0.93:
            self.evp(0x13, 5, 5, 0, r.choice((5, 6, 6)), 0)
            self.seen['timers'] += 1
        else:
            state = r.choice((0, 1, 2))  # 3 and up: the original draws the stack as it was (FIX (A))
            where = r.randrange(5)
            slot = (None, 0x4e8, 0x4e4, 0x4e0, 0x4b8)[where]
            o.u32(RES_STATE, state)
            kept = o.r32(self.logistics + slot) if slot else 0
            if slot:
                o.u32(self.logistics + slot, self.fs)
            o.call(DISPLAY, ecx=self.fs)
            if slot:
                o.u32(self.logistics + slot, kept)
            p.probe_rep_display(state, where)
            self.seen['displays'] += 1
            what += f' (display state {state} where {where} points {s32(o.r32(tbs.RESOURCE))})'
        self.cmp_repair(what, heap=(k % 8 == 0))


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 12
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 257)
    t = Purchase()
    calls = 0
    try:
        for rnd in range(rounds):
            mp = r.random() < 0.5
            t.mp_world(mp, r.choice((0, 1)), r.choice((1, 2, 3)), r.choice((b'Alpha', b'Bo')), r)
            t.misc_p(0, r.randrange(4), t.logistics + 0x490)
            t.make_repair()
            t.seen['screens'] += 1
            for k in range(40):
                t.step_p(r, rnd, k)
                calls += 1
            t.end(f'round {rnd}')
        t.corners(random.Random(4092))
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the repair screen, {calls} steps in {rounds} rounds ({s["screens"]} screens, {s["events"]} events: '
                 f'{s["hovers"]} hovers, {s["clicks"]} clicks, {s["keys"]} keys, {s["timers"]} timers; {s["backgrounds"]} '
                 f'backgrounds, {s["shows"]} shows, {s["displays"]} displays; {s["setups"]} set-ups, {s["others"]} other screens, exits and cheats; the corners), '
                 f'against the original')


if __name__ == '__main__':
    main()
