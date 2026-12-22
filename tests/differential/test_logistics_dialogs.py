"""The logistics dialogs (logistics/logdlg.cpp, docs/logistics.md, L3) against the original x86, on
test_logistics_controls.py's logistics heap, pictures and compares: ReusableDialog (and its two lDialogButtons),
RefitDialog, PurchaseDlg and LogDialogBox.

    .venv/bin/python tests/differential/test_logistics_dialogs.py [rounds] [seed]

Each of `rounds` (default 30) rounds makes a few of the four dialogs (as Logistics::init does: from the logistics
heap, the original's block and `init` through the vtable or the address), then makes 120 random calls: the
reusable dialogs' texts (wrapped or not, the refit's with commas), one or two buttons, timeout, routine, the buttons'
exec routines, activate and deactivate; the purchase dialog's type, price, maximum, texts, resource points, amount,
activate, deactivate and routine; the plain box's two flags, activate and deactivate; and for all of them draws,
displays, moves, resizes, ShowGUIWindow, deletes, the mouse (left down and up on the buttons and arrows, the
arrows' timer), keys (return, escape, others), the buttons' own events, the timers, and the lobby-failed dialog's
sequence on the reusable ones; then the corners in dialog_corners.py. After each call: its result, every object found
(aObject's fields, its ports: sizes, panes and windows; each class's own fields), the application, the log (the
events, the sounds, the display updates, the routines the dialogs call, the exec routines, the darkening), the
objects' ports' pixels and every 8 calls the heaps.

What the port stands in for (docs/fixes.md): the sound, UpdateDisplay, Logistics::darken (0x6fd090) and
CancelToMPlayer (0x703800) are stubs on both sides, logged; the text of cLoadString is the exe's on both. A
RefitDialog::wrapText whose last piece fits: the original goes on into the bytes after the string (FIX (A)), so the
strings here are ones the dialogs wrap with the last piece left over only through the guard's comparison: the
random texts never reach it (the refit's two resource strings fit on a line).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_widgets as tw  # noqa: E402
import test_logistics_panes as tp  # noqa: E402
import test_logistics_controls as tc  # noqa: E402
import dialog_corners  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_widgets import CLASSES, Fail, u  # noqa: E402
from test_logistics_panes import LOBJ_NEW, Round, W, H, info  # noqa: E402

I32 = ctypes.c_int32
S = ctypes.c_char_p

REUSABLE, REFIT, PURCH, LOGBOX, DBTN = 42, 43, 44, 45, 46
DLG = (REUSABLE, REFIT, PURCH, LOGBOX, DBTN)
NAMES = {REUSABLE: 'ReusableDialog', REFIT: 'RefitDialog', PURCH: 'PurchaseDlg', LOGBOX: 'LogDialogBox',
         DBTN: 'lDialogButton'}
VTABLE = {REUSABLE: 0x00782a44, REFIT: 0x00782910, PURCH: 0x00782b78, LOGBOX: 0x007833e4, DBTN: 0x007815a8}
SIZE = {REUSABLE: 0x4ec, REFIT: 0x4f4, PURCH: 0x4f4, LOGBOX: 0x4d8, DBTN: 0x4ec}
CLOADSTRING, DARKEN, RESOURCE_POINTS, PURCHASE_UP = 0x0075aa30, 0x006fd090, 0x00808638, 0x008080cc
MED_FONTS = {0x007ab198: 0, 0x007ab1a0: 1, 0x007ab1a4: 0, 0x007ab1b0: 1}
LOGBOX_INIT, SET_UP_PICTURE, SET_DOWN_PICTURE = 0x006df240, 0x006e4600, 0x006e4870
# One call each: the original's address, how its arguments go, 'r' when its result is compared.
CALLS = {
    461: (0x006e0c50, 't'), 462: (0x006e0fd0, 't'), 463: (0x006e0d90, 'a'), 464: (0x006e0b20, ''),
    465: (0x006e0ba0, 'a'), 466: (0x006e0330, ''), 467: (0x006e03a0, 'a'), 468: (0x006dfef0, ''),
    469: (0x006df750, ''), 470: (0x006df7c0, 'a'), 471: (0x006df3d0, ''), 473: (0x006e12f0, 'ta', 'r'),
}
PICTURE_SIZES = {'lspcb00': (181, 156), 'lspcb01': (47, 12), 'lspcb02': (47, 12), 'lspcb03': (47, 12),
                 'lspcb04': (47, 12), 'lspcb05': (9, 8), 'lspcb06': (9, 8), 'lspcb07': (9, 8), 'lspcb09': (9, 8)}
TYPES = ['m00', 'm01', 'p00', 'p01', 'c00', 'c01', 'v00', 'v01']
WORDS = ['mech', 'the', 'a', 'repair', 'salvage', 'pilot', 'refit', 'lance', 'confirm', 'cancel', 'overheated',
         'engine', 'ammunition', 'x', 'unavailable', 'commander']


def tga(name_path, w, h, made):
    head = bytearray(18)
    head[1], head[2], head[16] = 1, 1, 8
    struct.pack_into('<HHBhhhh', head, 3, 0, 256, 24, 0, 0, w, h)
    name_path.write_bytes(bytes(head) + bytes(made.randrange(256) for _ in range(768 + w * h)))


class Dialogs(tc.Controls):
    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for k in DLG:
            CLASSES.append((NAMES[k], VTABLE[k], SIZE[k], None))
        self.vtables = {c[1]: k for k, c in enumerate(CLASSES)}
        tc.MINE = tc.MINE + DLG
        p.probe_load_strings.argtypes, p.probe_load_strings.restype = [S], I32
        p.probe_cloadstring.argtypes, p.probe_cloadstring.restype = [ctypes.c_uint32, ctypes.c_void_p, I32], I32
        made = random.Random(231)
        art = Path(self.art_dir.name)
        for name, (pw, ph) in PICTURE_SIZES.items():
            tga(art / 'logart' / f'{name}.tga', pw, ph, made)
        for kind in TYPES:
            tga(art / 'logart' / f'lspcb{kind}.tga', 20, 20, made)
        tga(art / '1', 20, 20, made)  # a purchase of no known type names its picture by the amount (MC1-409)
        for name, (pw, ph) in (('dbox_top', (200, 30)), ('dbox_middle', (200, 14)), ('dbox_bottom', (200, 30)),
                               ('bh_okay', (0x3f, 0xe)), ('bg_okay', (0x3f, 0xe))):
            tga(art / f'{name}.tga', pw, ph, made)
        exe = next(f for f in (tw.ROOT / 'game' / 'install').iterdir() if f.name.upper() == 'MCX.EXE')
        if not p.probe_load_strings(str(exe).encode()):
            raise SystemExit('FAIL: the port could not read the exe\'s strings')

        def load_string(o_):
            sid, buf, size = o_.arg(1), o_.arg(2), s32(o_.arg(3))
            out = ctypes.create_string_buffer(max(size, 1))
            n = p.probe_cloadstring(sid, out, size)
            if size > 0:
                o_.write(buf, out.raw[:size])
            return n
        o.stub_function(CLOADSTRING, load_string, 0)
        o.stub_function(DARKEN, lambda o_: (self.log.append(20), 0)[1], 12)
        for addr, k in MED_FONTS.items():
            o.u32(addr, self.fonts_at[k])
        self.dlg_cb1 = self.routine(lambda o_: self.log.extend([10, 1, s32(o_.arg(0))]))
        self.dlg_cb2 = self.routine(lambda o_: self.log.extend([10, 2, s32(o_.arg(0)), s32(o_.arg(1))]))
        self.literals = {}
        for text in (b'bh_okay.tga', b'bg_okay.tga'):
            a = o.alloc(len(text) + 1)
            o.write(a, text + b'\0')
            self.literals[text] = a
        self.seen.update(dialogs=0, texts=0, activations=0)

    # --- the state ---
    def routine_of(self, f):
        return 0 if f == 0 else 1 if f == self.dlg_cb1 else 2 if f == self.dlg_cb2 else 99

    def text_of(self, ptr):
        if ptr == 0:
            return [-1]
        data = bytearray()
        o = self.o
        while True:
            b = o.read(ptr + len(data), 1)[0]
            if b == 0:
                break
            data.append(b)
        return list(data) + [-2]

    def orig_state(self, a):
        c = self.cls(a)
        v = super().orig_state(a)
        if c not in DLG:
            return v
        o, r32 = self.o, self.o.r32
        at = lambda off: r32(a + off)  # noqa: E731
        sat = lambda off: s32(r32(a + off))  # noqa: E731
        if c == DBTN:
            for off in (0x4c0, 0x4c4, 0x4c8, 0x4cc):
                v += self.lp_port(at(off))
            v += self.callback(at(0x4d0))
            v += [sat(0x4bc), sat(0x4d4), sat(0x4d8), sat(0x4dc), sat(0x4e0)]
            v += [sat(0x4e4), sat(0x4e8)]
        if c in (PURCH, LOGBOX):
            v += [sat(0x4bc), sat(0x4c0), sat(0x4c4), self.routine_of(at(0x4c8)), sat(0x4d4)]
            v += self.lp_port(at(0x4cc)) + self.lp_port(at(0x4d0))
        if c == PURCH:
            v += [sat(0x4d8), sat(0x4dc), sat(0x4e0), self.routine_of(at(0x4ec)), sat(0x4f0), s32(r32(PURCHASE_UP)),
                  s32(r32(RESOURCE_POINTS))]
            v += self.text_of(at(0x4e4)) + self.text_of(at(0x4e8))
        if c in (REUSABLE, REFIT):
            v += [sat(0x4bc), sat(0x4c0), self.routine_of(at(0x4c8)), sat(0x4cc), sat(0x4d0), sat(0x4d4),
                  self.index(at(0x4d8)), self.index(at(0x4dc))]
            v += self.text_of(at(0x4c4))
            v += self.lp_port(at(0x4e0)) + self.lp_port(at(0x4e4)) + self.lp_port(at(0x4e8))
        if c == REFIT:
            v += [sat(0x4ec), sat(0x4f0)]
        return v

    # --- making ---
    def make_d(self, kind, x, y, w, h):
        o = self.o
        a = o.call(LOBJ_NEW, stack_args=(SIZE[kind],))
        o.call(tw.OBJ_CTOR, ecx=a)
        o.write(a + 0x4ac, bytes(SIZE[kind] - 0x4ac))
        o.u32(a, VTABLE[kind])
        want = 0
        if kind in (REUSABLE, REFIT):
            want = s32(self.vcall(a, 'init', x, y, w, h, 0))
        else:
            o.call(LOGBOX_INIT, ecx=a, stack_args=(u(x), u(y), u(w), u(h)))
        self.vcall(self.objs[0], 'addChild', a)
        o.u32(a + 0x4a0, self.log_event)
        self.made.append(a)
        got = self.probe.probe_lp_make(kind, x, y, w, h, None, 0, 0, 0, 0, 1)
        if got != want:
            self.fail(f'make {NAMES[kind]}: init gave {got}, the original {want}')
        self.walk()
        self.compare(f'make {NAMES[kind]}({x}, {y}, {w}, {h})', heaps=True)
        return len(self.made) - 1

    # --- calls on both sides ---
    def op(self, op, i, a=0, b=0, c=0, d=0, e=0, text=None, what=''):
        try:
            return self.op_(op, i, a, b, c, d, e, text, what)
        except Exception:
            print('CALL', what, op, i, a, b, c, d, e, text, file=sys.stderr)
            raise

    def op_(self, op, i, a, b, c, d, e, text, what):
        if op not in CALLS and op not in (460, 472, 474, 475, 476, 477, 478, 479, 480, 481, 482, 485, 486, 487, 490):
            return super().op(op, i, a, b, c, d, e, text=text, what=what)
        o = self.o
        obj = self.objs[i]
        tbuf = ctypes.create_string_buffer((text or b'') + b'\0' + bytes(8), len(text or b'') + 9)
        taddr = o.alloc(len(text or b'') + 9)
        o.write(taddr, (text or b'') + b'\0' + bytes(8))
        want = 0
        if op in CALLS:
            addr, how, *res = CALLS[op]
            args = [{'a': u(a), 't': taddr}[ch] for ch in how]
            r = o.call(addr, ecx=obj, stack_args=args)
            if res == ['r']:
                want = s32(r)
        elif op == 460:
            title, _, body = (text or b'').partition(b'\x01')
            pointers = []
            for part in (title, body):
                if part:
                    q = o.alloc(len(part) + 1)
                    o.write(q, part + b'\0')
                    pointers.append(q)
                else:
                    pointers.append(0)
            given = 0
            if e > 0:
                given = o.call(0x00710570, stack_args=(0x14,))
                o.call(0x0060c440, ecx=given)
                o.u32(given, 0x007811a8)
                o.call(0x007105b0, ecx=given, stack_args=(u(e), u(e), u(-1)))
                o.call(0x0076f7cc, stack_args=(o.r32(given + 0x10), 0x37))
            o.call(0x006df800, ecx=obj, stack_args=(u(a), u(b), u(c), pointers[0], pointers[1], given))
            if given:
                o.call(0x00710910, ecx=given)
                o.call(0x0060c460, ecx=given)
                o.call(0x00710590, stack_args=(given,))
        elif op == 472:
            o.call(0x006df730 if a == 0 else 0x006df740, ecx=obj, stack_args=(u(b),))
        elif op == 474:
            routine = (self.dlg_cb1 if a == 0 else self.dlg_cb2) if b else 0
            o.call(0x006e0400 if a == 0 else 0x006e03f0, ecx=obj, stack_args=(routine,))
        elif op == 475:
            o.u32(obj + 0x4cc, u(a))
            o.u32(obj + 0x4d0, u(b))
        elif op == 476:
            button = o.r32(obj + 0x4d8 + 4 * (a & 1))
            callback = o.r32(button + 0x4d0)
            o.u32(callback + 4, 0 if b == 0 else self.log_cb[0] if b == 1 else self.log_cb[1])
        elif op == 477:
            o.call(0x006e0c50, ecx=obj, stack_args=(taddr,))
            o.call(0x006e0d90, ecx=obj, stack_args=(0,))
            button = o.r32(obj + 0x4d8)
            callback = self.vcall_at(button, 0x144)
            o.u32(callback + 4, self.log_cb[1])
            o.call(SET_UP_PICTURE, ecx=button, stack_args=(self.literals[b'bh_okay.tga'],))
            o.call(SET_DOWN_PICTURE, ecx=button, stack_args=(self.literals[b'bg_okay.tga'],))
            o.u32(button + 0x4d4, 0)
            self.vcall(button, 'draw')
            o.call(0x006e0b20, ecx=obj)
        elif op == 478:
            o.u32(RESOURCE_POINTS, u(a))
            o.u32(PURCHASE_UP, u(b))
        elif op == 479:
            o.u32(obj + 0x4e0, u(a))
        elif op == 480:
            o.u32(obj + 0x4d4, u(a))
        elif op == 490:
            ev = o.alloc(0x28)
            event = bytearray(0x28)
            struct.pack_into('<i', event, 0, 9)
            event[0xe] = a & 0xff
            o.write(ev, bytes(event))
            self.vcall(obj, 'handleEvent', ev)
        else:
            want = dialog_corners.original_op(self, op, obj, a, b)
        got = self.probe.probe_wg_op(op, i, a, b, c, d, e, tbuf)
        if got != want:
            self.fail(f'{what}: op {op} on {i}: {got}, the original {want}')
        if text is not None and op != 460 and tbuf.raw[:len(text) + 1] != o.read(taddr, len(text) + 1):
            self.fail(f'{what}: op {op} on {i}: the text after: port {tbuf.raw[:len(text) + 1]!r}, '
                      f'original {o.read(taddr, len(text) + 1)!r}')
        return want


def words(r, most, commas=False):
    out = []
    n = r.randrange(1, most)
    for _ in range(n):
        w = r.choice(WORDS)
        out.append(w + (',' if commas and r.random() < 0.25 else ''))
    return ' '.join(out).encode()


def run_round(t, r, rnd, calls):
    o = t.o
    rd = Round(t, calls)
    t.tick = r.randrange(1 << 31)
    t.probe.probe_wg_tick(t.tick)
    kinds = [REUSABLE, REFIT, PURCH, LOGBOX]
    r.shuffle(kinds)
    made = {}
    for kind in kinds[:r.randrange(2, 5)]:
        w, h = r.randrange(100, 200), r.randrange(100, 160)
        k = t.make_d(kind, r.randrange(0, 100), r.randrange(0, 60), w, h)
        made[k] = kind
        i = t.index(t.made[k])
        t.seen['dialogs'] += 1
        if kind in (REUSABLE, REFIT):
            rd.call(461 if kind == REUSABLE else 462, i, text=words(r, 30, kind == REFIT), what=f'round {rnd}: text')
            rd.call(463, i, r.choice([0, 1]), what=f'round {rnd}: buttons')
        if kind == PURCH:
            rd.call(478, i, r.choice([0, 5, 100, 1000, -3]), r.choice([0, 1]), what=f'round {rnd}: points')
            rd.call(460, i, r.randrange(0, 8), r.randrange(-50, 60), r.choice([-1, 0, 1, 3, 9, 250]), 0, r.choice([0, 12, 30]),
                    text=words(r, 4) + b'\x01' + words(r, 6), what=f'round {rnd}: init')
        if kind == PURCH:  # the arrows at the points' edge, and the timer's limit of 200
            gx, gy = info(t, t.made[k])[1:3]
            rd.call(460, i, 0, 7, 250, 0, 0, text=b'a\x01b', what=f'round {rnd}: init for the arrows')
            rd.call(466, i, what=f'round {rnd}: activate for the arrows')
            for points in (7 * 3 + 1, 7 * 3, 7 * 3 - 1):
                rd.call(478, i, points, 0, what=f'round {rnd}: edge points')
                rd.call(479, i, 2, what=f'round {rnd}: edge amount')
                rd.call(0, i, 1, gx + 0x94, gy + 0x55, 0, 0, what=f'round {rnd}: up arrow at the edge')
            rd.call(478, i, 100000, 1, what=f'round {rnd}: many points')
            rd.call(479, i, r.choice([98, 99, 150, 199, 200]), what=f'round {rnd}: amount for the timer')
            t.tick = (t.tick + 250) & 0xffffffff
            t.probe.probe_wg_tick(t.tick)
            rd.call(50, -1, what=f'round {rnd}: the timer at the limit')
        if kind in (PURCH, LOGBOX):  # the original reads the backdrop activate makes: an event before it crashes
            rd.call(466 if kind == PURCH else 469, i, what=f'round {rnd}: activate')
        rd.call(4, i, 1, what=f'round {rnd}: show')
    n = tries = 0
    while n < 120 and tries < 3000:
        tries += 1
        alive = [k for k in rd.alive() if k in made]
        if not alive:
            break
        k = r.choice(alive)
        a = t.made[k]
        i = t.index(a)
        if i < 0:
            continue
        kind = made[k]
        c, gx, gy, w, h, _, _ = info(t, a)
        what = f'round {rnd} call {n} ({NAMES[kind]})'
        x = r.random()
        px, py = gx + r.randrange(-4, w + 4), gy + r.randrange(-4, h + 4)
        if kind == PURCH and r.random() < 0.5:
            px = gx + r.choice([0x40, 0x6e, 0x77, 0xa5, 0x92, 0x9a, r.randrange(0, 0xb5)])
            py = gy + r.choice([0x83, 0x8e, 0x53, 0x59, 0x5b, 0x61, r.randrange(0, 0x9c)])
        if x < 0.05:
            rd.call(1, i, what=f'{what}: draw')
        elif x < 0.08:
            rd.call(59, i, what=f'{what}: display')
        elif x < 0.11:
            rd.call(2, i, r.randrange(-20, W), r.randrange(-20, H), r.choice([0, 0, 1]), what=f'{what}: moveTo')
        elif x < 0.13:
            rd.call(3, i, r.randrange(8, 200), r.randrange(8, 170), what=f'{what}: resize')
        elif x < 0.16:
            rd.call(4, i, r.choice([0, 1]), what=f'{what}: ShowGUIWindow')
        elif x < 0.18:
            rd.call(99, i, what=f'{what}: delete')
        elif x < 0.3:
            typ = r.choice([1, 1, 4, 7, 3, 0x10, 0x13])
            rd.call(0, i, typ, px, py, 0, 0, what=f'{what}: event {typ:#x}')
        elif x < 0.4:
            rd.call(490, i, r.choice([0xd, 0xd, 0x1b, 0x20, 0x41, r.randrange(256)]), what=f'{what}: key')
        elif x < 0.47:
            t.tick = (t.tick + r.choice([100, 201, 450, 1000])) & 0xffffffff
            t.probe.probe_wg_tick(t.tick)
            rd.call(50, -1, what=f'{what}: timers')
        elif kind in (REUSABLE, REFIT):
            y = r.random()
            kids = [t.index(o.r32(a + 0x4d8)), t.index(o.r32(a + 0x4dc))]
            if y < 0.2:
                rd.call(461 if kind == REUSABLE else 462, i, text=words(r, 40, kind == REFIT), what=f'{what}: text')
                t.seen['texts'] += 1
            elif y < 0.3:
                rd.call(463, i, r.choice([0, 1, -1]), what=f'{what}: buttons')
            elif y < 0.4:
                rd.call(464, i, what=f'{what}: activate')
                t.seen['activations'] += 1
            elif y < 0.5:
                rd.call(465, i, r.choice([0, 1, -1, 7]), what=f'{what}: deactivate')
            elif y < 0.58:
                rd.call(474, i, 0, r.choice([0, 1]), what=f'{what}: routine')
            elif y < 0.61:
                rd.call(480, i, r.choice([0, 1, 1]), what=f'{what}: keep callback')
            elif y < 0.64:
                rd.call(475, i, r.choice([0, 300, 1500]), r.choice([0, 3, -2]), what=f'{what}: timeout')
            elif y < 0.74:
                rd.call(476, i, r.randrange(2), r.choice([0, 1, 2]), what=f'{what}: button exec')
            elif y < 0.82 and kind == REUSABLE:
                rd.call(477, i, text=words(r, 20), what=f'{what}: lobby failed')
            elif kids[0] >= 0 and kids[1] >= 0:
                kid = r.choice(kids)
                kc, kx, ky, kw, kh, _, _ = info(t, t.objs[kid])
                typ = r.choice([1, 1, 4, 7, 0x10])
                rd.call(0, kid, typ, kx + r.randrange(-2, kw + 2), ky + r.randrange(-2, kh + 2), 0, 0,
                        what=f'{what}: button event {typ:#x}')
                if r.random() < 0.3:
                    rd.call(1, kid, what=f'{what}: button draw')
        elif kind == PURCH:
            y = r.random()
            if y < 0.2:
                rd.call(460, i, r.randrange(0, 8), r.randrange(-50, 60), r.choice([-1, 0, 1, 3, 9, 250]), 0,
                        r.choice([0, 12, 30]), text=words(r, 4) + b'\x01' + words(r, 6), what=f'{what}: init')
            elif y < 0.32:
                rd.call(466, i, what=f'{what}: activate')
                t.seen['activations'] += 1
            elif y < 0.42:
                rd.call(467, i, r.choice([0, -1]), what=f'{what}: deactivate')
            elif y < 0.5:
                rd.call(468, i, what=f'{what}: drawBackground')
            elif y < 0.6:
                rd.call(474, i, r.choice([0, 1]), r.choice([0, 1]), what=f'{what}: routine')
            elif y < 0.7:
                price = s32(o.r32(a + 0x4f0))
                points = r.choice([0, 5, 100, 1000, -3, price * r.randrange(0, 8) + r.choice([-1, 0, 0, 1])])
                rd.call(478, i, points, r.choice([0, 1]), what=f'{what}: points')
            elif y < 0.78:
                rd.call(479, i, r.choice([r.randrange(-2, 12), r.randrange(95, 205)]), what=f'{what}: amount')
            elif y < 0.88:
                rd.call(472, i, r.randrange(2), r.choice([0, 1, -1]), what=f'{what}: flags')
            else:
                rd.call(471, i, what=f'{what}: LogDialogBox::drawBackground')
        elif kind == LOGBOX:
            y = r.random()
            if y < 0.25:
                rd.call(469, i, what=f'{what}: activate')
                t.seen['activations'] += 1
            elif y < 0.45:
                rd.call(470, i, r.choice([0, -1]), what=f'{what}: deactivate')
            elif y < 0.65:
                rd.call(471, i, what=f'{what}: drawBackground')
            elif y < 0.8:
                rd.call(472, i, r.randrange(2), r.choice([0, 1, -1]), what=f'{what}: flags')
            else:
                rd.call(474, i, 0, r.choice([0, 1]), what=f'{what}: routine')
        else:
            continue
        n += 1
    while rd.alive():
        k = rd.alive()[0]
        rd.call(99, t.index(t.made[k]), what=f'round {rnd}: delete made {k}')
    t.compare(f'round {rnd}: the end', heaps=True)
    return rd.n


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 30
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 231)
    t = Dialogs()
    calls = 0
    try:
        for rnd in range(rounds):
            calls = run_round(t, r, rnd, calls)
        rd = Round(t, calls)
        dialog_corners.Corners(t, rd, rounds).run()
        calls = rd.n
        none = [case for case in dialog_corners.CASES if not t.seen[case]]
        if none:
            finish(False, f'FAIL: no case of {none}')
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the logistics dialogs, {calls} calls in {rounds} rounds and the corners ({s["dialogs"]} dialogs, '
                 f'{s["texts"]} texts set, {s["activations"]} activations, {s["deleted"]} objects deleted by a call, '
                 f'{s["lpixels"]} logistics pixel compares, {s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
