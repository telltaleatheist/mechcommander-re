"""The interface against the original x86 (docs/iface.md, MC1-190 and MC1-214): InterfaceObject's constructor, init
(iface.fit, the bar, the floating tags, the key table) and destroy; AddMech, ActivateMech, RemoveMech,
GetMechIconFromID and UpdateInterface; the control bar (AddButton through AddMech, both RemoveButtons,
GetButtonFromIndex and GetButtonFromID, PlaceButtons and DancingButtons frame by frame, resize, display, cleanUp,
InitLances, DestroyLances, GetLanceIconFromID); the lance icons (init from art.fst, getNumActiveMovers, ShowTest,
display); the unit buttons (init, SetID with their damage pictures, draw, display, enter, leave, drawBox, flash and
mechIconHandleEvent's grab, choose and order paths); the selection (IsSelected both ways, Select and Deselect of
units, enemies and lances, ClearMechSelection, IsOurs, JumperSelected, AnySelected, SelectVisibleMechs, setPoint);
the parser (AddSubject and RemoveSubject both ways, IsSubject, GetSubject, ClearSubjects, SendTacOrder sorted and
not, AddObjectLoc, PatrolUp, TraverseUp).

    .venv/bin/python tests/differential/test_iface.py [rounds] [seed]

Each round: a screen (test_gui.py's), 40 units at random (parts 0x200 on, in MoverRoster; their virtuals answer
from scripted words, their events and orders logged), the interface made and compared field by field, an iface.fit
written with random values (some keys left out; some rounds no Parameters block or no file), init on both sides,
four groups under HomeCommander (random ids, up to four units each), the lances made, the parser, then 120 steps of
random calls. After each: the result, the interface's and the parser's fields, the bar (its aBaseBar, its object
state and children in order), each button (its fields, object state, colors, and its three ports' pixels as CRC-32)
and lance, danceStep, danceFrames and moveCallback, the units' events and orders, and after display the screen's
pixels. Both sides read art.pak, ART.FST, the white font and a palette's fade tables.

The samples (0x73a6f0) are compared with the dance's start and end on the port's side; the parser's and the
buttons' samples are not (the port's SoundSystem plays them, off here).

Left out, as the original would crash or as other stories hold them (tests/test_iface_bounds.cpp runs most):
StartScenario and EndScenario (the tactical map's SetID is another story's), setUnit and the button's lance orders
0x29..0x2c (Commander::setGroup reaches the pilots), its tactical map order 0x33 (SetDisplayType, MC1-208), its
camera (event 6, order 0x4a), LanceIcon's handleEvent, enter and leave (MC1-215), parts with no object chosen or put
on the bar, orders to groups of more than one unit (they go to the pilots' queues), jumps (CalcJumpGoals reads the
map), and what the port guards (docs/fixes.md).
"""
import ctypes
import os
import random
import struct
import sys
import tempfile
import zlib
from pathlib import Path

from unicorn.x86_const import UC_X86_REG_ESP

sys.path.insert(0, str(Path(__file__).parent))
from heaps import SYSTEM_HEAP  # noqa: E402
from fastfiles import FAST_FILES, FF_INIT, MAX_FAST_FILES, NUM_FAST_FILES, archives  # noqa: E402
from original import ROOT, finish  # noqa: E402
from test_gui import Gui, OBJ_CTOR, SCREEN_WINDOW, fail, s32, u  # noqa: E402
from winfiles import fst_entries, install  # noqa: E402

I32, PI32, S = ctypes.c_int32, ctypes.POINTER(ctypes.c_int32), ctypes.c_char_p

