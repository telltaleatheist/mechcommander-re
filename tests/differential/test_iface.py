"""The interface's part 1 against the original x86 (docs/iface.md, MC1-190): InterfaceObject's constructor, init
(iface.fit, the bar, the floating tags, the key table) and destroy; AddMech, ActivateMech, RemoveMech,
GetMechIconFromID and UpdateInterface; the control bar (AddButton through AddMech, both RemoveButtons,
GetButtonFromIndex and GetButtonFromID, PlaceButtons and DancingButtons frame by frame, resize, display, cleanUp,
InitLances, DestroyLances, GetLanceIconFromID); the lance icons (init from art.fst, getNumActiveMovers, ShowTest,
display).

    .venv/bin/python tests/differential/test_iface.py [rounds] [seed]

Each round: a screen (test_gui.py's), the interface made and compared field by field, an iface.fit written with
random values (some keys left out; some rounds no Parameters block or no file), init on both sides, four groups
under HomeCommander (random ids and mover counts), the lances made, then 120 random calls. After each: the result,
the interface's fields, the bar (its aBaseBar, its object state and children in order), each button and lance
(their fields, object state), danceStep, danceFrames and moveCallback, the calls made of MC1-214's functions
(SetID, IsOurs, DeselectLance, Parser::RemoveSubject), and after display the screen's pixels.

The original's FriendlyMechIcon overrides (init, destroy, draw, display, drawBox: MC1-214's) are aObject's on both
sides: the exe's vtable 0x780ba4 is given aObject's slots, the port's hooks are left unset. The samples (0x73a6f0)
are compared with the dance's start and end on the port's side.

Left out: StartScenario and EndScenario (the tactical map's SetID and the parser are other stories'; the bounds
tests run them), LanceIcon's handleEvent, enter and leave (selection and tags, MC1-214 and MC1-215), what the port
guards (a reserve past 24, a lance id past the eight colors, a group missing): docs/fixes.md.
"""
import ctypes
import os
import random
import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import FAST_FILES, FF_INIT, MAX_FAST_FILES, NUM_FAST_FILES, archives  # noqa: E402
from original import finish  # noqa: E402
from test_gui import Gui, OBJ_CTOR, SCREEN_WINDOW, fail, s32, u  # noqa: E402
from winfiles import install  # noqa: E402

I32, PI32, S = ctypes.c_int32, ctypes.POINTER(ctypes.c_int32), ctypes.c_char_p

IF_CTOR, IF_INIT, IF_DESTROY = 0x006cb820, 0x006cb920, 0x006cc450
ADD_MECH, ACTIVATE, REMOVE, UPDATE, GET_ICON = 0x006d0450, 0x006d05a0, 0x006d05f0, 0x006d0780, 0x006d34d0
BAR_DISPLAY, BAR_RESIZE, CLEAN_UP, REMOVE16, REMOVE_ID = 0x006ca090, 0x006ca2f0, 0x006ca330, 0x006ca420, 0x006ca4e0
FROM_INDEX, FROM_ID, PLACE, INIT_LANCES, DESTROY_LANCES = 0x006ca550, 0x006ca590, 0x006caba0, 0x006cae40, 0x006caf10
LANCE_FROM_ID, DANCE, ACTIVE_MOVERS, SHOW_TEST = 0x006caf50, 0x006ca610, 0x006cb7d0, 0x006cb790
SET_ID, IS_SELECTED, IS_OURS, DESELECT_LANCE = 0x006c9bf0, 0x006d0790, 0x006d0e30, 0x006d0cc0
REMOVE_LANCE, REMOVE_PART, PLAY_SAMPLE = 0x006d3960, 0x006d37b0, 0x0073a6f0
GET_GROUP, GROUP_GET_ID = 0x007368a0, 0x006583e0
ICON_VTABLE, GET_SYSTEM_METRICS = 0x00780ba4, 0x0077a248
THE_INTERFACE, HOME_COMMANDER, OBJECT_LIST, SOUND_SYSTEM = 0x007ab1dc, 0x007dd0a8, 0x007e3718, 0x00809454
INTERFACE_PATH, ART_PATH = 0x007aa7d4, 0x007ab080
DANCE_STEP, DANCE_FRAMES, MOVE_CALLBACK = 0x0080802c, 0x0080802e, 0x00808038
SLOT_X, SLOT_Y, SLOT_W, SLOT_H = 0x14, 0x18, 0x0c, 0x10

