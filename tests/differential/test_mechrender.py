"""The BattleMechs, part 6 (docs/mechs.md "Drawn", MC1-131): BattleMech::onScreen, render, closeStatusWindow and
getVitalInfo, and MechStatusWindow's draw and display, against the original x86. On test_mechupdate.py's world (the
real map, pilots, mechs made from OBJECT2.PAK with their real MechActors, the contacts), with test_gvupdate.py's
screen: camera 1, the draw list, the mission's sensor shapes and way point markers.

    .venv/bin/python tests/differential/test_mechrender.py [rounds]

Each round draws one walker's state as render reads it (its side, selection, awake, jumping, the turn onScreen last
saw it, its blip's frame and time, the map-edge flag and its pilot's ejection, joined way points, its smoke and jets,
what each team sees of it), the world (the frame, the turn, paused, the old projection, the terrain grid, the sensor
shapes' frame counts, the markers, the sound system, the camera) and runs one of: onScreen, render (the draw list
compared, group by group and element by element), closeStatusWindow (the windows there or not), getVitalInfo of
none (the size), MechStatusWindow's draw or display (the title, the pane wiped, aObject::display) or display's lines
(the mech's status, its armor and structure, its parts' location, readiness and damage drawn). And (MC1-160) the
health bars drawn from the real mech: MechActor::drawBars, and GVAppearance's and PUAppearance's on an appearance with
the MechActor's object and box (the bar's polygon compared), with the actor's box and the weapons' effectiveness drawn
(NaN, negative, above the most, a bar under a pixel); and MechActor::drawTargetDamage over the Clan's and Inner
Sphere's mech lists (walkers linked in, on both sides), the most target damage drawn and calcExpectedTargetDamage
stood in for (its answer drawn, the target logged as 92: the original's through a code block in slot +0x384).

Stood in for on both sides, logged and compared in order: MechActor::render (95, the depth) and recalcBounds (96,
the drawn answer), Smoke::render (93), Jet::render (94), the windows' destroy, addChild, draw and setBackColor (45,
44, 43, 42). In display: sprintf (the words it reads off the stack formatted here: %s, %d and %.2f, docs/mechs.md
"Drawn"), aFont::writeString (the line's place and text logged), setTitle, aTitleWindow::draw, aObject::display,
aPort::frame and VFX_pane_wipe.

Not compared: openStatusWindow (it needs the interface's art.pak and a screen: tests/test_mechrender_bounds.cpp).
In display, a %s on a word that is a number (the structure's high word, the most structure, readiness' low word)
prints nothing on the port (FIX (A)); the original reads that address. A status or a part's location past the
frame's strings reads the original's locals or its caller's stack: the stack above the call is zeroed so that it
reads a null word, as the port does, and the indexes that land on display's own locals (28 to 40) are not drawn.
The ammo totals' entry one past the last type is zeroed for the call (the port's FIX (A) reads none).
"""
import ctypes
import random
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP, UC_X86_REG_ESP  # noqa: E402

import test_effects as fx  # noqa: E402
from fastfiles import s32  # noqa: E402
from original import STACK_TOP, finish  # noqa: E402
from sides import HOME_TEAM, new_commander, set_commanders  # noqa: E402
from terrain import Fail, f32  # noqa: E402
from test_effects import I32, P, U64  # noqa: E402
from test_gvupdate import (FRAME_MARK, GVUpdate, OBJECT_DISPLAY, PANE_WIPE, PORT_FRAME, SCENARIO_TIME,  # noqa: E402
                           SCREEN_WINDOW, SET_TITLE, SIGNATURES as GU_SIGNATURES, SOUND_SYSTEM, SPRINTF, TITLE_DRAW,
                           USE_OLD_PROJECT, USE_SOUND, WAYPOINT_MARKERS, blocks_of)
from test_mechmove import JET_VT  # noqa: E402
from test_mechs import MECH, PACKET_KIND, PROFILES  # noqa: E402
from test_mechupdate import IS_REVEALED, SCENARIO, SMOKE_VT, MechUpdate  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402
from vfx import SIGNATURES as VFX_SIGNATURES  # noqa: E402

SIGNATURES = {
    'probe_br_actor': ([P], None), 'probe_br_actor_rect': ([P, ctypes.POINTER(ctypes.c_float)], None), 'probe_br_seen': ([I32, I32], None), 'probe_gu_queue_block': ([ctypes.c_char_p], P), 'probe_br_window_address': ([I32], P),
    'probe_br_windows': ([P, I32, I32, I32], None), 'probe_br_windows_get': ([P, ctypes.POINTER(I32)], None),
    'probe_br_call': ([P, I32], I32),
    'probe_br_title': ([P, I32, ctypes.c_char_p, ctypes.c_char_p, I32, I32, ctypes.c_char_p, ctypes.POINTER(I32)],
                       None),
    'probe_br_lines': ([P, ctypes.c_char_p, I32], I32), 'probe_br_item': ([P, I32, ctypes.c_char_p], None),
    'probe_br_expected': ([ctypes.c_float], None), 'probe_br_unlink': ([P], None), 'probe_br_bars': ([P, I32], None),
    'probe_br_lists': ([I32, ctypes.POINTER(P), I32, ctypes.POINTER(P)], None),
}
ON_SCREEN, RENDER, CLOSE, VITAL = 0x0067afd0, 0x0067d6b0, 0x00682a20, 0x00682a50
MSW_DISPLAY, MSW_DRAW, WRITE_STRING = 0x00683110, 0x00683720, 0x0060abf0
ACTOR_RENDER, ACTOR_BOUNDS = 0x0063df50, 0x0063d820
BARS = (0x006400c0, 0x00640360, 0x0063c170, 0x00641320)  # MechActor's drawBars and drawTargetDamage, GV's, PU's
EXPECTED_SLOT, CLAN_LIST, INNER_LIST = 0x384, 0x007e371c, 0x007e3720
PILOT_WINDOW, STATUS_WINDOW = 0x1e48, 0x8f4
ITEM = 0x1c  # an inventory item's bytes in the original
NAMES = ('onScreen', 'render', 'closeStatusWindow', 'getVitalInfo', 'window title', 'display\'s lines',
         'MechActor::drawBars', 'MechActor::drawTargetDamage', 'GVAppearance::drawBars', 'PUAppearance::drawBars')