IF_CTOR, IF_INIT, IF_DESTROY = 0x006cb820, 0x006cb920, 0x006cc450
ADD_MECH, ACTIVATE, REMOVE, UPDATE, GET_ICON = 0x006d0450, 0x006d05a0, 0x006d05f0, 0x006d0780, 0x006d34d0
BAR_DISPLAY, BAR_RESIZE, CLEAN_UP, REMOVE16, REMOVE_ID = 0x006ca090, 0x006ca2f0, 0x006ca330, 0x006ca420, 0x006ca4e0
FROM_INDEX, FROM_ID, PLACE, INIT_LANCES, DESTROY_LANCES = 0x006ca550, 0x006ca590, 0x006caba0, 0x006cae40, 0x006caf10
LANCE_FROM_ID, DANCE, ACTIVE_MOVERS, SHOW_TEST = 0x006caf50, 0x006ca610, 0x006cb7d0, 0x006cb790
PLAY_SAMPLE, PLAY_BETTY = 0x0073a6f0, 0x0073a9b0
# MC1-214: the selection, the parser, the buttons.
IS_SELECTED, IS_SELECTED_GROUP, SELECT_MECH, DESELECT_MECH = 0x006d0790, 0x006d07d0, 0x006d0810, 0x006d09c0
SELECT_ENEMY, DESELECT_ENEMY, SELECT_LANCE, DESELECT_LANCE = 0x006d0b10, 0x006d0b70, 0x006d0bb0, 0x006d0cc0
CLEAR_SELECTION, IS_OURS, JUMPER, ANY_SELECTED, SET_POINT = 0x006d0d70, 0x006d0e30, 0x006d2c00, 0x006d2f70, 0x006d3180
PARSER_CTOR, PARSER_INIT, ADD_PART, ADD_GROUP, GET_SUBJECT = 0x006d3530, 0x006d3580, 0x006d35d0, 0x006d3630, 0x006d3700
IS_PART, IS_GROUP, REMOVE_PART, REMOVE_GROUP, CLEAR_SUBJECTS = 0x006d3720, 0x006d3770, 0x006d37b0, 0x006d3960, 0x006d39d0
SEND_ORDER, ORDER_INIT, ORDER_INIT3, ORDER_DESTROY = 0x006d3b90, 0x006c54e0, 0x006c5510, 0x006c7a30
ICON_HANDLE_EVENT, DRAW_BOX, GROUP_GET_POINT, GROUP_ORDER = 0x006c7f90, 0x006c9840, 0x00658400, 0x00667f40
SELECT_VISIBLE, ADD_LOC, PATROL_UP, TRAVERSE_UP = 0x006d08a0, 0x006d3a00, 0x006d4000, 0x006d4090
CLAN_LIST, IS_LIST, HOME_TEAM = 0x007e371c, 0x007e3720, 0x007e4944
MOVER_ROSTER, GAME_PALETTE, ART_FILE, WHITE_FONT = 0x007dfec0, 0x007f09a8, 0x007ab20c, 0x007ab178
FILE_NEW, PAK_CTOR, PAK_OPEN = 0x006453a0, 0x0064d110, 0x0064d170
ORDER_SIZE, UNITS, HAZE = 0x138, 40, 2
GET_GROUP, GROUP_GET_ID = 0x007368a0, 0x006583e0
ICON_VTABLE, GET_SYSTEM_METRICS, SET_CAPTURE, RELEASE_CAPTURE = 0x00780ba4, 0x0077a248, 0x0077a284, 0x0077a288
SLOT_DRAW, SLOT_ENTER, SLOT_LEAVE, SLOT_DISPLAY = 0x40, 0xa4, 0xa8, 0xc8
THE_INTERFACE, HOME_COMMANDER, OBJECT_LIST, SOUND_SYSTEM = 0x007ab1dc, 0x007dd0a8, 0x007e3718, 0x00809454
INTERFACE_PATH, ART_PATH = 0x007aa7d4, 0x007ab080
DANCE_STEP, DANCE_FRAMES, MOVE_CALLBACK = 0x0080802c, 0x0080802e, 0x00808038
SLOT_X, SLOT_Y, SLOT_W, SLOT_H = 0x14, 0x18, 0x0c, 0x10

OPS = ['AddMech', 'ActivateMech', 'RemoveMech', 'GetMechIconFromID', 'PlaceButtons', 'DancingButtons',
       'RemoveButton16', 'RemoveButtonId', 'GetButtonFromID', 'set528', 'highlight', 'display', 'InitLances',
       'getNumActiveMovers', 'ShowTest', 'UpdateInterface', 'disable', 'cleanUp', 'GetLanceIconFromID', 'resize',
       'IsSelected', 'GetButtonFromIndex', 'parser', 'select', 'SelectMech', 'DeselectMech', 'SelectEnemy',
       'DeselectEnemy', 'SelectLance', 'DeselectLance', 'ClearMechSelection', 'IsOurs', 'JumperSelected', 'AnySelected',
       'setPoint', 'IsSelectedGroup', 'AddSubject', 'AddSubjectGroup', 'RemoveSubject', 'RemoveSubjectGroup',
       'IsSubject', 'IsSubjectGroup', 'ClearSubjects', 'GetSubject', 'SendTacOrder', 'iconDraw', 'iconDisplay',
       'iconEnter', 'iconLeave', 'tick', 'event', 'drawBox', 'flash', 'SelectVisibleMechs', 'AddObjectLoc',
       'PatrolUp', 'TraverseUp']