OPS = ['AddMech', 'ActivateMech', 'RemoveMech', 'GetMechIconFromID', 'PlaceButtons', 'DancingButtons',
       'RemoveButton16', 'RemoveButtonId', 'GetButtonFromID', 'set528', 'highlight', 'display', 'InitLances',
       'getNumActiveMovers', 'ShowTest', 'UpdateInterface', 'disable', 'cleanUp', 'GetLanceIconFromID', 'resize',
       'ours', 'GetButtonFromIndex', 'parser', 'select']
SIGNATURES = {
    'probe_if_world': ([PI32, PI32], None), 'probe_if_make': ([], None), 'probe_if_init': ([S], I32),
    'probe_if_fields': ([PI32], I32), 'probe_if_bar': ([PI32], I32), 'probe_if_log': ([PI32], I32),
    'probe_if_op': ([I32] * 5, I32), 'probe_if_destroy': ([], None), 'probe_tmap_art_fast': ([S], I32),
    'probe_aobj_pixels': ([I32, S], I32),
}
KEYS = ['Drag Distance', 'Scroll Speed', 'Tac Scroll Speed', 'Scroll Start', 'Shuffle Frames']


def s16(v):
    v &= 0xffff
    return v - 0x10000 if v & 0x8000 else v


class Iface(Gui):
    def __init__(self, folder):
        super().__init__()
        o, p = self.o, self.p
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        self.folder = folder
        self.files = install(o)
        self.log, self.samples = [], []
        self.ours, self.selected, self.disabled = 1, -1, {}
        self.seen = dict(rounds=0, calls=0, frames=0, dances=0, removed=0, lance_removals=0, displays=0, inits_ok=0,
                         fit_missing=0, refused=0, reserve=0)
        # FriendlyMechIcon's overrides are MC1-214's: aObject's slots in its vtable (as the port's unset hooks).
        base = o.alloc(0x4ac)
        o.call(OBJ_CTOR, ecx=base)
        o.write(ICON_VTABLE, o.read(o.r32(base), 77 * 4))
        o.stub_function(SET_ID, self.set_id, 4)
        o.stub_function(IS_SELECTED, lambda o_: int(s32(o_.arg(0)) == self.selected), 4)
        o.stub_function(IS_OURS, self.is_ours, 4)
        o.stub_function(DESELECT_LANCE, lambda o_: self.log.extend([3, s32(o.r32(o_.arg(0) + 4))]) or 0, 4)
        o.stub_function(REMOVE_LANCE, lambda o_: self.log.extend([4, s32(o.r32(o_.arg(0) + 4))]) or 0, 4)
        o.stub_function(REMOVE_PART, lambda o_: self.log.extend([5, s32(o_.arg(0))]) or 0, 4)
        o.stub_function(PLAY_SAMPLE, lambda o_: self.samples.append(o_.arg(0)) or 0, 0x14)
        o.stub_import(GET_SYSTEM_METRICS, lambda o_: 4, 4)
        o.u32(SOUND_SYSTEM, o.alloc(0x40))
        o.u32(OBJECT_LIST, 0)
        # HomeCommander: the exe's getGroup over four groups (the exe's getId), each over four movers (isDisabled
        # scripted).
        self.commander, cvt = o.alloc(0x100), o.alloc(0x100)
        o.u32(self.commander, cvt)
        o.u32(cvt + 0x18, GET_GROUP)
        self.groups, gvt = [o.alloc(0x60) for _ in range(4)], o.alloc(0x40)
        o.u32(gvt + 8, GROUP_GET_ID)
        mvt = o.alloc(0x200)
        o.stub_import(mvt + 0xb8, lambda o_: self.disabled.get(o_.ecx, 0), 0)
        self.movers = [[o.alloc(0x20) for _ in range(4)] for _ in range(4)]
        for g in range(4):
            o.u32(self.groups[g], gvt)
            o.u32(self.commander + 0xc + 4 * g, self.groups[g])
            for m in range(4):
                o.u32(self.movers[g][m], mvt)
        o.u32(HOME_COMMANDER, self.commander)
        # ART.FST for the lance icons' pictures, on both sides.
        art_fst = str(archives()['ART.FST'])
        slots = o.alloc(8)
        o.u32(FAST_FILES, slots)
        o.u32(MAX_FAST_FILES, 1)
        o.u32(NUM_FAST_FILES, 0)
        a = s32(o.call(FF_INIT, stack_args=(self.cstr(art_fst),)))
        c = p.probe_tmap_art_fast(art_fst.encode())
        if a != c:
            fail(f'FastFileInit ART.FST: port {c}, original {a}')
        o.write(ART_PATH, b'data\\art\\\0')

    def cstr(self, text):
        b = text.encode('latin-1') + b'\0'
        a = self.o.alloc(len(b))
        self.o.write(a, b)
        return a

    def set_id(self, o_):
        self.o.u32(o_.ecx + 0x4ac, o_.arg(0))
        self.log.extend([1, s32(o_.arg(0))])
        return 0

    def is_ours(self, o_):
        self.log.extend([2, s16(o_.arg(0))])
        return self.ours

    # --- the original's state, in the probe's order
    def vslot(self, obj, slot, *args):
        return s32(self.o.call(self.o.r32(self.o.r32(obj) + slot), ecx=obj, stack_args=[u(a) for a in args]))

    def part(self, icon):
        return s32(self.o.r32(icon + 0x4ac)) if icon else -1

    def orig_fields(self):
        o, f = self.o, self.iface
        i32 = lambda off: s32(o.r32(f + off))  # noqa: E731
        i16 = lambda off: s16(o.r32(f + off))  # noqa: E731
        out = [i32(0), i32(4), i32(8), i16(0xc), i16(0xe), i32(0x10), i32(0x14), i32(0x18), i16(0x1c), i32(0x20),
               i32(0x24), i32(0x28), int(i32(0x2c) != 0), int(i32(0x30) != 0)]
        out += [self.part(o.r32(f + 0x34 + 4 * k)) for k in range(24)]
        out += [i32(0x94), i32(0x98), int(i32(0x9c) != 0), i32(0xa0), i32(0xa4), i16(0xa8), i16(0xaa), i16(0xac),
                i16(0xae), i32(0xb0), i32(0xb4)]
        out += [i32(0xb8 + 4 * k) for k in range(12)] + [i32(0xe8 + 4 * k) for k in range(4)]
        out += [i16(0xf8), i32(0xfc), i32(0x100), i32(0x104), i32(0x108), i32(0x10c), i32(0x110), int(i32(0x114) != 0)]
        out += [i32(0x118 + 4 * k) for k in range(77)]
        out += [i32(0x24c), int(i32(0x250) != 0)] + [int(i32(0x254 + 4 * k) != 0) for k in range(12)]
        return out + [i32(0x284), i32(0x288)]

    def port_fields(self):
        out = (I32 * 400)()
        n = self.p.probe_if_fields(out)
        return list(out[:n])

    def bar(self):
        return self.o.r32(self.iface + 0x30)

    def child_kind(self, c):
        bar = self.bar()
        for i in range(4):
            if c and self.o.r32(bar + 0x4e4 + 4 * i) == c:
                return 100 + i
        return self.part(c) if c and self.o.r32(c) == ICON_VTABLE else -1

    def object_state(self, a):
        o = self.o
        out = [self.vslot(a, SLOT_X), self.vslot(a, SLOT_Y), self.vslot(a, SLOT_W), self.vslot(a, SLOT_H),
               s32(o.r32(a + 0x1c)), s32(o.r32(a + 0x54)), s32(o.r32(a + 0x470))]
        return out + [self.child_kind(o.r32(a + 0x74 + 4 * k)) for k in range(min(max(out[-1], 0), 255))]

    def orig_bar(self):
        o, bar = self.o, self.bar()
        base = bar + 0x4f4
        out = [s16(o.r32(base))] + [s32(o.r32(base + k)) for k in (4, 8, 0xc, 0x10, 0x14, 0x18, 0x1c)]
        out += [s32(o.r32(bar + 0x4b0))] + self.object_state(bar)
        for k in range(12):
            icon = o.r32(bar + 0x4b4 + 4 * k)
            if not icon:
                out.append(-1)
                continue
            out += [s32(o.r32(icon + off)) for off in (0x4ac, 0x51c, 0x518, 0x520, 0x524, 0x528)]
            out += self.object_state(icon)
        for k in range(4):
            lance = o.r32(bar + 0x4e4 + 4 * k)
            if not lance:
                out.append(-1)
                continue
            g = o.r32(lance + 0x4ac)
            out += [s32(o.r32(lance + 0x4b0)), s32(o.r32(g + 4)) if g else -1, s32(o.r32(lance + 0x4b4)),
                    s32(o.r32(lance + 0x4cc))]
            out += self.object_state(lance)
        return out + [o.read(DANCE_STEP, 1)[0], s16(o.r32(DANCE_FRAMES)), int(o.r32(MOVE_CALLBACK) != 0)]

    def port_bar(self):
        out = (I32 * 2000)()
        n = self.p.probe_if_bar(out)
        return list(out[:n])

    def compare(self, what, pixels=False):
        a, b = self.orig_fields(), self.port_fields()
        if a != b:
            diffs = [f'#{k}: port {b[k]} original {a[k]}' for k in range(min(len(a), len(b))) if a[k] != b[k]]
            fail(f'{what}: the interface: {"; ".join(diffs[:8]) or f"lengths {len(b)} / {len(a)}"}')
        if self.bar():
            a, b = self.orig_bar(), self.port_bar()
            if a != b:
                diffs = [f'#{k}: port {b[k]} original {a[k]}' for k in range(min(len(a), len(b))) if a[k] != b[k]]
                fail(f'{what}: the bar: {"; ".join(diffs[:8]) or f"lengths {len(b)} / {len(a)}"}\n'
                     f'  port {b}\n  orig {a}')
        out = (I32 * 4000)()
        n = self.p.probe_if_log(out)
        if list(out[:n]) != self.log:
            fail(f'{what}: calls: port {list(out[:n])}, original {self.log}')
        self.log = []
        if pixels:
            want = self.orig_pixels(-1)
            got = ctypes.create_string_buffer(len(want))
            self.p.probe_aobj_pixels(-1, got)
            if got.raw != want:
                k = next(i for i in range(len(want)) if got.raw[i] != want[i])
                fail(f'{what}: the screen differs first at ({k % self.w}, {k // self.w}): port {got.raw[k]}, '
                     f'original {want[k]}')

    # --- one call on both sides
    def op(self, name, a=0, b=0, c=0, d=0):
        o, f, bar = self.o, self.iface, self.bar()
        k = OPS.index(name)
        want = 0
        if name == 'AddMech':
            want = s32(o.call(ADD_MECH, ecx=f, stack_args=[u(a), u(b), u(c), u(d)]))
        elif name in ('ActivateMech', 'RemoveMech'):
            o.call(ACTIVATE if name == 'ActivateMech' else REMOVE, ecx=f, stack_args=[u(a)])
        elif name == 'GetMechIconFromID':
            want = self.part(o.call(GET_ICON, ecx=f, stack_args=[u(a)]))
        elif name == 'PlaceButtons':
            o.call(PLACE, ecx=bar, stack_args=[a])
        elif name == 'DancingButtons':
            o.call(DANCE)
        elif name in ('RemoveButton16', 'RemoveButtonId'):
            want = s32(o.call(REMOVE16 if name == 'RemoveButton16' else REMOVE_ID, ecx=bar, stack_args=[u(a)]))
        elif name == 'GetButtonFromID':
            want = self.part(o.call(FROM_ID, ecx=bar, stack_args=[u(a)]))
        elif name == 'set528':
            icon = o.call(FROM_ID, ecx=bar, stack_args=[u(a)])
            if icon:
                o.u32(icon + 0x528, u(b))
        elif name == 'highlight':
            o.u32(bar + 0x4f4 + 8, u(a))
            o.u32(bar + 0x4f4 + 0xc, u(b))
            self.selected = c
        elif name == 'display':
            o.call(BAR_DISPLAY, ecx=bar)
        elif name == 'InitLances':
            want = s32(o.call(INIT_LANCES, ecx=bar))
        elif name in ('getNumActiveMovers', 'ShowTest'):
            lance = o.r32(bar + 0x4e4 + 4 * a)
            if not lance:
                want = -9 if name == 'getNumActiveMovers' else 0
            else:
                want = s32(o.call(ACTIVE_MOVERS if name == 'getNumActiveMovers' else SHOW_TEST, ecx=lance))
                if name == 'ShowTest':
                    want = 0
        elif name == 'UpdateInterface':
            o.call(UPDATE, ecx=f)
        elif name == 'disable':
            self.disabled[self.movers[a][b]] = c
        elif name == 'cleanUp':
            o.call(CLEAN_UP if a == 0 else DESTROY_LANCES, ecx=bar)
        elif name == 'GetLanceIconFromID':
            lance = o.call(LANCE_FROM_ID, ecx=bar, stack_args=[u(a)])
            want = next((i for i in range(4) if lance and o.r32(bar + 0x4e4 + 4 * i) == lance), -1)
        elif name == 'resize':
            o.call(BAR_RESIZE, ecx=bar, stack_args=[u(a), u(b)])
        elif name == 'ours':
            self.ours = a
        elif name == 'GetButtonFromIndex':
            icon = o.call(FROM_INDEX, ecx=bar, stack_args=[u(a)])
            want = next((i for i in range(12) if icon and o.r32(bar + 0x4b4 + 4 * i) == icon), -1)
        elif name == 'parser':
            o.u32(f + 0x2c, o.alloc(0x50) if a else 0)
        elif name == 'select':
            o.u32(f + 0xb8 + 4 * a, u(b))
            o.write(f + 0xc, struct.pack('<h', c))
        got = self.p.probe_if_op(k, a, b, c, d)
        return want, got

    def check(self, what, name, *args, pixels=False):
        before = self.port_bar()[-1] if self.bar() else 0
        want, got = self.op(name, *args)
        if want != got:
            fail(f'{what}: {name}{args}: port {got}, original {want}')
        self.seen['calls'] += 1
        after = self.port_bar()[-1] if self.bar() else 0
        expect = ([0x42] if not before and after else []) + ([0x43] if before and not after else [])
        if self.samples != expect:
            fail(f'{what}: {name}{args}: samples: original {[hex(s) for s in self.samples]}, port '
                 f'{[hex(s) for s in expect]}')
        self.samples = []
        self.compare(f'{what}: {name}{args}', pixels)
        return got

    # --- a round
    def write_fit(self, r):
        path = os.path.join(self.folder, 'iface.fit')
        if os.path.exists(path):
            os.remove(path)
        kind = r.random()
        if kind < 0.06:
            self.seen['fit_missing'] += 1
            return
        lines = ['FITini', '']
        lines.append('[Info]' if kind < 0.12 else '[Parameters]')
        values = {'Drag Distance': r.randrange(1, 30), 'Scroll Speed': r.randrange(1, 12),
                  'Tac Scroll Speed': r.randrange(1, 12), 'Scroll Start': r.randrange(0, 2000),
                  'Shuffle Frames': r.choice([1, 2, 3, 5, 8, 15, 20])}
        for key in KEYS:
            if r.random() < 0.85:
                lines.append(f's {key}={values[key]}')
        lines += ['FITend', '']
        Path(path).write_text('\r\n'.join(lines), encoding='latin-1')

    def run_round(self, r, rnd):
        o, p = self.o, self.p
        self.reset_objects(1, 640, 480, r.randrange(256))
        want, got = Gui.op(self, 'init', 0, 0, 0, 640, 480)
        if want != got:
            fail(f'round {rnd}: the screen window init: {got}, original {want}')
        ids = r.sample(range(0, 6), 4)
        counts = [r.randrange(0, 5) for _ in range(4)]
        self.disabled = {}
        for g in range(4):
            o.u32(self.groups[g] + 4, ids[g])
            o.u32(self.groups[g] + 8, counts[g])
            for m in range(4):
                o.u32(self.groups[g] + 0xc + 4 * m, self.movers[g][m] if m < counts[g] else 0)
        o.u32(MOVE_CALLBACK, 0)
        o.write(DANCE_STEP, b'\0')
        o.write(DANCE_FRAMES, b'\0\0')
        p.probe_if_world((I32 * 4)(*ids), (I32 * 4)(*counts))
        self.ours, self.selected, self.log, self.samples = 1, -1, [], []
        # Made.
        self.iface = o.alloc(0x28c)
        o.call(IF_CTOR, ecx=self.iface)
        o.u32(THE_INTERFACE, self.iface)
        p.probe_if_make()
        what = f'round {rnd}'
        self.compare(f'{what}: made')
        # init.
        self.write_fit(r)
        # (interfacePath is 80 characters: the file is read from the working folder, the round's own)
        o.write(INTERFACE_PATH, b'\0')
        want = s32(o.call(IF_INIT, ecx=self.iface))
        got = p.probe_if_init(b'')
        if want != got:
            fail(f'{what}: init: port {got}, original {want}')
        self.compare(f'{what}: init')
        if want != 0:
            o.call(IF_DESTROY, ecx=self.iface)
            p.probe_if_destroy()
            return
        self.seen['inits_ok'] += 1
        self.check(what, 'InitLances')
        parts = list(range(1, 40))
        r.shuffle(parts)
        made = []
        for step in range(120):
            w = f'{what} step {step}'
            bar = self.bar()
            num = s32(o.r32(bar + 0x4f4 + 4))
            on_bar = [s32(o.r32(o.r32(bar + 0x4b4 + 4 * k) + 0x4ac)) for k in range(num)]
            dancing = o.r32(MOVE_CALLBACK) != 0
            if dancing:
                self.seen['frames'] += 1
                self.check(w, 'DancingButtons', pixels=r.random() < 0.05)
                continue
            lances_up = all(o.r32(bar + 0x4e4 + 4 * k) for k in range(4))
            pick = r.random()
            any_part = r.choice(made + [99]) if made else 99
            if pick < 0.22 and parts:
                part = parts.pop()
                reserve = s32(o.r32(self.iface + 0x94))
                onbar = 1 if r.random() < 0.85 or reserve >= 20 else 0
                if num >= 12 and onbar:
                    self.seen['refused'] += 1
                self.seen['reserve'] += 1 - onbar
                lance = r.choice(ids + [r.randrange(0, 6)])
                self.check(w, 'AddMech', part, lance, int(r.random() < 0.7), onbar)
                made.append(part)
            elif pick < 0.30:
                self.check(w, 'ActivateMech', any_part)
            elif pick < 0.38 and lances_up:
                if self.check(w, 'PlaceButtons', 1 if r.random() < 0.6 else 0) == 0 and o.r32(MOVE_CALLBACK):
                    self.seen['dances'] += 1
            elif pick < 0.46:
                part = any_part
                icon = o.call(FROM_ID, ecx=bar, stack_args=[u(part)])
                if icon and o.r32(icon + 0x528):
                    lance = o.call(LANCE_FROM_ID, ecx=bar, stack_args=[o.r32(icon + 0x51c)])
                    if not lance:
                        continue  # (the original's Assert: an icon whose lance has no lance icon)
                    self.seen['lance_removals'] += 1
                self.check(w, 'RemoveMech', part)
                self.seen['removed'] += 1
            elif pick < 0.50:
                self.check(w, 'set528', r.choice(on_bar) if on_bar else 99, r.choice([0, 1]))
            elif pick < 0.54:
                self.check(w, 'disable', r.randrange(4), r.randrange(4), r.choice([0, 1]))
            elif pick < 0.58:
                self.check(w, 'select', r.randrange(12), r.choice(made + [0]) if made else 0, r.randrange(0, 13))
            elif pick < 0.61:
                self.check(w, 'ours', r.choice([0, 1, 1]))
            elif pick < 0.64:
                self.check(w, 'parser', r.choice([0, 1]))
            elif pick < 0.70 and lances_up:
                ids_shown = on_bar + [-1, 99]
                self.check(w, 'highlight', r.choice(ids_shown), r.choice(ids_shown), r.choice(ids_shown))
                self.seen['displays'] += 1
                self.check(w, 'display', pixels=True)
            elif pick < 0.74:
                self.check(w, 'RemoveButton16', r.randrange(0, 14))  # (below 0 both crash: buttons[-1] is dancing)
            elif pick < 0.77:
                self.check(w, 'RemoveButtonId', any_part)
            elif pick < 0.81:
                self.check(w, 'GetButtonFromID', any_part)
            elif pick < 0.84:
                self.check(w, 'GetMechIconFromID', any_part)
            elif pick < 0.87:
                self.check(w, 'GetButtonFromIndex', r.randrange(-2, 14))
            elif pick < 0.90 and lances_up:
                self.check(w, r.choice(['getNumActiveMovers', 'ShowTest']), r.randrange(4))
            elif pick < 0.92:
                self.check(w, 'GetLanceIconFromID', r.randrange(-1, 7))
            elif pick < 0.94:
                self.check(w, 'resize', r.randrange(-5, 700), r.randrange(-5, 100))
            elif pick < 0.97:
                self.check(w, 'UpdateInterface')
            elif not o.r32(MOVE_CALLBACK):
                self.check(w, 'cleanUp', 1)
                self.check(w, 'InitLances')
        while o.r32(MOVE_CALLBACK):
            self.seen['frames'] += 1
            self.check(f'{what} last dance', 'DancingButtons')
        self.check(what, 'cleanUp', 0)
        o.call(IF_DESTROY, ecx=self.iface)
        p.probe_if_destroy()
        o.u32(self.iface + 0x30, 0)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 12
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 190)
    with tempfile.TemporaryDirectory(prefix='mcg-iface-', dir=os.environ.get('MCG_TEST_TMP')) as folder:
        t = Iface(folder)
        os.chdir(folder)
        for rnd in range(rounds):
            t.run_round(r, rnd)
            t.seen['rounds'] += 1
    s = t.seen
    finish(True, f'OK: {s["calls"]} calls in {s["rounds"]} rounds ({s["inits_ok"]} inits read a file, '
                 f'{s["fit_missing"]} with none; {s["dances"]} dances over {s["frames"]} frames; {s["removed"]} '
                 f'removals, {s["lance_removals"]} by the lance; {s["displays"]} displays; {s["refused"]} buttons '
                 f'past twelve, {s["reserve"]} in reserve), against the original')


if __name__ == '__main__':
    main()