# The %s of each of display's formats that take a number's word (FIX (A): nothing printed unless it is 0).
NUMBER_WORDS = {'A(%d/%d), IS(%d/%d), %s%s': {0, 1}, '%s: [%s] ID(%d), H(%d/%d), AMMO(%d), RDY(%.2f)%s': {2}}
BLOCKS = {'onScreen': (ON_SCREEN, 0x0067b140), 'render': (RENDER, 0x0067e2b0)}
BLOCK_ADDRS = {name: blocks_of(lo, hi) for name, (lo, hi) in BLOCKS.items()}
BLOCK_ADDRS['MechActor::drawBars'] = (
    0x6400c0, 0x6400fd, 0x640108, 0x64010e, 0x640119, 0x640124, 0x64012a, 0x640136, 0x640141, 0x640147, 0x640185,
    0x64019c, 0x6401b3, 0x6401ce, 0x6401d5, 0x6401ea, 0x6401ef, 0x6402d8, 0x6402e8, 0x6402ed, 0x6402fe, 0x64030c,
    0x64031d, 0x640342, 0x640350)
BLOCK_ADDRS['MechActor::drawTargetDamage'] = (
    0x640360, 0x640378, 0x640382, 0x64038a, 0x640399, 0x6403a4, 0x6403ad, 0x6403fc, 0x640400, 0x640408, 0x64040b,
    0x640413, 0x640421, 0x64043b, 0x640456, 0x640476, 0x64048e, 0x640490, 0x6404dd, 0x6404e4, 0x6404e7, 0x6404f7,
    0x6404fe, 0x640501, 0x64056b, 0x640599, 0x6405ac)
NOT_REACHED = {}
for _a in (0x67d83f, 0x67d8f5, 0x67d9de, 0x67da94, 0x67db63, 0x67dc72, 0x67df4f, 0x67e1c0, 0x67e255):
    NOT_REACHED[_a] = 'the draw list\'s pool full: Element::operator new stops the game first (Fatal)'
for _a in (0x640342, 0x64048e, 0x640599):
    NOT_REACHED[_a] = 'the draw list\'s pool full: Element::operator new stops the game first (Fatal)'
COVER = {a: f'{name} {a:#x}' for name, addrs in BLOCK_ADDRS.items() for a in addrs if a not in NOT_REACHED}


def crt_fixed(x, precision):
    """src/crt/fixed.h's crtFixed (_cftof): 17 digits rounded half up at the precision."""
    if x != x or x in (float('inf'), float('-inf')):
        bits = struct.unpack('<Q', struct.pack('<d', x))[0]
        digits = '1#INF' if x == x else ('1#IND' if bits == 0xfff8000000000000 else '1#QNAN')
        decpt = 1
    else:
        e = '%.16e' % abs(x)
        digits = e[0] + e[2:18]
        decpt = int(e[e.index('e') + 1:]) + 1
        if x == 0:
            decpt = 1
    digits = list(digits)
    n = decpt + precision
    if n < 0:
        digits = []
    elif n < len(digits):
        up = digits[n] >= '5'
        digits = digits[:n]
        if up:
            i = n - 1
            while i >= 0 and digits[i] == '9':
                digits[i] = '0'
                i -= 1
            if i >= 0:
                digits[i] = chr(ord(digits[i]) + 1)
            else:
                digits.insert(0, '1')
                decpt += 1
                digits.pop()
                if n == 0:
                    digits = ['1']
    digit = lambda i: digits[i] if 0 <= i < len(digits) else '0'  # noqa: E731
    negative = struct.unpack('<Q', struct.pack('<d', x))[0] >> 63 and x != 0
    out = '-' if negative else ''
    if decpt <= 0:
        out += '0'
    out += ''.join(digit(i) for i in range(decpt))
    if precision > 0:
        out += '.' + ''.join(digit(decpt + i) for i in range(precision))
    return out