SIGNATURES = {
    'probe_if_world': ([PI32, PI32], None), 'probe_if_make': ([], None), 'probe_if_init': ([S], I32),
    'probe_if_fields': ([PI32], I32), 'probe_if_bar': ([PI32], I32), 'probe_if_log': ([PI32], I32),
    'probe_if_op': ([I32] * 5, I32), 'probe_if_destroy': ([], None), 'probe_tmap_art_fast': ([S], I32),
    'probe_aobj_pixels': ([I32, S], I32), 'probe_if_unit': ([I32, PI32], None), 'probe_if_tick': ([ctypes.c_uint32], None),
    'probe_if_art': ([ctypes.c_void_p, S, I32, I32, S, I32], None), 'probe_pak_new': ([], ctypes.c_void_p),
    'probe_pak_open': ([ctypes.c_void_p, S, I32], I32), 'probe_if_lists': ([PI32, I32, I32, I32], None),
}
# Orders the parser's SendTacOrder is given here (no jump, so no jump goals: CalcJumpGoals is the map's).
ORDER_CODES = [0xa, 0xc, 0xd, 0xf, 0x10, 0x12, 0x16]
# Unit k's layout for probe_if_unit (its offsets in the original's object; scratch words from +0x300 answer the
# virtuals): see unit().
U_DISABLED, U_VISIBLE, U_REFIT, U_JUMP, U_REFIT_POINTS, U_EFFECT, U_NAME, U_TYPE, U_WHERE = (
    0x300, 0x304, 0x308, 0x30c, 0x310, 0x314, 0x318, 0x31c, 0x320)
