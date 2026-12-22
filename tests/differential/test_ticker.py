"""The logistics screens' news ticker (logistics\\ticker.cpp, docs/gui.md, "The ticker") against the original x86, on
test_logistics_panes.py's heaps, walk and compares.

    .venv/bin/python tests/differential/test_ticker.py [rounds] [seed]

The logistics heap, globalLogPtr and the pictures are test_logistics_panes.py's; medWhiteFont is MISC.FST's
white10.fnt, beside blkfnt.fnt and white.fnt (the fonts a ticker may be given).

Each of `rounds` (default 30) rounds makes one or two tickers as Logistics::init does (`new Ticker`, init, then
init(x, y, w, h, port): a port given, or none so it makes its own), points globalLogPtr at it, gives it a font, a
background (a port a font high wiped to 0xed as the game's, a picture, or one of another size; some none) and a port
to draw into (a new one, wiped), then makes 120 random calls: text set (none, empty, the same again, short, wider
than the strip, past 254 characters, in any bytes), events (timers of id 7, which scroll it, of its own id 4 and
others, the mouse, keys), the timer manager's callback on a clock moved on (its own timer), the strip's place and
width, a new port, background or font, drawing and displaying (nothing), moves and showing. After each call: every
object (aObject's and lObject's fields, the ticker's text, all 256 bytes, its fields and ports, whether
globalLogPtr points at it), the timers, the pixels of every port it has and of the port it draws into, and every 8
calls the three heaps. Last each ticker deleted (globalLogPtr's pointer cleared) and its ports, and the heaps
compared again. Before that the text is emptied with a background and no port to draw into.

Left out: what crashes the original, guarded in the port (FIX (A), checked by gui_ticker_guards in mcgtests): a text
set or an event with no port to draw into (setPort) or with no font, and the logistics heap full (no port, pane or
pixels). Also a strip 0 wide or less (its port has no pixels).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_panes as tlp  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_widgets import CLASSES, OBJ_CTOR, Fail, Widgets, u  # noqa: E402

I32, P = ctypes.c_int32, ctypes.c_void_p
W, H = tlp.W, tlp.H
TICKER, TICKER_VTABLE = 30, 0x00782cac
T_INIT0, T_INIT5, SET_FONT, SET_STRING = 0x00729520, 0x00729570, 0x007297c0, 0x007297d0
SET_POS, SET_MAX_WIDTH, SET_PORT, SET_BACK_PANE = 0x00729980, 0x007299a0, 0x00729a30, 0x00729a40
LPORT_DESTROY, PORT_DTOR, LPORT_DELETE, VFX_PANE_WIPE = 0x00710910, 0x0060c460, 0x00710590, 0x0076f7cc
MED_WHITE = 0x007ab1a0
SIGNATURES = {
    'probe_tk_setup': ([ctypes.c_char_p, I32], None),
    'probe_tk_ticker': ([], I32),
}


class Tickers(tlp.Panes):
    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        while len(CLASSES) < TICKER:
            CLASSES.append((f'unused{len(CLASSES)}', -len(CLASSES), 0, None))
        CLASSES.append(('Ticker', TICKER_VTABLE, 0x5e0, None))
        self.vtables[TICKER_VTABLE] = TICKER
        self.seen.update(scrolls=0, wraps=0, texts=0, long=0, tpixels=0, noport=0)
        # medWhiteFont: white10.fnt, as fonts 0 and 1 are (outside the heaps).
        data = self.fst('MISC.FST', ['white10.fnt'])[0]
        f, d = o.alloc(0x104), o.alloc(len(data) + 0x10000)
        o.write(d, data)
        o.u32(f, d)
        o.write(f + 4, bytes(range(256)))
        self.fonts_at.append(f)
        o.u32(MED_WHITE, f)
        p.probe_tk_setup(data, len(data))
        self.logistics = o.r32(tlp.GLOBAL_LOG)
        o.u32(self.logistics, 0)
        self.ports = []  # the ports the tickers draw into (op 130), deleted by op 133
        self.compare('ticker setup', heaps=True)

    # --- the state ---
    def orig_state(self, a):
        if self.cls(a) != TICKER:
            return super().orig_state(a)
        o, r32 = self.o, self.o.r32
        at = lambda off: r32(a + off)  # noqa: E731
        v = Widgets.orig_state(self, a)
        v += self.lp_port(at(0x4ac)) + self.lp_port(at(0x4b0)) + self.lp_port(at(0x4b4))
        v += [s32(at(0x4b8)), int(at(0x4ac) != 0 and at(0x4ac) == at(0x4b0))]
        v += list(o.read(a + 0x4bc, 0x100))
        v += [s32(at(0x5bc)), self.font_id(at(0x5c0))]
        v += self.lp_port(at(0x5c4)) + self.lp_port(at(0x5c8)) + self.lp_port(at(0x5cc))
        v += [s32(at(off)) for off in (0x5d0, 0x5d4, 0x5d8, 0x5dc)] + [int(r32(self.logistics) == a)]
        return v

    def port_pixels(self, p):
        o, r32 = self.o, self.o.r32
        w = r32(p + 0xc) if p else 0
        if not w or not r32(w):
            return None
        return o.read(r32(w), max(s32(r32(p + 4)), 0) * max(s32(r32(p + 8)), 0))

    def compare(self, what, heaps=False, pixels=True):
        super().compare(what, heaps=heaps, pixels=pixels)
        if not hasattr(self, 'logistics'):
            return
        got, want = self.probe.probe_tk_ticker(), self.index(self.o.r32(self.logistics))
        if got != want:
            self.fail(f'{what}: globalLogPtr\'s ticker: port {got}, original {want}')
        if not pixels:
            return
        for i, a in enumerate(self.objs):
            if self.cls(a) != TICKER:
                continue
            for which in range(6):
                want = self.port_pixels(self.o.r32(a + (0x4ac, 0x4b0, 0x4b4, 0x5c4, 0x5c8, 0x5cc)[which]))
                out = ctypes.create_string_buffer(len(want or b'') + 16)
                n = self.probe.probe_lp_pixels(i, which, out)
                got = None if n < 0 else out.raw[:n]
                if got != want:
                    k = next((j for j in range(min(len(got or b''), len(want or b''))) if got[j] != want[j]), None)
                    self.fail(f'{what}: ticker {i}\'s pixels {which} differ at {k}: port '
                              f'{None if got is None else len(got)} bytes, original '
                              f'{None if want is None else len(want)}')
                self.seen['tpixels'] += 1

    # --- calls on both sides ---
    def new_wiped(self, w, h, color):
        o = self.o
        port = self.new_lport()
        o.call(tlp.LPORT_INIT, ecx=port, stack_args=(u(w), u(h), u(-1)))
        o.call(VFX_PANE_WIPE, stack_args=(o.r32(port + 0x10), color))
        return port

    def delete_lport(self, port):
        """The original's inline delete of an lPort: its vtable, lPort::destroy, aPort's destructor, the delete."""
        o = self.o
        o.u32(port, tlp.LPORT_VTABLE)
        o.call(LPORT_DESTROY, ecx=port)
        o.call(PORT_DTOR, ecx=port)
        o.call(LPORT_DELETE, stack_args=(port,))

    def make_ticker(self, x, y, w, h, given=0, gw=0, gh=0, loose=0):
        o = self.o
        a = o.call(tlp.LOBJ_NEW, stack_args=(0x5e0,))
        o.call(OBJ_CTOR, ecx=a)
        o.u32(a, TICKER_VTABLE)
        o.call(T_INIT0, ecx=a)
        port = 0
        if given:
            port = self.new_lport()
            o.call(tlp.LPORT_INIT, ecx=port, stack_args=(u(gw), u(gh), u(-1)))
        o.call(T_INIT5, ecx=a, stack_args=(u(x), u(y), u(w), u(h), port))
        o.u32(self.logistics, a)
        if not loose:
            self.vcall(self.objs[0], 'addChild', a)
        self.made.append(a)
        self.probe.probe_lp_make(TICKER, x, y, w, h, None, given, gw, gh, loose, 0)
        self.walk()
        self.compare(f'make Ticker({x}, {y}, {w}, {h}, given {given} {gw}x{gh})', heaps=True)
        return len(self.made) - 1

    def op(self, op, i, a=0, b=0, c=0, d=0, e=0, text=None, what=''):
        if op < 127:
            return super().op(op, i, a, b, c, d, e, text=text, what=what)
        o = self.o
        obj = self.objs[i] if i >= 0 else 0
        tbuf = ctypes.create_string_buffer((text or b'') + b'\0', len(text or b'') + 1)
        taddr = o.alloc(len(text or b'') + 1)
        o.write(taddr, (text or b'') + b'\0')
        if op == 127:
            o.call(SET_STRING, ecx=obj, stack_args=(0 if a else taddr,))
        elif op == 128:
            o.call(SET_POS, ecx=obj, stack_args=(u(a), u(b)))
        elif op == 129:
            o.call(SET_MAX_WIDTH, ecx=obj, stack_args=(u(a),))
        elif op == 130 and a:
            o.call(SET_PORT, ecx=obj, stack_args=(0,))
        elif op == 130:
            port = self.new_wiped(b, c, d)
            self.ports.append(port)
            o.call(SET_PORT, ecx=obj, stack_args=(port,))
        elif op == 131:
            if a == 1:
                port = self.new_lport()
                o.call(tlp.LPORT_INIT_NAME, ecx=port, stack_args=(taddr,))
            else:
                port = self.new_wiped(b, c, d)
            o.call(SET_BACK_PANE, ecx=obj, stack_args=(port,))
            self.delete_lport(port)
        elif op == 132:
            o.call(SET_FONT, ecx=obj, stack_args=(self.fonts_at[a] if a >= 0 else 0,))
        elif op == 133:
            for port in self.ports:
                self.delete_lport(port)
            self.ports = []
        got = self.probe.probe_wg_op(op, i, a, b, c, d, e, tbuf)
        if got != 0:
            self.fail(f'{what}: op {op} on {i}: {got}, the original 0')
        return 0


def random_text(r):
    k = r.random()
    if k < 0.3:
        n = r.randrange(1, 12)
    elif k < 0.7:
        n = r.randrange(10, 60)
    elif k < 0.9:
        n = r.randrange(60, 254)
    else:
        n = r.randrange(250, 400)
    if r.random() < 0.8:
        letters = b'ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz0123456789.,:-!'
        return bytes(r.choice(letters) for _ in range(n))
    return bytes(r.randrange(1, 256) for _ in range(n))


def run_round(t, r, rnd, calls):
    o = t.o
    rd = tlp.Round(t, calls)
    t.tick = r.randrange(1 << 31)
    t.probe.probe_wg_tick(t.tick)
    tickers = []
    for _ in range(r.randrange(1, 3)):
        given = int(r.random() < 0.8)
        w = r.choice([0xcd, r.randrange(1, 300)])
        k = t.make_ticker(r.randrange(-10, W), r.randrange(-10, H), w, r.choice([1, r.randrange(1, 30)]), given,
                          r.randrange(1, 90), r.randrange(1, 90), loose=int(r.random() < 0.3))
        tickers.append(k)
        i = t.index(t.made[k])
        font = r.choice([2, 2, 2, 0, 1])
        rd.call(132, i, font, what=f'round {rnd}: setFont')
        rd.call(130, i, 0, r.choice([W, r.randrange(1, W + 40)]), r.choice([H, r.randrange(1, H + 40)]),
                r.randrange(256), what=f'round {rnd}: setPort')
        rd.call(128, i, r.randrange(-20, W), r.randrange(-20, H), what=f'round {rnd}: setPos')
        if r.random() < 0.8:
            height = o.call(0x0060aae0, ecx=o.r32(MED_WHITE))  # aFont::height
            rd.call(131, i, 0, w if r.random() < 0.7 else r.randrange(1, 300), height if r.random() < 0.7 else
                    r.randrange(1, 40), 0xed, what=f'round {rnd}: setBackPane')
    n = tries = 0
    while n < 120 and tries < 3000:
        tries += 1
        k = r.choice(tickers)
        a = t.made[k]
        i = t.index(a)
        what = f'round {rnd} call {n}'
        x = r.random()
        if x < 0.25:
            current = o.read(a + 0x4bc, 0x100)
            if r.random() < 0.1:
                text = current[:current.index(0)] if 0 in current else current
            else:
                text = random_text(r)
            if r.random() < 0.08:
                rd.call(127, i, 1, what=f'{what}: setString(null)')
            else:
                if r.random() < 0.05:
                    text = b''
                rd.call(127, i, 0, text=text, what=f'{what}: setString({len(text)})')
                t.seen['texts'] += 1
                t.seen['long'] += len(text) >= 254
        elif x < 0.33:
            # A long run of the scroll's timer events (compared every 16th and at the end): round past the end.
            steps = r.randrange(20, 500)
            for step in range(steps):
                before = s32(o.r32(a + 0x5bc))
                if step == steps - 1:
                    rd.call(0, i, 0x13, 0, 0, 7, 0, what=f'{what}: scroll {step}')
                else:
                    t.op(0, i, 0x13, 0, 0, 7, 0, what=f'{what}: scroll {step}')
                    if step % 16 == 15:
                        t.compare(f'{what}: scroll {step}')
                after = s32(o.r32(a + 0x5bc))
                t.seen['scrolls'] += after == before + 2
                t.seen['wraps'] += 0 < after < before
        elif x < 0.6:
            typ, wparam = r.choice([(0x13, 7)] * 6 + [(0x13, 4), (0x13, r.randrange(0, 10)), (1, 0), (7, 7),
                                                       (9, r.randrange(256))])
            before = s32(o.r32(a + 0x5bc))
            rd.call(0, i, typ, r.randrange(W), r.randrange(H), wparam, 0, what=f'{what}: event {typ:#x} {wparam}')
            after = s32(o.r32(a + 0x5bc))
            t.seen['scrolls'] += after == before + 2
            t.seen['wraps'] += 0 < after < before
        elif x < 0.7:
            t.tick = (t.tick + r.choice([10, 75, 76, 250, 1000])) & 0xffffffff
            t.probe.probe_wg_tick(t.tick)
            rd.call(50, -1, what=f'{what}: timers')
        elif x < 0.75:
            rd.call(128, i, r.randrange(-20, W), r.randrange(-20, H), what=f'{what}: setPos')
        elif x < 0.8:
            rd.call(129, i, r.choice([0xcd, r.randrange(1, 300), r.randrange(1, 20)]), what=f'{what}: setMaxWidth')
        elif x < 0.83:
            rd.call(130, i, 0, r.randrange(1, W + 40), r.randrange(1, H + 40), r.randrange(256),
                    what=f'{what}: setPort')
        elif x < 0.87:
            if r.random() < 0.3:
                rd.call(131, i, 1, text=r.choice(t.names).encode(), what=f'{what}: setBackPane(picture)')
            else:
                rd.call(131, i, 0, r.randrange(1, 300), r.randrange(1, 40), r.randrange(256),
                        what=f'{what}: setBackPane')
        elif x < 0.89:
            font = r.choice([0, 1, 2])
            rd.call(132, i, font, what=f'{what}: setFont')
        elif x < 0.92:
            rd.call(r.choice([1, 59]), i, what=f'{what}: draw, display')
        elif x < 0.96:
            rd.call(2, i, r.randrange(-20, W), r.randrange(-20, H), r.choice([0, 0, 1]), what=f'{what}: moveTo')
        else:
            rd.call(4, i, r.choice([0, 1]), what=f'{what}: ShowGUIWindow')
        n += 1
    for k in tickers:  # the text emptied with a background, with no port to draw into and with one
        i = t.index(t.made[k])
        rd.call(131, i, 0, 40, 12, 0x31, what=f'round {rnd}: setBackPane at the end')
        for null in (0, 1):
            rd.call(130, i, 0, W, H, 0x22, what=f'round {rnd}: setPort at the end')
            rd.call(127, i, 0, text=b'no port to draw into', what=f'round {rnd}: setString before no port')
            rd.call(130, i, 1, what=f'round {rnd}: no port')
            rd.call(127, i, null, what=f'round {rnd}: setString with no port ({null})')
            t.seen['noport'] += 1
    for k in tickers:
        rd.call(99, t.index(t.made[k]), what=f'round {rnd}: delete ticker {k}')
    rd.call(133, -1, what=f'round {rnd}: delete the ports')
    t.compare(f'round {rnd}: the end', heaps=True)
    return rd.n


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 30
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 82)
    t = Tickers()
    calls = 0
    try:
        for rnd in range(rounds):
            calls = run_round(t, r, rnd, calls)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the ticker, {calls} calls in {rounds} rounds ({s["texts"]} texts set, {s["long"]} of 254 '
                 f'characters or more, {s["scrolls"]} scroll steps, {s["wraps"]} wraps, {s["noport"]} texts emptied with no port, {s["tpixels"]} ticker pixel '
                 f'compares, {s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