class MechRender(MechUpdate):
    def __init__(self, rng):
        super().__init__(rng)
        o, p = self.o, self.probe
        for table, names in ((SIGNATURES, SIGNATURES), (GU_SIGNATURES, ('probe_gu_setup', 'probe_gu_list',
                                                                         'probe_gu_markers', 'probe_gu_world',
                                                                         'probe_gu_sound', 'probe_gu_turn',
                                                                         'probe_gu_unhook')),
                             (fx.SIGNATURES, ('probe_ar_eye', 'probe_fx_camera', 'probe_ar_frame')),
                             (VFX_SIGNATURES, ('probe_vfx_window', 'probe_vfx_pane'))):
            for name in names:
                fn = getattr(p, name)
                fn.argtypes, fn.restype = table[name]
        log = lambda entry: self.mlog.append(entry)  # noqa: E731 (compare_mlog makes a new list)
        self.seen = 0
        o.stub_function(ACTOR_RENDER, lambda o: log((95, o.arg(0) & 0xffffffff, 0, 0)) or 0, 4)
        o.stub_function(ACTOR_BOUNDS, lambda o: log((96, 0, 0, 0)) or self.seen, 4)
        o.stub_function(o.r32(SMOKE_VT + 0x1c), lambda o: log((93, o.ecx, 0, 0)) or 0, 0)
        o.stub_function(o.r32(JET_VT + 0x1c), lambda o: log((94, o.ecx, 0, 0)) or 0, 0)
        # The windows: the mech's, its pilot's, the screen's, their slots logged.
        self.win_vt = o.alloc(0x100)
        for slot, size, n in ((0x8, 0, 45), (0x28, 4, 44), (0x40, 0, 43)):
            at = o.code(b'\xc3')
            o.stub_function(at, lambda o, n=n: self.mlog.append((n, self.win_id(o.ecx), 0, 0)) or 0, size)
            o.u32(self.win_vt + slot, at)
        at = o.code(b'\xc3')
        o.stub_function(at, lambda o: self.mlog.append((42, self.win_id(o.ecx), o.arg(0) & 0xffffffff, 0)) or 0, 4)
        o.u32(self.win_vt + 0xb0, at)
        self.windows = [o.alloc(0x40) for _ in range(3)]
        for w in self.windows:
            o.write(w, bytes(0x40))
            o.u32(w, self.win_vt)
        # The title and display's calls (only while a window is drawn).
        self.title_mode, self.titles, self.wipes, self.frames, self.shown, self.lines = False, [], [], [], [], []
        when = lambda o: self.title_mode  # noqa: E731
        o.stub_function(SPRINTF, self.sprintf, 0, when)
        o.stub_function(SET_TITLE, lambda o: self.titles.append(self.text(o.arg(0))) or 0, 4, when)
        o.stub_function(TITLE_DRAW, lambda o: 0, 0, when)
        o.stub_function(OBJECT_DISPLAY, lambda o: self.shown.append(o.ecx) or 0, 0, when)
        o.stub_function(PORT_FRAME, lambda o: self.frames.append(o.ecx) or FRAME_MARK, 0, when)
        o.stub_function(PANE_WIPE, lambda o: self.wipes.append((o.arg(0), o.arg(1))) or 0, 0, when)
        o.stub_function(WRITE_STRING, lambda o: self.lines.append(
            (s32(o.arg(1)), s32(o.arg(2)), self.text(o.arg(3)))) or 0, 0x14, when)
        # (test_gvupdate.py's screen: the window's and the elements' memory mapped already by the world's drawing)
        mem_map = o.uc.mem_map

        def map_once(address, size, *rest):
            try:
                o.uc.mem_read(address, size)
            except UcError:
                mem_map(address, size, *rest)
        o.uc.mem_map = map_once
        try:
            GVUpdate.screen_setup(self)
        finally:
            o.uc.mem_map = mem_map
        self.br_reached = {}

        def hit(uc, address, size, name):
            self.br_reached[name] = self.br_reached.get(name, 0) + 1
        for address, name in COVER.items():
            o.uc.hook_add(UC_HOOK_CODE, hit, name, begin=address, end=address)
        # calcExpectedTargetDamage (slot 0x384) stood in for drawTargetDamage: the target logged (92), the answer the
        # round's (fld [cell]; ret 4); the Clan's and Inner Sphere's mech lists the test's.
        self.expected_cell = o.alloc(4)
        self.expected_at = o.code(b'\xd9\x05' + struct.pack('<I', self.expected_cell) + b'\xc2\x04\x00')
        o.uc.hook_add(UC_HOOK_CODE, lambda uc, address, size, _: self.mlog.append(
            (92, o.r32(uc.reg_read(UC_X86_REG_ESP) + 4), 0, 0)), None, begin=self.expected_at, end=self.expected_at)
        self.list_nodes = {}
        for at in (CLAN_LIST, INNER_LIST):
            self.list_nodes[at] = o.alloc(0x18)
            o.write(self.list_nodes[at], bytes(0x18))
            o.u32(at, self.list_nodes[at])
        p.probe_br_lists(0, None, 0, None)
        self.twin = o.alloc(0x200)
        p.probe_gu_setup(fx.POOL_SIZE, fx.MAX_ELEMENTS, fx.MAX_GROUPS)
        p.probe_heap_next_address(self.next_reserve)  # (the port's list and pool took heap addresses the original's did not)
        self.shape_at, self.marker_at, self.render_made, self.rounds = [], 0, 0, {}

    render_reset_list = GVUpdate.reset_list
    render_eye = GVUpdate.set_eye
    compare_list = GVUpdate.compare_list

    def win_id(self, address):
        return self.windows.index(address) if address in self.windows else 9

    def text(self, addr):
        out = bytearray()
        while True:
            byte = self.o.read(addr + len(out), 1)[0]
            if byte == 0:
                return out.decode('latin-1')
            out.append(byte)

    def sprintf(self, o):
        """The CRT's sprintf for display's formats: the words read off the stack in turn."""
        fmt = self.text(o.arg(1))
        numbers = NUMBER_WORDS.get(fmt, set())
        k, strings, out, i = 2, 0, '', 0
        while i < len(fmt):
            c = fmt[i]
            if c != '%':
                out += c
                i += 1
                continue
            if fmt.startswith('%.2f', i):
                lo, hi = o.arg(k), o.arg(k + 1)
                k += 2
                out += crt_fixed(struct.unpack('<d', struct.pack('<II', lo, hi))[0], 2)
                i += 4
            elif fmt[i + 1] == 'd':
                out += str(s32(o.arg(k)))
                k += 1
                i += 2
            elif fmt[i + 1] == 's':
                w = o.arg(k)
                out += '(null)' if w == 0 else '' if strings in numbers else self.text(w)
                strings += 1
                k += 1
                i += 2
            else:
                raise Fail(f'sprintf: a format the test does not know: {fmt!r}')
        o.write(o.arg(0), out.encode('latin-1') + b'\0')
        return len(out)

    # The world as render reads it.
    def render_world(self, rng, a):
        o, p = self.o, self.probe
        length = f32(rng.choice((0.0, 0.016, 0.05, 0.1, 0.25, rng.uniform(0, 0.3))))
        self.turn = rng.randrange(1, 1 << 20)
        paused = int(rng.random() < 0.15)
        old = int(rng.random() < 0.5)
        grid = int(rng.random() < 0.5)
        counts = [rng.randrange(1, 9) for _ in range(6)] + [rng.choice((0, 512))]
        o.write(fx.FRAME_LENGTH, struct.pack('<f', length))
        o.u32(fx.TURN, self.turn)
        o.u32(fx.GAME_PAUSED, paused)
        o.u32(USE_OLD_PROJECT, old)
        o.u32(fx.DRAW_GRID, grid)
        have, use = rng.choice((0, 1, 1)), rng.choice((0, 1, 1))
        if not hasattr(self, 'sound_block'):
            self.sound_block = o.alloc(0x1000)
            o.write(self.sound_block, bytes(0x1000))
        o.u32(SOUND_SYSTEM, self.sound_block if have else 0)
        o.u32(USE_SOUND, use)
        p.probe_gu_sound(have, use)
        scenario = o.alloc(0x300)
        o.write(scenario, bytes(0x300))
        self.shape_at = []
        for k in range(6):
            s = o.alloc(16)
            o.write(s, b'1.10' + struct.pack('<i', counts[k]) + bytes(8))
            o.u32(scenario + 0x260 + 4 * k, s)
            self.shape_at.append(s)
        marker, table = 0, b''
        if counts[6]:
            n = counts[6]
            table = b'1.10' + struct.pack('<i', n) + b''.join(struct.pack('<II', 8 + 8 * n + 0x20 * k, 0) for k in range(n))
            table += b''.join(struct.pack('<I', rng.getrandbits(32)) + bytes(0x1c) for _ in range(n))
            marker = o.alloc(len(table))
            o.write(marker, table)
        self.marker_at = marker
        p.probe_gu_markers(table, len(table))
        o.u32(WAYPOINT_MARKERS, marker)
        o.u32(SCENARIO, scenario)
        rd = lambda at: struct.unpack('<f', o.read(at, 4))[0]  # noqa: E731
        # (probe_gu_world sets the port's factors too: the original's own given back)
        p.probe_gu_world((ctypes.c_float * 7)(length, rd(fx.WUPM), rd(SCENARIO_TIME), rd(0x007de520), rd(0x007a9e30),
                                              rd(0x008093e0), 0.0),
                         (ctypes.c_int32 * 6)(self.turn, paused, 0, old, grid, 1), (ctypes.c_int32 * 6)(*counts[:6]))
        self.render_eye(rng, a)

    # The mech as render reads it.
    def draw_render(self, rng, a):
        o, p = self.o, self.probe
        r = rng.random
        ch = []
        home = s32(o.r32(o.r32(HOME_TEAM) + 8))
        ch.append((0x34, struct.pack('<i', rng.choice((home, home, -1, 0, 1)))))
        ch.append((0x28, struct.pack('<i', rng.choice((0, 1)))))
        flags = o.read(a + 0x5c, 1)[0]
        ch.append((0x5c, bytes([(flags & ~1) | rng.choice((0, 1, 1))])))
        ch.append((0x60, struct.pack('<i', self.turn if r() < 0.6 else rng.choice((0, self.turn - 1)))))
        ch.append((0x78, struct.pack('<i', rng.choice((0, 1, 3, 7, 8, 20)))))
        ch.append((0x7c, struct.pack('<f', f32(rng.choice((0.0, 0.03, 0.06, 0.07, 0.5))))))
        ch.append((0x79c, struct.pack('<i', 1 if r() < 0.2 else 0)))
        ch.append((0x89c, struct.pack('<i', rng.choice((0, 1)))))
        ch.append((0x8b4, struct.pack('<i', rng.choice((0, 0, 1)))))
        boss = s32(o.r32(self.home + 4))
        ch.append((0x194, struct.pack('<b', rng.choice((boss, boss, boss + 1)))))
        jets = rng.choice(((0, 0), (0, 0), (1, 1), (1, 0), (0, 1)))
        ch.append((0x92c, struct.pack('<2I', *[self.fake_jet() if j else 0 for j in jets])))
        smoke = [self.new_smoke() if r() < 0.25 else 0 for _ in range(4)]
        ch.append((0x8fc, struct.pack('<4I', *smoke)))
        self.write_fields(a, ch)
        self.pilot_write(self.pilot_of[a], 0x34, struct.pack('<i', 2) if r() < 0.15 else self.ejected[a])
        ch2 = [(0x38, struct.pack('<f', f32(rng.choice((20.0, 30.0, 35.0, 40.0, 50.0, 55.0, 85.0, float('nan'))))))]
        self.write_fields(a, ch2)
        self.seen, self.revealed = rng.choice((0, 1, 1, 1)), rng.choice((0, 1))
        p.probe_br_seen(self.seen, self.revealed)
        # The pilot's order queue (test_gvupdate.py's: its entries, the player's order).
        pilot = self.pilot_of[a]
        self.pilot_write(pilot, 0xd74, struct.pack('<i', rng.choice((0, 1))))
        self.pilot_write(pilot, 0xd80, struct.pack('<i', rng.choice((0, 0, 1, 3, 15, 16, -1)) & 0xff))
        near = lambda v: f32(v + rng.uniform(-1500, 1500))  # noqa: E731
        px, py, pz = struct.unpack('<3f', o.read(a + 0x18, 12))
        word = lambda: rng.choice((0, 0, 0, rng.getrandbits(32)))  # noqa: E731
        data = b''.join(struct.pack('<I3fII', rng.randrange(1 << 16), near(px), near(py), near(pz), word(), word())
                        for _ in range(16))
        o.write(self.queue_block, data)
        p.probe_gu_queue_block(data)
        self.pilot_write_pointer(pilot, 0xd84, self.queue_block, self.queue_port)
        self.pilot_write(pilot, 0x5a4, struct.pack('<I', rng.randrange(1 << 16)))
        self.pilot_write(pilot, 0x5a4 + 0x24, struct.pack('<3f', near(px), near(py), near(pz)))
        self.pilot_write(pilot, 0x5a4 + 0x130, struct.pack('<II', word(), word()))

    def prepare(self, rng):
        super().prepare(rng)
        o, p = self.o, self.probe
        self.ejected, self.revealed = {}, 0
        # Camera 1 the round's (the world's own stand-in for findCameraFromIDNumber made over).
        o.stub_function(fx.FIND_CAMERA, lambda o: self.orig_eye if s32(o.arg(0)) == 1 and self.camera_there else 0, 4)
        # isRevealed the round's answer for the walkers; the pilots' order queue a block of the test's.
        o.stub_function(IS_REVEALED, lambda o: self.revealed, 0, when=lambda o: o.ecx in self.walkers)
        self.queue_block = o.alloc(0x18 * 16)
        self.queue_port = p.probe_gu_queue_block(bytes(0x18 * 16))
        self.pair(self.queue_block, self.queue_port)
        # The home commander (render's way points are its units').
        self.home, _ = new_commander(self, 'the home commander')
        set_commanders(self, [self.home], self.home)
        for a in self.walkers:
            if not o.r32(a + 0x44):  # (what each team sees of it: a contact record of its own)
                c, pc = self.contacts.add(rng.randrange(3), a, self.o2p[a], rng.choice((1, 2, 3)))
                if self.o2p.get(c) != pc:
                    raise Fail(f'walker {a:#x}: its contact: the original added {c:#x}, the port {pc}')
                self.contacts.write(c, 8, bytes(rng.randrange(3) for _ in range(9)))
                img, ptrs = ctypes.create_string_buffer(0x8a0), (U64 * 64)()
                p.probe_mo_get(self.o2p[a], img, ptrs)
                ptrs[fx.POINTERS[0x44]] = pc
                p.probe_mo_set(self.o2p[a], img.raw, ptrs)
                o.u32(a + 0x44, c)
            self.probe.probe_br_actor(self.o2p[a])
            self.ejected[a] = bytes(o.read(self.pilot_of[a] + 0x34, 4))

    def call_both(self, a, fn, what):
        o, p = self.o, self.probe
        self.fatals_logged()
        try:
            oret = self.call((ON_SCREEN, RENDER, CLOSE)[fn], ecx=a) if fn < 3 else self.call(VITAL, ecx=a, args=(0,))
            pret = p.probe_br_call(self.o2p[a], fn)
        finally:
            self.fatals_ended()
        return s32(oret), pret

    def window_title(self, rng, a, what):
        """MechStatusWindow's draw or display on a mech with a callsign, an interface name and a side."""
        o, p = self.o, self.probe
        pilot = self.pilot_of[a]
        variant = rng.choice((0, 1))
        callsign = rng.choice((None, b'', b'Ace', b'Hawk Eye', b'x' * 30))
        name = rng.choice((None, b'Atlas', b'Mad Cat', b''))
        side = rng.choice((-1, 0, 1))
        color = rng.randrange(256)

        def text(value):
            if value is None:
                return 0
            at = o.alloc(len(value) + 1)
            o.write(at, value + b'\0')
            return at
        saved = (o.r32(pilot + 4), o.r32(a + 0xc4), o.r32(a + 0x34))
        o.u32(pilot + 4, text(callsign)), o.u32(a + 0xc4, text(name)), o.u32(a + 0x34, side & 0xffffffff)
        if variant:
            self.display_ready(a)
        window, port = o.alloc(0x4c8), o.alloc(0x20)
        o.write(window, bytes(0x4c8))
        o.u32(window + 0x494, color), o.u32(window + 0x498, port), o.u32(window + 0x4c0, a)
        self.titles, self.wipes, self.frames, self.shown, self.lines = [], [], [], [], []
        self.title_mode = True
        try:
            o.call(MSW_DISPLAY if variant else MSW_DRAW, ecx=window)
        finally:
            self.title_mode = False
            if variant:
                self.display_done(a)
        o.u32(pilot + 4, saved[0]), o.u32(a + 0xc4, saved[1]), o.u32(a + 0x34, saved[2])
        out, wiped = ctypes.create_string_buffer(0x100), ctypes.c_int32()
        p.probe_br_title(self.o2p[a], variant, callsign, name, side, color, out, ctypes.byref(wiped))
        tag = f'{what}: {"display" if variant else "draw"}'
        self.check(f'{tag}: the title set', self.titles, [out.value.decode('latin-1')])
        if variant:
            self.check(f'{tag}: the pane wiped and its color', self.wipes, [(FRAME_MARK, color)])
            self.check(f'{tag}: aObject::display', self.shown, [window])
            self.check(f'{tag}: the port wiped to', color, wiped.value)
            self.check_lines(a, tag)
        else:
            self.check(f'{tag}: nothing wiped, written or shown', (self.wipes, self.frames, self.shown, self.lines),
                       ([], [], [], []))

    def display_ready(self, a):
        """The stack above the call zeroed, and the ammo totals' entry past the last type."""
        o = self.o
        o.write(STACK_TOP - 0x1000, bytes(0x1000))
        totals, n = o.r32(a + 0x11c), struct.unpack('<b', o.read(a + 0x120, 1))[0]
        self.past_totals = None
        if totals and n >= 0:
            self.past_totals = (totals + 12 * n, bytes(o.read(totals + 12 * n, 12)))
            o.write(totals + 12 * n, bytes(12))

    def display_done(self, a):
        if self.past_totals:
            self.o.write(*self.past_totals)
            self.past_totals = None

    def check_lines(self, a, what):
        out = ctypes.create_string_buffer(0x10000)
        n = self.probe.probe_br_lines(self.o2p[a], out, 0x10000)
        port = []
        for line in out.raw[:n].decode('latin-1').split('\n')[:-1]:
            x, y, text = line.split(' ', 2)
            port.append((int(x), int(y), text))
        if self.lines != port:
            k = next((i for i, (u, v) in enumerate(zip(self.lines, port)) if u != v), min(len(self.lines), len(port)))
            raise Fail(f'{what}: line {k} of {len(self.lines)}/{len(port)}: original '
                       f'{self.lines[k] if k < len(self.lines) else None}, port {port[k] if k < len(port) else None}')
        self.count(f'display\'s lines {len(port)}')

    def draw_display(self, rng, a):
        """The status, armor, structure and parts display reads (kept to put back after the round)."""
        o, p = self.o, self.probe
        c = self.o2p[a]
        kept = {'status': bytes(o.read(a + 0x30, 4))}
        status = rng.choice((0, 0, 1, 2, 3, 4, 5, rng.randrange(6, 28), rng.randrange(41, 256)))
        self.write_fields(a, [(0x30, struct.pack('<i', status))])
        body, nb = o.r32(a + 0xf8), struct.unpack('<b', o.read(a + 0xfc, 1))[0]
        armor, na = o.r32(a + 0x10c), struct.unpack('<b', o.read(a + 0x110, 1))[0]
        kept['body'] = [(i, bytes(o.read(body + 0x14 * i, 0x14))) for i in range(min(nb, 8))] if body else []
        kept['armor'] = bytes(o.read(armor, 8 * na)) if armor and na > 0 else b''
        for i, rec in kept['body']:
            if rng.random() < 0.3:
                b = bytearray(rec)
                struct.pack_into('<f', b, 0xc, f32(rng.choice((0.0, 0.0, -0.0, 1.0, 12.5))))
                b[0x11] = rng.choice((0, 0, 5, 255))
                o.write(body + 0x14 * i, bytes(b))
                p.probe_bm_set_body(c, i, bytes(b))
        for k in range(na if armor else 0):
            if rng.random() < 0.3:
                cur, mx = f32(rng.choice((0.0, -0.0, 3.0, 0.4, 100.0))), rng.choice((0, 7, 255))
                o.write(armor + 8 * k, struct.pack('<f', cur))
                o.write(armor + 8 * k + 4, bytes([mx]))
                p.probe_bm_armor(c, k, cur, mx)
        inv = o.r32(a + 0x114)
        count = o.read(a + 0x118, 2)  # numOther, numWeapons
        items = (count[0] + count[1]) if inv else 0
        kept['items'] = [bytes(o.read(inv + ITEM * i, ITEM)) for i in range(items)]
        clock = struct.unpack('<f', o.read(SCENARIO_TIME, 4))[0]
        for i in range(items):
            if rng.random() < 0.5:
                b = bytearray(kept['items'][i])
                b[1] = rng.choice((b[1], 0, 3, 255))
                struct.pack_into('<i', b, 4, rng.choice((0, 0, 1)))
                struct.pack_into('<f', b, 0x10, f32(rng.choice((0.0, clock, clock + 1.5, clock + 0.1, clock - 2.0))))
                b[0x14] = rng.choice((0xff, 0xff, 0, 3, 7, 8, 10, 30, 200))
                o.write(inv + ITEM * i, bytes(b))
                p.probe_br_item(c, i, bytes(b[:0x18]))
        self.kept = kept

    def put_back(self, a):
        o, p = self.o, self.probe
        c, kept = self.o2p[a], self.kept
        self.write_fields(a, [(0x30, kept['status'])])
        body, armor, inv = o.r32(a + 0xf8), o.r32(a + 0x10c), o.r32(a + 0x114)
        for i, rec in kept['body']:
            o.write(body + 0x14 * i, rec)
            p.probe_bm_set_body(c, i, rec)
        for k in range(len(kept['armor']) // 8):
            rec = kept['armor'][8 * k:8 * k + 8]
            o.write(armor + 8 * k, rec)
            p.probe_bm_armor(c, k, struct.unpack('<f', rec[:4])[0], rec[4])
        for i, rec in enumerate(kept['items']):
            o.write(inv + ITEM * i, rec)
            p.probe_br_item(c, i, rec[:0x18])

    def round(self, rng, r):
        o, p = self.o, self.probe
        a = rng.choice(self.walkers)
        fn = rng.choice((0, 0, 1, 1, 1, 1, 1, 2, 3, 4, 5, 5, 6, 6, 7, 7, 7, 8, 8, 9, 9))
        what = f'round {r}: mech {a:#x}: {NAMES[fn]}'
        self.rounds[fn] = self.rounds.get(fn, 0) + 1
        self.render_world(rng, a)
        self.draw_render(rng, a)
        self.compare_mech(a, f'{what}: drawn')
        if fn >= 6:
            self.bars(rng, a, fn - 6, what)
        elif fn == 4:
            self.window_title(rng, a, what)
        elif fn == 5:
            self.draw_display(rng, a)
            try:
                self.window_title_lines(rng, a, what)
            finally:
                self.put_back(a)
        else:
            if fn == 2:
                pilot = self.pilot_of[a]
                own, pw, scr = 1, 1, rng.choice((0, 1, 1))  # (the original destroys through both windows: it crashes with none)
                o.u32(a + STATUS_WINDOW, self.windows[0] if own else 0)
                o.u32(pilot + PILOT_WINDOW, self.windows[1] if pw else 0)
                o.u32(SCREEN_WINDOW, self.windows[2] if scr else 0)
                for k in range(3):
                    self.pair(self.windows[k], p.probe_br_window_address(k))
                p.probe_br_windows(self.o2p[a], own, pw, scr)
            contact, kept = o.r32(a + 0x44), b''
            if fn == 1 and contact:  # (what each team sees: made up for the call)
                kept = o.read(contact + 8, 3)
                self.contacts.write(contact, 8, bytes(rng.randrange(3) for _ in range(3)))
            if fn == 1:
                self.render_reset_list()
            oret, pret = self.call_both(a, fn, what)
            if fn != 1:
                self.check(f'{what}: the answer', oret, pret)
            if fn == 1:
                self.compare_list(what)
            if fn == 2:
                got = (I32 * 2)()
                p.probe_br_windows_get(self.o2p[a], got)
                pilot = self.pilot_of[a]
                ow = [self.win_id(o.r32(a + STATUS_WINDOW)) + 1 if o.r32(a + STATUS_WINDOW) else 0,
                      self.win_id(o.r32(pilot + PILOT_WINDOW)) + 1 if o.r32(pilot + PILOT_WINDOW) else 0]
                self.check(f'{what}: the windows left', ow, list(got))
                o.u32(pilot + PILOT_WINDOW, 0)
                p.probe_br_windows(self.o2p[a], 0, 0, 0)
                o.u32(SCREEN_WINDOW, 0)
            if kept:
                self.contacts.write(contact, 8, kept)
        self.compare_mech(a, what)
        self.compare_pilots(what)

    def bars(self, rng, a, kind, what):
        """A health bar (MechActor's, or GVAppearance's or PUAppearance's on the mech actor's Appearance fields) or
        drawTargetDamage: the actor's box, the weapons' effectiveness and the mech lists drawn, the draw list compared."""
        o, p = self.o, self.probe
        actor = o.r32(a + 0x1c4)
        r = rng.random
        x, y = f32(rng.uniform(-50, 700)), f32(rng.uniform(-50, 500))
        box = [x, y, f32(x - rng.uniform(0, 40)), f32(y - rng.uniform(0, 60)), f32(x + rng.uniform(0, 40)),
               f32(y + rng.uniform(0, 10))]
        o.write(actor + 0x14, struct.pack('<2f', *box[:2]))
        o.write(actor + 0x28, struct.pack('<4f', *box[2:]))
        p.probe_br_actor_rect(self.o2p[a], (ctypes.c_float * 6)(*box))
        most = f32(rng.choice((0.0, 10.0, rng.uniform(1, 60))))
        working = f32(rng.choice((most, most * 0.5, rng.uniform(0, most), -1.0, most + 1.0, float('nan'),
                                  most * rng.uniform(0.002, 0.02))))  # (the last: a bar under a pixel)
        changes = [(0x144, struct.pack('<2f', most, working))]
        if kind == 1:
            changes.append((0x934, struct.pack('<f', f32(rng.choice((1.0, 10.0, 0.0, rng.uniform(0, 300)))))))
        self.write_fields(a, changes)
        linked = []
        if kind == 1:
            answer = f32(rng.choice((0.0, -1.0, 5.0, 50.0, rng.uniform(0, 300), float('nan'))))
            o.write(self.expected_cell, struct.pack('<f', answer))
            p.probe_br_expected(answer)
            members = [m for m in self.walkers if not o.r32(m + 0x10)]
            lists = [rng.sample(members, rng.randrange(0, min(4, len(members)) + 1)) for _ in range(2)]
            for lst, at in zip(lists, (CLAN_LIST, INNER_LIST)):
                node = self.list_nodes[at]
                o.u32(at, node)
                for k, m in enumerate(lst):
                    o.u32(m + 0x10, lst[k + 1] if k + 1 < len(lst) else 0)
                o.u32(node + 0xc, lst[0] if lst else 0)
                o.u32(node + 0x10, lst[-1] if lst else 0)
            linked = set(lists[0] + lists[1])
            p.probe_br_lists(len(lists[0]), (P * 4)(*[self.o2p[m] for m in lists[0]]), len(lists[1]),
                             (P * 4)(*[self.o2p[m] for m in lists[1]]))
            vt = o.r32(a)
            kept_slot = o.r32(vt + EXPECTED_SLOT)
            o.u32(vt + EXPECTED_SLOT, self.expected_at)
        this = actor
        if kind >= 2:
            o.write(self.twin, bytes(0x200))
            o.write(self.twin, o.read(actor, 0x38))
            this = self.twin
        self.render_reset_list()
        self.fatals_logged()
        try:
            self.call(BARS[kind], ecx=this)
            p.probe_br_bars(self.o2p[a], kind)
        finally:
            self.fatals_ended()
            if kind == 1:
                o.u32(vt + EXPECTED_SLOT, kept_slot)
                for m in linked:
                    o.u32(m + 0x10, 0)
                    p.probe_br_unlink(self.o2p[m])
                for node in self.list_nodes.values():
                    o.u32(node + 0xc, 0)
                    o.u32(node + 0x10, 0)
                p.probe_br_lists(0, None, 0, None)
        self.compare_list(what)

    def window_title_lines(self, rng, a, what):
        """display on the mech as it is (its own callsign, name and side)."""
        o, p = self.o, self.probe
        self.display_ready(a)
        window, port = o.alloc(0x4c8), o.alloc(0x20)
        o.write(window, bytes(0x4c8))
        o.u32(window + 0x494, 0), o.u32(window + 0x498, port), o.u32(window + 0x4c0, a)
        self.titles, self.wipes, self.frames, self.shown, self.lines = [], [], [], [], []
        self.title_mode = True
        try:
            o.call(MSW_DISPLAY, ecx=window)
        finally:
            self.title_mode = False
            self.display_done(a)
        self.check_lines(a, what)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 1500
    start = time.time()
    rng = random.Random(1311)
    t = MechRender(rng)
    o, p = t.o, t.probe
    counts = t.counts
    t.ident_of = {}
    done = 0
    try:
        terrobj_world(t, rng, PACKET_KIND)
        t.make_sides()
        p.probe_bd_hooks()
        t.setup_elementals()
        p.probe_bm_hooks()
        t.compare_all('the sides made')
        t.marine_world(rng)
        t.compare_all('the world made')
        for k in range(8):
            t.piece_world()
            a = t.make_mech(rng.choice(t.idents[MECH]), f'walker {k}', rng)
            if a:
                t.give_mprofile(a, rng.choice(PROFILES), f'walker {k}')
        t.set_network(0)
        t.prepare(rng)
        for r in range(rounds):
            t.round(rng, r)
            done += 1
        p.probe_gu_unhook()
        p.probe_bm_world(f32(0.016), 0.0, 5.0, 10.0, 0.0, 0)
        p.probe_bm_jump_unhook()
        p.probe_bm_unhook()
        p.probe_mr_unhook()
        p.probe_el_unhook()
        p.probe_bd_unhook()
        p.probe_to_unhook()
        p.probe_tr_unhook()
        p.probe_fx_unhook()
        t.pilots_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e} (after {done} rounds: {counts})')
    except UcError as e:
        eip = o.uc.reg_read(UC_X86_REG_EIP)
        finish(False, f'FAIL: the original stopped at {eip:#x} ({e}), after {done} rounds: {counts}')
    fns = ', '.join(f'{NAMES[k]}: {v}' for k, v in sorted(t.rounds.items()))
    missed = [n for n in COVER.values() if n not in t.br_reached]
    finish(not missed, f'{"PASS" if not missed else "FAIL: never reached " + str(missed)}: {done} of {rounds} rounds '
                       f'({fns}; {t.render_made} draw-list elements; {counts}); blocks reached '
                       f'{len(COVER) - len(missed)}/{len(COVER)}; {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