NAMES = [b'Alpha', b'Bravo Two', b'', b'Hunchback IIC']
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
        self.seen = dict(rounds=0, calls=0, frames=0, dances=0, removed=0, lance_removals=0, displays=0, inits_ok=0,
                         fit_missing=0, refused=0, reserve=0, orders=0)
        self.seen['unit events'] = 0
        o.stub_function(PLAY_SAMPLE, lambda o_: self.samples.append(o_.arg(0)) or 0, 0x14)
        o.stub_function(PLAY_BETTY, lambda o_: self.samples.append(0x1000 | o_.arg(0)) or 0, 4)
        o.stub_import(GET_SYSTEM_METRICS, lambda o_: 4, 4)
        o.stub_import(SET_CAPTURE, lambda o_: 0, 4)
        o.stub_import(RELEASE_CAPTURE, lambda o_: 1, 0)
        o.u32(SOUND_SYSTEM, o.alloc(0x40))
        # The object list: only MoverRoster's parts are looked up (below 0x1000 it reads nothing of the list).
        o.u32(OBJECT_LIST, o.alloc(0x40))
        # HomeCommander: the exe's getGroup over four groups (the exe's getId and getPoint), each over four units.
        self.commander, cvt = o.alloc(0x100), o.alloc(0x100)
        o.u32(self.commander, cvt)
        o.u32(cvt + 0x18, GET_GROUP)
        self.groups, gvt = [o.alloc(0x60) for _ in range(4)], o.alloc(0x40)
        o.u32(gvt + 8, GROUP_GET_ID)
        o.u32(gvt + 0x24, GROUP_GET_POINT)
        o.u32(gvt + 0x34, GROUP_ORDER)  # (only for a group of none here: orders_ok)
        for g in range(4):
            o.u32(self.groups[g], gvt)
            o.u32(self.commander + 0xc + 4 * g, self.groups[g])
        o.u32(HOME_COMMANDER, self.commander)
        # The units: their virtuals read the answers from the object's scratch words; events and orders logged.
        mvt = o.alloc(0x400)
        def word(off):
            return struct.pack('<I', off)
        get = lambda off, pop=0: o.code(b'\x8b\x81' + word(off) + (b'\xc2' + struct.pack('<H', pop) if pop else b'\xc3'))  # noqa: E731
        for slot, off in ((0x10, U_TYPE), (0xb8, U_DISABLED), (0x110, 0x124), (0x18c, U_VISIBLE), (0x33c, U_JUMP),
                          (0x368, U_NAME)):
            o.u32(mvt + slot, get(off))
        o.u32(mvt + 0x2f8, get(U_REFIT, 4))
        o.u32(mvt + 0x1b0, o.code(b'\xd9\x81' + word(U_REFIT_POINTS) + b'\xc3'))
        o.u32(mvt + 0x274, o.code(b'\xd9\x81' + word(U_EFFECT) + b'\xc3'))
        o.u32(mvt + 0x6c, o.code(b'\x8b\x44\x24\x04' + b''.join(
            b'\x8b\x91' + word(U_WHERE + k) + b'\x89\x50' + bytes([k]) for k in (0, 4, 8)) + b'\xc2\x04\x00'))
        o.stub_import(mvt + 0x24, self.unit_event, 4)
        o.stub_import(mvt + 0x1e8, self.unit_order, ORDER_SIZE + 8)
        self.units, self.pilots = [o.alloc(0x400) for _ in range(UNITS)], [o.alloc(0x80) for _ in range(UNITS)]
        self.pictures = [self.cstr(f'PILOT{n:02d}.tga') for n in range(20)]
        self.names = []
        for name in NAMES:
            self.names.append(o.alloc(16))
            o.write(self.names[-1], name + b'\0')
        for k in range(UNITS):
            a = self.units[k]
            o.u32(a, mvt)
            o.u32(a + 0xf8, o.alloc(8 * 0x14))
            o.u32(a + 0x10c, o.alloc(16 * 8))
            o.u32(a + U_TYPE, o.alloc(0x40))
        self.by_op = {}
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
        # The damage pictures there: mechs' mi%02i.shp, the others' vi%i.shp.
        names = {n.split('\\')[-1].lower() for _, _, _, n in fst_entries(art_fst)}
        self.mech_icons = sorted(int(n[2:4]) for n in names if n.startswith('mi') and n.endswith('.shp') and n[2:4].isdigit())
        self.vehicle_icons = sorted(int(n[2:-4]) for n in names if n.startswith('vi') and n.endswith('.shp') and n[2:-4].isdigit())
        if not self.mech_icons or not self.vehicle_icons or 'guiub00.tga' not in names:
            fail(f'ART.FST: mech pictures {self.mech_icons}, vehicle pictures {self.vehicle_icons}')
        # art.pak (the buttons' pictures), the white font, the palette's fade tables, on both sides.
        art = str(next(f for f in (ROOT / 'game' / 'install' / 'data' / 'art').iterdir() if f.name.upper() == 'ART.PAK'))
        o.u32(SYSTEM_HEAP, o.alloc(0x40))  # (its malloc is test_gui.py's stand-in: the table's block)
        pak = o.call(FILE_NEW, stack_args=(0x6c,))
        o.call(PAK_CTOR, ecx=pak)
        a = s32(o.call(PAK_OPEN, ecx=pak, stack_args=(self.cstr(art), 1, 50)))
        port_pak = p.probe_pak_new()
        b = p.probe_pak_open(port_pak, art.encode(), 1)
        if a != b or a != 0:
            fail(f'open art.pak: original {a}, port {b}')
        o.u32(ART_FILE, pak)
        font = dict(self.fonts())['white.fnt']
        f, d = o.alloc(0x104), o.alloc(len(font) + 0x10000)
        o.write(d, font)
        o.u32(f, d)
        o.write(f + 4, bytes(range(256)))
        o.u32(WHITE_FONT, f)
        fades = bytes(random.Random(214).randrange(256) for _ in range(0x4000))
        palette, ftab = o.alloc(0x100), o.alloc(len(fades))
        o.write(ftab, fades)
        o.u32(palette + 0x7c, HAZE)
        o.u32(palette + 0x94, ftab)
        o.u32(GAME_PALETTE, palette)
        p.probe_if_art(port_pak, font, len(font), HAZE, fades, len(fades))

    def cstr(self, text):
        b = text.encode('latin-1') + b'\0'
        a = self.o.alloc(len(b))
        self.o.write(a, b)
        return a

    # --- the units
    def unit_event(self, o_):
        e = o_.arg(0)
        self.seen['unit events'] += 1
        self.log.extend([0x24, s32(o_.r32(o_.ecx + 0xc)), s32(o_.r32(e + 0xc)), s32(o_.r32(e + 0x54))])
        return 0

    def unit_order(self, o_):
        o = self.o
        esp = o.uc.reg_read(UC_X86_REG_ESP)
        at = esp + 4
        i32 = lambda off: s32(o.r32(at + off))  # noqa: E731
        self.seen['orders'] += 1
        target = o.r32(at + 0x11c)
        self.log.extend([0x1e8, s32(o.r32(o_.ecx + 0xc)), i32(0x18), s32(o.r32(target + 0xc)) if target else -1,
                         i32(0xfc), i32(0x100), i32(0x108), o.read(at + 0xd8, 1)[0], i32(0xec), i32(0x124),
                         i32(0x24), i32(0x28), i32(0x2c), s32(o.r32(at + ORDER_SIZE)), s32(o.r32(at + ORDER_SIZE + 4))])
        return 0

    def unit(self, r, k):
        """Unit k (part 0x200 + k) made at random on both sides: its class, picture, body and armor, the answers its
        virtuals give, its pilot."""
        o = self.o
        f = lambda x: struct.unpack('<i', struct.pack('<f', x))[0]  # noqa: E731
        exists = int(k < 16 or r.random() < 0.9)  # (a lance's units are all in the world)
        cls = r.choice([2, 2, 2, 3, 4, 8])
        icon = r.choice(self.mech_icons if cls == 2 else self.vehicle_icons)
        parts = r.randrange(1, 9) if cls == 2 else r.randrange(1, 6)
        v = [exists, cls, icon, parts, r.choice([0, 0, 0, 1, 2]), r.choice([0, 0, 2, 5]), r.choice([-1, 0, 3]),
             int(r.random() < 0.15), r.choice([0, 7, 7]), int(r.random() < 0.3), int(r.random() < 0.5),
             f(r.choice([0.0, 5.0, 40.0])), f(r.choice([0.0, 0.0005, 0.05, 0.2, 0.21, 0.4, 0.5, 0.75, 1.0, 1.3])),
             r.choice([-1, 0, 1, 2, 3]), int(r.random() < 0.85), f(r.choice([0.0, 0.0, 1.0, 2.5, 6.0, 9.0])),
             r.choice([0, 0, 3, 5, 6, 1]), r.choice([-1, 0, 1, 3])]
        v += [f(r.uniform(-500, 500)) for _ in range(3)]
        for _ in range(8):
            most = r.randrange(1, 40)
            v += [f(r.choice([most, most, r.uniform(0, most), 0.0])), most, r.choice([0, 0, 1, 2])]
        for _ in range(16):
            most = r.randrange(1, 60)
            v += [f(r.choice([most, most, r.uniform(0, most), 0.0, most * 0.76, most * 0.5])), most]
        v.append(r.randrange(20))  # its pilot's picture, PILOTnn.tga (every pilot has one: MechWarrior's init)
        self.exists[k] = exists
        a, pilot = self.units[k], self.pilots[k]
        o.u32(MOVER_ROSTER + 4 * k, a if exists else 0)
        o.u32(a + 4, cls)
        o.u32(a + 0xc, 0x200 + k)
        o.u32(a + 0x30, v[4])
        o.write(a + 0xfc, struct.pack('<b', parts))
        o.write(a + 0x119, bytes([v[5]]))
        o.u32(a + 0x1d8, u(v[6]))
        for off, x in zip((U_DISABLED, U_VISIBLE, U_REFIT, U_JUMP, U_REFIT_POINTS, U_EFFECT), v[7:13]):
            o.u32(a + off, u(x))
        o.u32(a + U_NAME, self.names[v[13]] if v[13] >= 0 else 0)
        o.u32(o.r32(a + U_TYPE) + 0x28, icon)
        o.u32(a + 0x124, pilot if v[14] else 0)
        o.u32(pilot + 0x2c, u(v[15]))
        o.u32(pilot + 0x34, v[16])
        o.u32(pilot + 4, self.names[v[17]] if v[17] >= 0 else 0)
        o.u32(pilot + 8, self.pictures[v[77]])
        for i in range(3):
            o.u32(a + U_WHERE + 4 * i, u(v[18 + i]))
        o.u32(a + 0x188, 0)
        o.u32(a + 0x18c, u(-1))
        body, armor = o.r32(a + 0xf8), o.r32(a + 0x10c)
        for i in range(8):
            o.u32(body + 0x14 * i + 0xc, u(v[21 + 3 * i]))
            o.write(body + 0x14 * i + 0x11, bytes([v[22 + 3 * i], v[23 + 3 * i]]))
        for i in range(16):
            o.u32(armor + 8 * i, u(v[45 + 2 * i]))
            o.write(armor + 8 * i + 4, bytes([v[46 + 2 * i]]))
        self.p.probe_if_unit(k, (I32 * len(v))(*v))

    def group_id(self, g):
        return s32(self.o.r32(g + 4)) if g else -1

    def port_sum(self, port):
        o = self.o
        if not port or not o.r32(port + 0xc) or not o.r32(o.r32(port + 0xc)):
            return -1
        return s32(zlib.crc32(o.read(o.r32(o.r32(port + 0xc)), s32(o.r32(port + 4)) * s32(o.r32(port + 8)))))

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
        out += [i32(0xb8 + 4 * k) for k in range(12)] + [self.group_id(o.r32(f + 0xe8 + 4 * k)) for k in range(4)]
        enemy = o.r32(f + 0x114)
        out += [i16(0xf8), i32(0xfc), i32(0x100), i32(0x104), i32(0x108), i32(0x10c), i32(0x110),
                s32(o.r32(enemy + 0xc)) if enemy else -1]
        out += [i32(0x118 + 4 * k) for k in range(77)]
        out += [i32(0x24c), int(i32(0x250) != 0)] + [int(i32(0x254 + 4 * k) != 0) for k in range(12)]
        out += [i32(0x284), i32(0x288)]
        q = o.r32(f + 0x2c)
        if q:
            out += [s32(o.r32(q + 4 * k)) for k in range(12)] + [self.group_id(o.r32(q + 0x30 + 4 * k)) for k in range(4)]
            out += [o.r32(q + 0x48) & 0xffff, o.r32(q + 0x48) >> 16, int(o.r32(q + 0x4c) != 0)]
        return out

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
            unit = o.r32(icon + 0x4b0)
            out.append(s32(o.r32(unit + 0xc)) if unit else -1)
            out += [s32(o.r32(icon + off)) for off in (0x4b4, 0x500, 0x508, 0x50c, 0x504, 0x530, 0x534)]
            colors = o.read(icon + 0x4b8, 8)
            out += [colors[i] | o.r32(icon + 0x4c0 + 4 * i) << 8 | o.r32(icon + 0x4e0 + 4 * i) << 16 for i in range(8)]
            out += [self.port_sum(o.r32(icon + off)) for off in (0x498, 0x510, 0x52c)]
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
            o.u32(self.units[4 * a + b] + U_DISABLED, c)
        elif name == 'cleanUp':
            o.call(CLEAN_UP if a == 0 else DESTROY_LANCES, ecx=bar)
        elif name == 'GetLanceIconFromID':
            lance = o.call(LANCE_FROM_ID, ecx=bar, stack_args=[u(a)])
            want = next((i for i in range(4) if lance and o.r32(bar + 0x4e4 + 4 * i) == lance), -1)
        elif name == 'resize':
            o.call(BAR_RESIZE, ecx=bar, stack_args=[u(a), u(b)])
        elif name in ('IsSelected', 'SelectMech', 'DeselectMech', 'SelectEnemy', 'IsOurs', 'AnySelected', 'setPoint'):
            fn = dict(IsSelected=IS_SELECTED, SelectMech=SELECT_MECH, DeselectMech=DESELECT_MECH, SelectEnemy=SELECT_ENEMY,
                      IsOurs=IS_OURS, AnySelected=ANY_SELECTED, setPoint=SET_POINT)[name]
            want = s32(o.call(fn, ecx=f, stack_args=[u(a), u(b)] if name == 'setPoint' else [u(a)]))
            if name in ('SelectMech', 'DeselectMech', 'SelectEnemy', 'setPoint'):
                want = 0
        elif name == 'DeselectEnemy':
            o.u32(f + 0x114, o.r32(MOVER_ROSTER + 4 * (a - 0x200)) if a else 0)
            o.call(DESELECT_ENEMY, ecx=f)
        elif name in ('SelectLance', 'DeselectLance', 'IsSelectedGroup'):
            fn = dict(SelectLance=SELECT_LANCE, DeselectLance=DESELECT_LANCE, IsSelectedGroup=IS_SELECTED_GROUP)[name]
            want = s32(o.call(fn, ecx=f, stack_args=[self.groups[a]]))
            if name != 'IsSelectedGroup':
                want = 0
        elif name in ('ClearMechSelection', 'JumperSelected'):
            want = s32(o.call(CLEAR_SELECTION if name == 'ClearMechSelection' else JUMPER, ecx=f))
            if name == 'ClearMechSelection':
                want = 0
        elif name in ('AddSubject', 'AddSubjectGroup', 'RemoveSubject', 'RemoveSubjectGroup', 'IsSubject',
                      'IsSubjectGroup', 'ClearSubjects', 'GetSubject'):
            q = o.r32(f + 0x2c)
            fn = dict(AddSubject=ADD_PART, AddSubjectGroup=ADD_GROUP, RemoveSubject=REMOVE_PART,
                      RemoveSubjectGroup=REMOVE_GROUP, IsSubject=IS_PART, IsSubjectGroup=IS_GROUP,
                      ClearSubjects=CLEAR_SUBJECTS, GetSubject=GET_SUBJECT)[name]
            first = self.groups[a] if name.endswith('Group') else u(a)
            args = {'AddSubject': [first, u(b)], 'AddSubjectGroup': [first, u(b)], 'ClearSubjects': []}.get(name, [first])
            want = s32(o.call(fn, ecx=q, stack_args=args))
            if name in ('RemoveSubject', 'RemoveSubjectGroup', 'ClearSubjects'):
                want = 0
        elif name == 'SendTacOrder':
            order = o.alloc(ORDER_SIZE)
            o.call(ORDER_INIT, ecx=order)
            o.call(ORDER_INIT3, ecx=order, stack_args=[0, a, 0])
            o.u32(order + 0x11c, o.r32(MOVER_ROSTER + 4 * (b - 0x200)) if b else 0)
            o.u32(order + 0xfc, u(c))
            words = list(struct.unpack(f'<{ORDER_SIZE // 4}I', o.read(order, ORDER_SIZE)))
            want = s32(o.call(SEND_ORDER, ecx=o.r32(f + 0x2c), stack_args=words + [u(d)]))
            o.call(ORDER_DESTROY, ecx=order)
        elif name in ('iconDraw', 'iconDisplay', 'iconEnter', 'iconLeave', 'event', 'drawBox', 'flash'):
            icon = o.call(FROM_INDEX, ecx=bar, stack_args=[u(a)])
            if not icon:
                want = -1
            elif name == 'event':
                o.u32(f + 0xa0, u(c))
                ev = o.alloc(0x28)
                o.u32(ev, u(b))
                o.write(ev + 0xd, bytes([d & 0xff]))
                o.call(ICON_HANDLE_EVENT, stack_args=[icon, ev])
            elif name == 'drawBox':
                o.call(DRAW_BOX, ecx=icon, stack_args=[b & 0xff, u(-1), u(-1), u(-1), u(-1)])
            elif name == 'flash':
                o.u32(icon + 0x4b4, u(b))
            else:
                slot = dict(iconDraw=SLOT_DRAW, iconDisplay=SLOT_DISPLAY, iconEnter=SLOT_ENTER, iconLeave=SLOT_LEAVE)[name]
                o.call(o.r32(o.r32(icon) + slot), ecx=icon)
        elif name == 'tick':
            self.tick = a
        elif name == 'SelectVisibleMechs':
            o.call(SELECT_VISIBLE, ecx=f)
        elif name == 'AddObjectLoc':
            want = s32(o.call(ADD_LOC, ecx=o.r32(f + 0x2c), stack_args=[u(a), u(b), u(c), u(d)]))
        elif name in ('PatrolUp', 'TraverseUp'):
            o.call(PATROL_UP if name == 'PatrolUp' else TRAVERSE_UP, ecx=o.r32(f + 0x2c))
        elif name == 'GetButtonFromIndex':
            icon = o.call(FROM_INDEX, ecx=bar, stack_args=[u(a)])
            want = next((i for i in range(12) if icon and o.r32(bar + 0x4b4 + 4 * i) == icon), -1)
        elif name == 'parser':
            q = 0
            if a:
                q = o.alloc(0x50)
                o.call(PARSER_CTOR, ecx=q)
                o.call(PARSER_INIT, ecx=q)
            o.u32(f + 0x2c, q)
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
        self.by_op[name] = self.by_op.get(name, 0) + 1
        after = self.port_bar()[-1] if self.bar() else 0
        expect = ([0x42] if not before and after else []) + ([0x43] if before and not after else [])
        if OPS.index(name) >= OPS.index('SelectMech') or name == 'parser':
            expect = self.samples  # (the parser's and the buttons' samples play on the port's real SoundSystem)
        if self.samples != expect:
            fail(f'{what}: {name}{args}: samples: original {[hex(s) for s in self.samples]}, port '
                 f'{[hex(s) for s in expect]}')
        self.samples = []
        self.compare(f'{what}: {name}{args}', pixels)
        return got

    def part2(self, r, w, num, part):
        """One of MC1-214's calls (the selection, the parser, a button's drawing and events); False when none fits."""
        o = self.o
        q = o.r32(self.iface + 0x2c)
        g = r.randrange(4)
        k = r.random()
        if k < 0.25:
            name = r.choice(['SelectMech', 'SelectMech', 'DeselectMech', 'IsSelected', 'SelectEnemy', 'DeselectEnemy',
                             'IsOurs', 'setPoint'])
            if name == 'SelectMech':  # (a part with no object: the original asks it isDisabled through 0)
                part = 0x200 + r.choice([k for k in range(UNITS) if self.exists[k]])
            self.check(w, name, part if name != 'DeselectEnemy' or r.random() < 0.8 else 0, r.choice([0, 1]))
        elif k < 0.40:
            name = r.choice(['SelectLance', 'DeselectLance', 'IsSelectedGroup', 'ClearMechSelection', 'JumperSelected',
                             'AnySelected'])
            if name in ('SelectLance', 'DeselectLance') and not q:
                return False  # (both call the parser through 0 without one, as the original)
            if name == 'JumperSelected' and not self.selection_real():
                return False  # (a chosen part with no object: the original asks it through 0)
            self.check(w, name, g if 'Lance' in name or 'Group' in name else r.choice([0, 1, -1]))
        elif k < 0.62:
            if not q:
                self.check(w, 'parser', 1)
                return True
            name = r.choice(['AddSubject', 'AddSubject', 'AddSubjectGroup', 'RemoveSubject', 'RemoveSubjectGroup',
                             'IsSubject', 'IsSubjectGroup', 'ClearSubjects', 'GetSubject'])
            a = g if name.endswith('Group') else r.randrange(12) if name == 'GetSubject' else part
            self.check(w, name, a, r.choice([0, 1, -1]))
        elif k < 0.70:
            if not q or not self.orders_ok():
                return False
            pick = r.random()
            if pick < 0.6:
                self.check(w, 'SendTacOrder', r.choice(ORDER_CODES), r.choice([0, part]), 0, r.choice([0, 1, -1]))
            elif pick < 0.85:
                f = lambda x: struct.unpack('<i', struct.pack('<f', x))[0]  # noqa: E731
                self.check(w, 'AddObjectLoc', f(r.uniform(-900, 900)), f(r.uniform(-900, 900)), f(r.uniform(-50, 50)),
                           r.choice([0, 1]))
            else:
                self.check(w, r.choice(['PatrolUp', 'TraverseUp']))
        elif k < 0.72:
            self.lists(r)
            self.check(w, 'SelectVisibleMechs')
        elif num:
            i = r.randrange(num)
            if k < 0.78:
                self.check(w, 'tick', self.tick + r.choice([0, 100, 501, 1000]))
                self.check(w, r.choice(['iconDraw', 'iconDisplay']), i, pixels=r.random() < 0.2)
            elif k < 0.84:
                self.check(w, r.choice(['iconEnter', 'iconLeave']), i)
            elif k < 0.88:
                self.check(w, r.choice(['drawBox', 'flash']), i, r.choice([0, 1, 0x1f, 0xef]))
            else:
                if not q or not self.orders_ok():
                    return False
                order = r.choice([0, 1, 2, 9, 0xb, 0xc, 0xd, 0xe, 0xf, 0x10, 0x13, 0x15, 0x16, 0x17, 0x1e])
                shift = 1 if order == 0 else r.choice([0, 1])
                self.check(w, 'event', i, 1, order, shift)
                self.check(w, 'event', i, 4, order, shift)
        else:
            return False
        return True

    def lists(self, r):
        """The Clans' or the Inner Sphere's mech list (some of the world's units, at random) and homeTeam's side."""
        o = self.o
        ks = r.sample([k for k in range(UNITS) if self.exists[k]], r.randrange(0, 14))
        clan, alignment = r.choice([0, 1]), r.choice([-1, 1])
        nodes = [o.alloc(0x20), o.alloc(0x20)]
        at = nodes[0 if clan else 1] + 0xc
        for k in ks:
            o.u32(at, self.units[k])
            at = self.units[k] + 0x10
        o.u32(at, 0)
        o.u32(CLAN_LIST, nodes[0])
        o.u32(IS_LIST, nodes[1])
        team = o.alloc(0x40)
        o.u32(team + 8, u(alignment))
        o.u32(HOME_TEAM, team)
        self.p.probe_if_lists((I32 * max(len(ks), 1))(*ks), len(ks), clan, alignment)

    def selection_real(self):
        o = self.o
        n = s16(o.r32(self.iface + 0xc))
        ids = [s32(o.r32(self.iface + 0xb8 + 4 * i)) for i in range(max(0, min(n, 12)))]
        return all(0x200 <= i < 0x200 + UNITS and self.exists[i - 0x200] for i in ids)

    def orders_ok(self):
        """The parser's groups each of one unit at most (a group of more hands the order to its pilots' queues,
        MechWarrior's: not here)."""
        o = self.o
        q = o.r32(self.iface + 0x2c)
        groups = [o.r32(q + 0x30 + 4 * k) for k in range((o.r32(q + 0x48) >> 16) & 0xffff)]
        return all(s32(o.r32(gp + 8)) <= 1 for gp in groups if gp)  # (none: MoverGroup's own, returning at once)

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
        self.exists = [0] * UNITS
        for k in range(UNITS):
            self.unit(r, k)
        for g in range(4):
            o.u32(self.groups[g] + 4, ids[g])
            o.u32(self.groups[g] + 8, counts[g])
            for m in range(4):
                unit = self.units[4 * g + m]
                o.u32(self.groups[g] + 0xc + 4 * m, unit if m < counts[g] else 0)
                if m < counts[g]:
                    o.u32(unit + 0x188, self.groups[g])
            o.u32(self.groups[g] + 0x3c, self.units[4 * g] if counts[g] else 0)
        self.counts = counts
        self.tick = 0
        p.probe_if_tick(0)
        o.u32(MOVE_CALLBACK, 0)
        o.write(DANCE_STEP, b'\0')
        o.write(DANCE_FRAMES, b'\0\0')
        p.probe_if_world((I32 * 4)(*ids), (I32 * 4)(*counts))
        self.log, self.samples = [], []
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
        # (the mission's parser, as StartScenario makes it: without one the original calls it through 0)
        self.check(what, 'parser', 1)
        # (a button for a part with no object draws through 0 in the original: AddMech is given the world's parts)
        parts = [0x200 + k for k in range(UNITS) if self.exists[k]]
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
            any_part = r.choice(made + [0x2ff, 0x200 + r.randrange(UNITS)]) if made else 0x2ff
            if r.random() < 0.45 and self.part2(r, w, num, any_part):
                continue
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
                self.check(w, 'IsSelected', any_part)
            elif pick < 0.64:
                self.check(w, 'parser', 1)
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
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 30
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 190)
    with tempfile.TemporaryDirectory(prefix='mcg-iface-', dir=os.environ.get('MCG_TEST_TMP')) as folder:
        t = Iface(folder)
        os.chdir(folder)
        room = t.o.heap_next  # (the original's allocations never free: each round's go back, zeroed, after it)
        for rnd in range(rounds):
            t.run_round(r, rnd)
            t.seen['rounds'] += 1
            t.o.write(room, bytes(t.o.heap_next - room))
            t.o.heap_next = room
    s = t.seen
    finish(True, f'OK: {s["calls"]} calls in {s["rounds"]} rounds ({s["inits_ok"]} inits read a file, '
                 f'{s["fit_missing"]} with none; {s["dances"]} dances over {s["frames"]} frames; {s["removed"]} '
                 f'removals, {s["lance_removals"]} by the lance; {s["displays"]} displays; {s["refused"]} buttons '
                 f'past twelve, {s["reserve"]} in reserve); {s["orders"]} orders and {s["unit events"]} events to the '
                 f'units; MC1-214\'s calls: '
                 + ', '.join(f'{k} {v}' for k, v in t.by_op.items() if OPS.index(k) >= OPS.index('SelectMech'))
                 + ', against the original')


if __name__ == '__main__':
    main()
