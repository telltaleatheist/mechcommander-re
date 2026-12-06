"""The mission's parts (MC1-136, docs/scenario.md "Parts"): Scenario::createPartObject, createScenarioObject,
destroyPartObject, destroyWarriors and destroy against the original x86. On test_gvehicles.py's world (the elementals
and ground vehicles, the buildings' kinds, the sides, the object map, the mech lists, the profiles' path, real
pilots).

    .venv/bin/python tests/differential/test_scenario_parts.py [rounds]

A scenario of PARTS parts stands on both sides (the original's 0x58-byte table in systemHeap, the pilots' table, the
held-back objects' queue, the parts a script makes later). First destroyWarriors on a table of its own. Then `rounds`
rounds, each a part drawn at random (an object number of the world's kinds, held back or on the map, a side, a
commander, a pilot, a control, a profile of the disc's or none, a gesture and a rotation) and made with
createPartObject; or a held-back object put on the map with createScenarioObject; or a part's object taken off the
lists with destroyPartObject. Compared after each: the part's bytes, the object it made (its bytes, inventory,
control, appearance, its pilot), the mech lists, objectList's lists, scenarioObjectList, the object map, the network
game's roster calls (a round in four runs as a network game), the created-parts roster, the Fatal reports and the logs;
the heaps every 20 rounds. At the end destroy, on a world with each of the sub-systems it is given (the sides, the
sensor manager, the type manager, the object map, the path manager, the lists) and nulls for the rest (the Asserts'
reports compared), then the heaps.

Not driven here: mechs (BattleMechType::createInstance is a hook, no mech is made: class 2's branch is compiled and
read against the asm only), a failed profile (Fatal), a module or palette.
"""
import ctypes
import random
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402

import test_buildings as tb  # noqa: E402
import test_effects as fx  # noqa: E402
from fastfiles import s32  # noqa: E402
from heaps import MALLOC as HEAP_MALLOC  # noqa: E402
from objtypes import GameEnded  # noqa: E402
from original import finish  # noqa: E402
from sides import table_slack  # noqa: E402
from terrain import Fail  # noqa: E402
from test_effects import I32, P, U64  # noqa: E402
from test_elementals import ELEMENTAL, PILOT_VEHICLE, PROFILES as EL_PROFILES  # noqa: E402
from test_gameobj import OBJECT_LIST  # noqa: E402
from test_gvehicles import GV, PACKET_KIND, PROFILES as GV_PROFILES, GVehicles  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402

SCENARIO, MPLAYER = 0x00809404, 0x007a9e2c
TIMER_BASE, REMOVE_TIMER, APPLICATION = 0x249f1, 0x006155f0, 0x007aae80
TEMP_BUFFER, ENDING, EYE, COMMANDERS = 0x007f09bc, 0x0080944c, 0x007f0918, 0x007dd090
# destroy's globals, probe_sp_left's first 27: the sub-systems, the files' blocks, the sides.
LEFT_GLOBALS = [0x007dd05c, 0x007f094c, 0x007f09b4, 0x00809f64, 0x007dd0b4, 0x007dd0b0, 0x007e373c, 0x007e4958, 0x007e3fcc,
                0x007f0500, 0x007d871c, 0x007f0948, 0x00807fd8, 0x00807fe0, 0x00807fdc, 0x007e36f0, 0x00807fe4, 0x00807fcc,
                0x007f09bc, 0x007dd0d8, 0x007e4938, 0x007e493c, 0x007e4940, 0x007e4948, 0x007e494c, 0x007e4950, 0x00809440]
# What the test lets be (null): those of the sub-systems, the lists, the camera and the watchers.
NULLED = LEFT_GLOBALS[:18] + [EYE, 0x007e3718, 0x007e371c, 0x007e3720, 0x007e3724, 0x007e3728, 0x007e3740]
CREATE_PART, CREATE_SCENARIO, DESTROY_PART, DESTROY_WARRIORS, DESTROY = 0x007371b0, 0x007379d0, 0x00737bf0, 0x007370f0, 0x00736a50
ADD_MOVER, ADD_PLAYER_MOVER, ADD_LOCAL_MOVER = 0x006059c0, 0x00605a20, 0x00605960
GV_DESTRUCTION, EL_DESTRUCTION = 0x0066a120, 0x0065b3b0
ROSTER, ROSTER_COUNT = 0x00808ca8, 0x00809438
PARTS = 96
PART_SIZE = 0x58
PART_FORMAT = '<IiiiiifffifibbxxiiiI12sii'
SCENARIO_FIELDS = {'warriorCount': 0x214, 'warriors': 0x218, 'parts': 0x224, 'objectList': 0x23c, 'objectives': 0x248}
PROFILE_NAMES = {ELEMENTAL: [p.split('\\')[-1][:-4] for p in EL_PROFILES],
                 GV: [p.split('\\')[-1][:-4] for p in GV_PROFILES[:6]]}
SIGNATURES = {
    'probe_sp_warriors_only': ([ctypes.POINTER(P), I32], None), 'probe_sp_blocks': ([I32, I32, ctypes.POINTER(I32), I32], None),
    'probe_sp_guard': ([I32, I32, ctypes.POINTER(I32)], I32), 'probe_sp_timers': ([ctypes.POINTER(I32), I32], None),
    'probe_sp_timers_left': ([ctypes.POINTER(I32)], I32), 'probe_sp_timers_end': ([], None),
    'probe_sp_zero': ([ctypes.c_uint32, ctypes.c_uint32], None), 'probe_sp_null_world': ([], None), 'probe_sp_put_back_world': ([], None), 'probe_sp_left': ([ctypes.POINTER(I32)], I32), 'probe_sp_asserts': ([I32], None),
    'probe_sp_assert_text': ([I32, ctypes.c_char_p, I32], I32),
    'probe_sp_new': ([I32, ctypes.POINTER(P), I32], None), 'probe_sp_restore': ([], None),
    'probe_sp_set_part': ([I32, ctypes.c_char_p], None), 'probe_sp_get_part': ([I32, ctypes.c_char_p], P),
    'probe_sp_set_object': ([I32, P], None), 'probe_sp_create': ([I32], None),
    'probe_sp_create_scenario': ([I32], None), 'probe_sp_destroy_part': ([I32], None),
    'probe_sp_destroy_warriors': ([], None), 'probe_sp_destroy': ([], None),
    'probe_sp_warriors': ([ctypes.POINTER(P), I32], I32), 'probe_sp_flags': ([ctypes.POINTER(I32)], I32),
    'probe_sp_list': ([I32, ctypes.POINTER(P), I32], I32), 'probe_sp_clear_list': ([I32], I32),
    'probe_sp_mp': ([I32, I32], None), 'probe_sp_hooks': ([I32], None), 'probe_sp_mp_log': ([ctypes.POINTER(U64), I32], I32),
    'probe_sp_roster': ([I32, ctypes.POINTER(I32)], None), 'probe_sp_roster_get': ([ctypes.POINTER(I32)], I32),
}


def part_bytes(d):
    """A part's 0x58 bytes in the original's layout from a dict."""
    return struct.pack(PART_FORMAT, 0, d['number'], d['paint'], d['awake'], d['onMap'], d['destroyed'], d['x'],
                       d['y'], d['z'], d['field24'], d['rotation'], d['gesture'], d['alignment'], d['team'],
                       d['commander'], d['field38'], d['controlType'], d['controlData'],
                       d['profile'].encode().ljust(12, b'\0'), d['pilot'], d['unit'])


class Parts(GVehicles):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.mp_log = []
        self.part_table = self.warrior_table = 0
        self.ever = set()
        self.left_system = []  # the original's blocks a failed init left in systemHeap
        self.dead = []  # parts whose objects are gone, left as they are
        self.held = {}  # part index -> its object, held back on scenarioObjectList
        self.made = {}  # part index -> its object

    # The scenario.
    def orig_malloc(self, size):
        return self.call(HEAP_MALLOC, ecx=self.sys_orig, args=(size,)) & 0xffffffff

    def scenario_world(self, rng):
        """The scenario's parts table, its pilots' table, its queue and the roster on both sides (the allocations in
        the port's order)."""
        o, p = self.o, self.probe
        o.write(self.scenario, bytes(0x300))
        self.part_table = self.orig_malloc(PARTS * PART_SIZE)
        o.write(self.part_table, bytes(PARTS * PART_SIZE))
        self.warrior_table = self.orig_malloc(4 * (PILOTS_ALL + 1))
        o.write(self.warrior_table, bytes(4 * (PILOTS_ALL + 1)))
        pilots = list(self.mission)[:PILOTS_ALL]
        for i, a in enumerate(pilots):
            o.u32(self.warrior_table + 4 * (i + 1), a)
        port = (P * (PILOTS_ALL + 1))(None, *[self.o2p[a] for a in pilots])
        p.probe_sp_new(PARTS, port, PILOTS_ALL)
        self.queue = o.alloc(8)
        self.node = o.alloc(0x20)
        o.write(self.node, bytes(0x20))
        o.u32(self.queue, self.node)
        o.u32(self.queue + 4, self.node)
        o.u32(SCENARIO, self.scenario)
        self.mp_block = o.alloc(0x400)
        o.write(self.mp_block, bytes(0x400))
        o.u32(self.scenario + SCENARIO_FIELDS['warriorCount'], PILOTS_ALL)
        o.u32(self.scenario + SCENARIO_FIELDS['warriors'], self.warrior_table)
        o.u32(self.scenario + SCENARIO_FIELDS['parts'], self.part_table)
        o.u32(self.scenario + SCENARIO_FIELDS['objectList'], self.queue)
        self.roster_ids = [0x200 + 2 * k for k in range(48)]
        o.u32(ROSTER_COUNT, len(self.roster_ids))
        for k, ident in enumerate(self.roster_ids):
            o.u32(ROSTER + 8 * k, ident)
            o.u32(ROSTER + 8 * k + 4, 0)
        p.probe_sp_roster(len(self.roster_ids), (I32 * len(self.roster_ids))(*self.roster_ids))
        self.pilots_in_table = pilots

    def find_profiles(self, rng):
        """Which of the disc's profiles init(FitIniFile) takes for each elemental and vehicle number (a part's profile
        that fails is a Fatal, "Bad Profile File"), asked of one made for the purpose on both sides."""
        self.good = {}
        for ident in self.idents[ELEMENTAL]:
            for name in PROFILE_NAMES[ELEMENTAL]:
                self.piece_world()
                a = self.make(ident, f'profile probe {ident}', rng)
                if a:
                    self.good[ident, name] = self.give_profile(a, f'data\\missions\\profiles\\{name}.fit',
                                                               f'profile probe {ident} {name}') == 0
                    self.delete_elemental(a, f'profile probe {ident}')
        for ident in rng.sample(self.idents[GV], min(10, len(self.idents[GV]))):
            for name in PROFILE_NAMES[GV]:
                self.piece_world()
                a = self.make_vehicle(ident, f'profile probe {ident}', rng)
                if a:
                    self.good[ident, name] = self.give_vprofile(a, f'data\\missions\\profiles\\{name}.fit',
                                                                f'profile probe {ident} {name}') == 0
                    self.delete_vehicle(a, f'profile probe {ident}')
        self.counts['profiles that fit'] = sum(self.good.values())

    def destroy_warriors(self, rng, what, count, hole=None):
        """destroyWarriors on a table of `count` new pilots (entry `hole` none), on both sides."""
        o, p = self.o, self.probe
        pilots = [self.make_pilot(f'{what}: pilot {k}') for k in range(count)]
        table = self.orig_malloc(4 * (count + 1))
        o.write(table, bytes(4 * (count + 1)))
        entries = [0] + [0 if k + 1 == hole else a for k, a in enumerate(pilots)]
        for k, a in enumerate(entries):
            o.u32(table + 4 * k, a)
        o.write(self.scenario, bytes(0x300))
        o.u32(self.scenario + SCENARIO_FIELDS['warriorCount'], count)
        o.u32(self.scenario + SCENARIO_FIELDS['warriors'], table)
        port = (P * (count + 1))(*[self.o2p[a] if a else None for a in entries])
        p.probe_sp_warriors_only(port, count)
        self.warrior_table = table
        freed = [(a, (o.r32(a - 8) & ~3) - 8) for a in [table] + [x for x in entries if x]]  # (their blocks, to scrub)
        self.call(DESTROY_WARRIORS, ecx=self.scenario)
        p.probe_sp_destroy_warriors()
        for a, n in freed:  # (what the pilots left in their blocks is the original's own: the same bytes on both sides)
            o.write(a + 8, bytes(n - 8))  # (not the free list's two links, at its start)
            p.probe_sp_zero(a + 8, n - 8)
        self.compare_fatals(what)
        self.compare_log(what)
        out = (P * 4)()
        left = p.probe_sp_warriors(out, 4)
        self.check(f'{what}: the table and its count after', (o.r32(self.scenario + 0x214), o.r32(self.scenario + 0x218)),
                   (0, 0) if left == -1 else (-1, left))
        for a in pilots:
            if a in self.pilots_made:
                c = self.o2p[a]
                if a not in entries:  # (not in the table: still alive)
                    continue
                self.pilots_made.remove(a)
                del self.p2o[c], self.o2p[a]
        self.warrior_table = 0
        p.probe_sp_restore()
        # (the pilot left out of the table stays: let go as the test's own)
        for k, a in enumerate(pilots):
            if k + 1 == hole:
                self.delete_pilot(a, f'{what}: the pilot left out')
        self.compare_heaps(what)

    def destroy_world(self, rng):
        """Scenario::destroy: everything it tests null but the sides and the pilots, the blocks it frees made, held-back
        objects on scenarioObjectList to be deleted with their lists; then what is left and the heaps."""
        o, p = self.o, self.probe
        what = 'destroy'
        # The world's lists and sub-systems let be (not the test's to delete): null on both sides.
        for at in NULLED:
            o.u32(at, 0)
        o.u32(self.scenario + SCENARIO_FIELDS['objectives'], 0)
        for off in (0x1b4, 0x1b8, 0x210, 0x240, 0x260, 0x264, 0x268, 0x26c, 0x270, 0x274):
            o.u32(self.scenario + off, 0)
        p.probe_sp_null_world()
        # (the world's own commanders and teams are real on both sides and stay)
        sizes = [rng.choice((0, 0x40, 0x100)) for _ in range(6)]
        objectives, temp = rng.choice((1, 4, 10)), rng.choice((0x200, 0x1000))
        o.u32(self.scenario + SCENARIO_FIELDS['objectives'], self.orig_malloc(objectives * 0x70))
        o.u32(TEMP_BUFFER, self.orig_malloc(temp))
        for k, off in enumerate((0x260, 0x264, 0x268, 0x26c, 0x270, 0x274)):
            if sizes[k]:
                o.u32(self.scenario + off, self.orig_malloc(sizes[k]))
        # The objectives' timers: one for each of the objectives, one past them and one before (those stay).
        count = rng.choice((0, 2, 3))
        o.u32(self.scenario + 0x240, count)
        base = TIMER_BASE & 0xffff
        ids = [base - 1] + [base + k for k in range(count + 2)]
        self.timers = list(ids)
        app = o.alloc(0x20)
        saved_app = o.r32(APPLICATION)
        o.u32(APPLICATION, app)

        def remove_timer(x):
            if x.arg(0) == app and (x.arg(1) & 0xffff) in self.timers:
                self.timers.remove(x.arg(1) & 0xffff)
            return 0
        o.stub_function(REMOVE_TIMER, remove_timer, 8)
        p.probe_sp_timers((I32 * len(ids))(*ids), len(ids))
        p.probe_sp_blocks(objectives, temp, (I32 * 6)(*sizes), count)
        node = o.r32(self.queue)
        while node:  # (the held-back objects stay as the test's: deleting them needs the sprite manager destroy leaves)
            o.u32(node + 0xc, 0)
            o.u32(node + 0x10, 0)
            node = o.r32(node + 8)
        p.probe_sp_clear_list(0)
        held = []
        p.probe_sp_asserts(1)
        self.asserts.clear()
        self.compare_fatals(what)
        self.compare_log(what)
        self.compare_elog(what)
        self.op = 'destroy'
        self.call(DESTROY, ecx=self.scenario)
        p.probe_sp_destroy()
        reports = sum(1 for f in self.orig_fatals if f & 0xffffffff == 0)  # (the Asserts' reports, as the original's)
        self.orig_fatals[:] = [f for f in self.orig_fatals if f & 0xffffffff != 0]
        self.compare_fatals(what)
        self.compare_log(what)
        self.compare_elog(what)
        # The Assert reports: the same, in order.
        port, text, k = [], ctypes.create_string_buffer(512), 0
        while p.probe_sp_assert_text(k, text, 512) >= 0:
            port.append(text.value.decode('latin-1'))
            k += 1
        p.probe_sp_asserts(0)
        self.asserts.clear()
        expected = ['collisionSystem', 'ElementList', 'land', 'appearanceTypeList', 'spriteManager', 'cameraList',
                    'scenarioParams']  # (the globals the world has not: each reported ' X already NULL ')
        if [m.split(' - ')[-1].strip() for m in port] != [f'{n} already NULL' for n in expected]:
            raise Fail(f'{what}: the port\'s Assert reports: {port}')
        if reports != len(port):
            raise Fail(f'{what}: the original reported {reports} Asserts, the port {len(port)}')
        self.counts['destroy: Asserts'] = len(port)
        port_timers = (I32 * 16)()
        left_ids = sorted(port_timers[k] for k in range(p.probe_sp_timers_left(port_timers)))
        p.probe_sp_timers_end()
        o.u32(APPLICATION, saved_app)
        self.check(f'{what}: the timers left (objective timers removed)', sorted(self.timers), left_ids)
        self.check(f'{what}: which they are', sorted([base - 1, base + count, base + count + 1]), left_ids)
        self.counts['destroy: objective timers removed'] = self.counts.get('destroy: objective timers removed', 0) + count
        # What is left, in probe_sp_left's order.
        left = (I32 * 64)()
        n = p.probe_sp_left(left)
        sc = self.scenario
        orig_left = [o.r32(at) != 0 for at in LEFT_GLOBALS] + [o.r32(COMMANDERS) != 0, o.r32(COMMANDERS + 4) != 0]
        orig_left += [o.r32(sc + off) != 0 for off in (0x224, 0x248, 0x23c, 0x218)] + [o.r32(sc + 0x214), o.r32(ENDING)]
        orig_left += [o.r32(sc + off) != 0 for off in (0x260, 0x264, 0x268, 0x26c, 0x270, 0x274, 0x1b8, 0x1b4)]
        orig_left += [o.r32(EYE) != 0]
        self.check(f'{what}: the globals and fields it leaves', [int(x) for x in orig_left], list(left)[:n])
        self.counts['destroy: fields checked'] = n
        p.probe_sp_put_back_world()
        # Everything the held-back lists held, and the pilots of the table, are gone.
        for a in held:
            if a in self.kind:
                self.drop_before(a)
                self.drop_after(a)
        for a in list(self.pilots_made):
            if a in self.pilots_in_table:
                self.pilots_made.remove(a)
                del self.p2o[self.o2p[a]], self.o2p[a]
        self.teams = []
        self.compare_heaps('after destroy')

    # A part.
    def draw_part(self, rng, ident, kind, mp):
        home = s32(self.o.r32(self.team + 8))
        half = self.half() * 0.6
        names = [n for n in PROFILE_NAMES.get(kind, []) if self.good.get((ident, n))]
        profile = rng.choice(names) if names and rng.random() < 0.7 else 'NONE'
        return {
            'number': ident, 'paint': rng.choice((-1, -1, 0, 1, 2, 5, 9)), 'awake': rng.choice((0, 1)),
            'onMap': rng.choice((0, 1, 1, 1)), 'destroyed': 0,
            'x': tb_f32(rng.uniform(-half, half)), 'y': tb_f32(rng.uniform(-half, half)),
            'z': tb_f32(rng.uniform(0, 400)), 'field24': rng.randrange(0, 3),
            'rotation': tb_f32(rng.choice((0.0, 90.0, 180.0, 270.0, 45.0, rng.uniform(-400, 400)))),
            'gesture': rng.randrange(0, 12), 'alignment': rng.choice((-1, 1, home, 0)),
            'team': rng.choice((0, 0, 1, 1) if kind in (ELEMENTAL, GV) else (0, 1, 2, 3)),
            'commander': rng.choice((-1, 0, 1, 1)),  # (a mover with no team: the original reads address 8)
            'field38': rng.randrange(0, 4), 'controlType': rng.choice((1, 2, 2, 2, 5) if kind == ELEMENTAL else (1, 2, 2, 2, 3, 5)),  # (an elemental's kind 3 with an id of -1: the original writes through null)
           
            'controlData': rng.choice((3, 3, 3, 3, 2) if kind == ELEMENTAL else (2, 2, 2, 0xffffffff, 3)) & 0xffffffff,
            'profile': profile,
            'pilot': rng.randrange(1, PILOTS_ALL + 1), 'unit': rng.randrange(0, 4),
        }

    def write_part(self, i, d):
        image = part_bytes(d)
        self.o.write(self.part_table + PART_SIZE * i, image)
        self.probe.probe_sp_set_part(i, image)

    def orig_part(self, i):
        return bytes(self.o.read(self.part_table + PART_SIZE * i, PART_SIZE))

    def compare_part(self, i, what):
        image = ctypes.create_string_buffer(PART_SIZE)
        obj = self.probe.probe_sp_get_part(i, image)
        a = self.orig_part(i)
        object_a = struct.unpack_from('<I', a, 0)[0]
        stale = self.o.r32(self.part_table + PART_SIZE * i + 0x14) and self.made.get(i) != object_a
        # (destroyPartObject leaves the pointer to the object it deleted: both sides dangle, and the address may be
        # another part's object by now)
        if not stale and ((object_a == 0) != (not obj) or (object_a and object_a in self.kind and self.o2p[object_a] != obj)):
            raise Fail(f'{what}: part {i}: its object: original {object_a:#x}, port {obj!r}; known as {self.o2p.get(object_a, 0):#x}, kind {self.kind.get(object_a)}, in made {object_a in self.made.values()}, part of {[j for j, v in self.made.items() if v == object_a]}')
        if a[4:] != image.raw[4:]:
            k = next(j for j in range(4, PART_SIZE) if a[j] != image.raw[j])
            raise Fail(f'{what}: part {i} differs at +{k:#x}: original {a[k:k + 4].hex()}, port '
                       f'{image.raw[k:k + 4].hex()}')
        return object_a

    # Lists.
    def orig_queue(self, queue):
        o, out = self.o, []
        node = o.r32(queue) if queue else 0
        while node and len(out) < 20000:
            at = o.r32(node + 0xc)
            while at and len(out) < 20000:
                out.append(at)
                at = o.r32(at + 0x10)
            out.append(0)
            node = o.r32(node + 8)
        return out

    def port_queue(self, which):
        n = 20000
        buf = (P * n)()
        k = self.probe.probe_sp_list(which, buf, n)
        return [buf[i] or 0 for i in range(k)]

    def compare_lists(self, what):
        o = self.o
        o2p = lambda a: self.o2p.get(a, a) if a else 0  # noqa: E731
        for name, queue, which in (('scenarioObjectList', self.queue, 0), ('objectList', o.r32(OBJECT_LIST), 1)):
            orig = [o2p(a) for a in self.orig_queue(queue)]
            port = self.port_queue(which)
            if orig != port:
                raise Fail(f'{what}: {name}: original {[hex(a) for a in orig]}, port {[hex(a) for a in port]}')
        for w in (1, -1):
            orig, port = self.mech_list(w)
            if [o2p(a) for a in orig] != port:
                raise Fail(f'{what}: mech list {w}: original {len(orig)} objects, port {len(port)}, or in another order')

    def compare_roster(self, what):
        out = (I32 * 100)()
        n = self.probe.probe_sp_roster_get(out)
        orig = [s32(self.o.r32(ROSTER + 8 * k + 4)) for k in range(self.o.r32(ROSTER_COUNT))]
        self.check(f'{what}: the created-parts roster', orig, list(out)[:n])

    def compare_mp(self, what):
        out = (U64 * 64)()
        n = self.probe.probe_sp_mp_log(out, 64 // 3 * 3)
        port = [(out[3 * k], self.p2o.get(out[3 * k + 1], out[3 * k + 1]), out[3 * k + 2]) for k in range(n)]
        orig, self.mp_log = self.mp_log, []
        self.check(f'{what}: the network game\'s roster calls', orig, port)

    def heap_memory(self, what, oh, ph, masks=()):
        """As the vehicles', less the records of the objects the parts made on the object map (the port's are beside
        the heap's block, which holds what its previous owner left)."""
        if oh == self.sys_orig:
            tables = [b for b in (self.part_table, self.warrior_table) if b]  # (the port's tables stand beside their blocks)
            names = [self.o.r32(m + off) for m in self.made.values() if m in self.kind and self.kind[m] in tb.BUILDINGS
                     for off in tb.BLOCKS[self.kind[m]][1:]]  # (the name, compared by its text; its other blocks)
            ours = set(self.made.values()) | self.ever  # (a deleted object's record stays on the map)
            records = [b for b in self.in_use(oh) if self.o.r32(b) in ours and (self.o.r32(b - 8) & ~1) <= 0x40]
            masks = list(masks) + self.taken(oh, [self.o.r32(m + 0x3c) for m in self.made.values() if m in self.kind]
                                             + records + tables + [n for n in names if n] + self.left_system) \
                + [m for team in self.teams for m in table_slack(self, team)]  # (a building's sensor data grows its team's table)
        super().heap_memory(what, oh, ph, masks)

    def drop_before(self, a):
        """An object the lists' remove is about to delete: its pilot and carried ones let go of it."""
        self.settled_apps -= {block for block, _ in self.appearances_of(a)}
        for x in self.elementals:
            if x != a and x in self.kind and self.o.r32(x + 0x8d4) == a:
                self.write_fields(x, [(0x8d4, bytes(4))])
        pilot = self.pilot_of.pop(a, None)
        if pilot:
            self.pilot_write_pointer(pilot, PILOT_VEHICLE, 0, None)

    def drop_after(self, a):
        self.forget(a)
        self.elementals = [x for x in self.elementals if x != a]
        self.vehicles = [x for x in self.vehicles if x != a]
        self.profiled.discard(a)
        self.whole.discard(a)
        self.pieces = [x for x in self.pieces if x != a]

    # What a new object is.
    def adopt(self, i, a, what):
        """The object a part made, on both sides: paired, its parts known, and compared."""
        c = self.o2p.get(a)
        image = ctypes.create_string_buffer(PART_SIZE)
        c = self.probe.probe_sp_get_part(i, image)
        if not c:
            raise Fail(f'{what}: part {i}: the original made {a:#x}, the port nothing')
        kind = self.add_object(a, c, what)
        self.ever.add(a)
        if kind == ELEMENTAL:
            self.elementals.append(a)
        elif kind == GV:
            self.elementals.append(a)
            self.vehicles.append(a)
        if kind in (ELEMENTAL, GV):
            img, ptrs = ctypes.create_string_buffer(0x8a0), (U64 * 64)()
            self.probe.probe_mo_get(c, img, ptrs)
            rec = self.o.r32(a + 0x3c)
            if rec and ptrs[fx.POINTERS[0x3c]]:
                self.pair(rec, ptrs[fx.POINTERS[0x3c]])
            control = self.o.r32(a + 0x1c8)
            if control and self.o.r32(control + 8) and self.o.r32(control + 8) not in self.orders:
                self.orders.append(self.o.r32(control + 8))
        else:
            ptrs = self.port_image(a)[1]
            rec = self.o.r32(a + 0x3c)
            if rec and ptrs and ptrs[fx.POINTERS[0x3c]]:
                self.pair(rec, ptrs[fx.POINTERS[0x3c]])
        pilot = self.o.r32(a + 0x124) if kind in (ELEMENTAL, GV) else 0
        if pilot:
            if pilot not in self.o2p:
                raise Fail(f'{what}: object {a:#x}\'s pilot {pilot:#x} isn\'t one of the test\'s')
            self.pilot_of[a] = pilot
        return kind

    def compare_new(self, a, kind, profiled, what):
        if kind in (ELEMENTAL, GV):
            self.settle_items(a, False)
            if kind == GV:
                if profiled:
                    self.profiled.add(a)
                    self.whole.add(a)
                self.compare_vehicle(a, what)
            else:
                self.compare_elemental(a, what)
        else:
            self.settle(a)
            self.compare_object(a, what)

    def check_world(self, what):
        self.compare_fatals(what)
        self.compare_log(what)
        self.compare_elog(what)
        self.compare_blog(what)
        self.compare_lists(what)
        self.compare_roster(what)
        self.compare_mp(what)
        self.compare_pilots(what)


PILOTS_ALL = 12


def tb_f32(v):
    return struct.unpack('<f', struct.pack('<f', v))[0]


def tb_unset(t, kind):
    return ()


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 400
    start = time.time()
    rng = random.Random(1361)
    t = Parts(rng)
    o, p = t.o, t.probe
    counts = t.counts
    t.ident_of = {}
    try:
        terrobj_world(t, rng, PACKET_KIND)
        t.make_sides()
        p.probe_bd_hooks()
        t.setup_elementals()
        t.compare_all('the sides made')
        t.marine_world(rng)
        t.compare_all('the world made')
        # The network game's roster calls, stood in for on the original's side.
        def mp(kind):
            def stub(o):
                if kind == 1:
                    t.mp_log.append((1, o.arg(0), 0))
                elif kind == 2:
                    t.mp_log.append((2, o.arg(1), o.arg(0)))
                else:
                    t.mp_log.append((3, o.arg(0), 0))
                return 0
            return stub
        o.stub_function(ADD_MOVER, mp(1), 4)
        o.stub_function(ADD_PLAYER_MOVER, mp(2), 8)
        o.stub_function(ADD_LOCAL_MOVER, mp(3), 4)
        # GroundVehicleType::handleDestruction (a hook on the port's side): logged as 4 (the vehicle, the collider), 1.
        o.stub_function(GV_DESTRUCTION, lambda o: (t.mp_log.append((4, o.arg(0), o.ecx)), 1)[1], 8)
        o.stub_function(EL_DESTRUCTION, lambda o: (t.mp_log.append((5, o.arg(0), o.ecx)), 1)[1], 8)
        p.probe_sp_hooks(1)
        t.find_profiles(rng)
        t.compare_heaps('the profiles tried')
        for count, hole in ((3, None), (4, 2), (1, None), (2, 1), (0, None), (5, None)):
            t.destroy_warriors(rng, f'destroyWarriors({count} pilots, {hole} missing)', count, hole)
            counts['destroyWarriors'] = counts.get('destroyWarriors', 0) + 1
        t.scenario_world(rng)
        kinds = {k: v for k, v in t.idents.items() if k in (ELEMENTAL, GV) or k in tb.BUILDINGS}
        counts['kinds'] = ','.join(sorted(str(fx.NAMES.get(k, k)) for k in kinds))
        free = list(range(PARTS))
        for r in range(rounds):
            what = f'round {r}'
            held = [i for i in t.held]
            made = [i for i in t.made if i not in t.held]
            o.u32(MPLAYER, 0)
            p.probe_sp_mp(0, 0)
            t.mp_log = []
            choice = rng.random()
            movers = sum(1 for a in t.made.values() if t.kind.get(a) in (ELEMENTAL, GV))
            if movers >= 20 and choice < 0.5:
                choice = 0.9  # (the controls' pool holds so many)
            if choice < 0.5 or not (held or made):
                if not free:
                    counts['idle: no free part'] = counts.get('idle: no free part', 0) + 1
                    continue
                i = free.pop(rng.randrange(len(free)))
                kind = rng.choice(list(kinds))
                if kind in tb.BUILDINGS and t.free_sensors() < 12:  # (a building's type may ask for a sensor)
                    kind = rng.choice((ELEMENTAL, GV))
                ident = rng.choice(t.idents[kind])
                # (a mover made in a network game takes a name block from objectTypeCache: not driven)
                mp_on = kind not in (ELEMENTAL, GV) and rng.random() < 0.4
                local = rng.randrange(0, 3)
                p.probe_sp_mp(1 if mp_on else 0, local)
                t.mp_log = []
                d = t.draw_part(rng, ident, kind, mp_on)
                t.write_part(i, d)
                t.piece_world()
                o.u32(MPLAYER, t.mp_block if mp_on else 0)
                if mp_on:
                    o.u32(t.mp_block + 0x2f4, local)
                p.probe_sp_mp(1 if mp_on else 0, local)  # (piece_world's world() set the port's MPlayer by its own draw)
                cache = o.r32(fx.OBJECT_CACHE)
                blocks_before = set(t.in_use(cache))
                sys_before = set(t.in_use(t.sys_orig))
                try:
                    t.op = f'{what}: createPartObject({i}) kind {fx.NAMES.get(kind, kind)} {d["profile"]} onMap {d["onMap"]} control {d["controlType"]}/{d["controlData"]:#x} team {d["team"]} pilot {d["pilot"]}'
                    t.call(CREATE_PART, ecx=t.scenario, args=(i,))
                except GameEnded:
                    # createObject gave none: the original reports " Couldnt create object number" and its game ends
                    # there; the port's Fatal returns (FIX (A)) and the part keeps no object.
                    orig = [f & 0xffffffff for f in t.orig_fatals]
                    if orig != [d['number']]:
                        raise Fail(f'{what}: the original ended in createPartObject (part {i}) with {[hex(f) for f in orig]}')
                    t.left_objects += sorted(set(t.in_use(cache)) - blocks_before)  # (the original's block it never gave back)
                    t.left_system += sorted(set(t.in_use(t.sys_orig)) - sys_before)
                    p.probe_sp_create(i)
                    t.compare_fatals(what)
                    t.compare_part(i, what)
                    if o.r32(t.part_table + PART_SIZE * i) != 0:
                        raise Fail(f'{what}: part {i} kept an object after the Fatal')
                    counts['createObject gave none: the same Fatal'] = counts.get('createObject gave none: the same Fatal', 0) + 1
                    free.append(i)
                    continue
                p.probe_sp_create(i)
                t.compare_fatals(what)
                a = t.compare_part(i, what)
                if not a:  # (init failed: the blocks it made stay with the original, its name's, its appearance's)
                    t.left_system += sorted(set(t.in_use(t.sys_orig)) - sys_before)
                    t.left_objects += sorted(set(t.in_use(cache)) - blocks_before)
                counts['parts made' if a else 'parts with no object'] = counts.get('parts made' if a else 'parts with no object', 0) + 1
                if a:
                    k = t.adopt(i, a, what)
                    t.made[i] = a
                    if not d['onMap'] and k in (ELEMENTAL, GV):
                        t.held[i] = a
                        t.write_fields(a, [(0xc, struct.pack('<i', 0x200 + i))])  # (its id in the world)
                    t.compare_new(a, k, d['profile'] != 'NONE', f'{what}: part {i}')
                    key = f'{fx.NAMES.get(k, k)} {"held" if not d["onMap"] else "on the map"}'
                    counts[key] = counts.get(key, 0) + 1
            elif choice < 0.65 and held:
                i = rng.choice(held)
                a = t.held.pop(i)
                ident = 0x200 + i
                t.op = f'{what}: createScenarioObject({ident:#x})'
                t.call(CREATE_SCENARIO, ecx=t.scenario, args=(ident,))
                p.probe_sp_create_scenario(ident)
                t.compare_fatals(what)
                counts['made from the held-back list'] = counts.get('made from the held-back list', 0) + 1
            elif choice < 0.72:
                way = rng.choice(('again', 'destroyed', 'unknown id', 'id out of range'))
                if way == 'again' and t.made:
                    i = rng.choice(list(t.made))
                    t.op = f'{what}: createPartObject({i}) again'
                    t.call(CREATE_PART, ecx=t.scenario, args=(i,))
                    p.probe_sp_create(i)
                elif way == 'destroyed' and t.dead:
                    i = rng.choice(t.dead)
                    t.op = f'{what}: createPartObject({i}) on a destroyed part'
                    t.call(CREATE_PART, ecx=t.scenario, args=(i,))
                    p.probe_sp_create(i)
                elif way == 'unknown id':
                    ident = rng.choice((0x200 + rng.randrange(PARTS, 3000), 0x300, 0xfff, 0x1000, 0))
                    t.op = f'{what}: createScenarioObject({ident:#x}), no such object'
                    t.call(CREATE_SCENARIO, ecx=t.scenario, args=(ident,))
                    p.probe_sp_create_scenario(ident)
                elif way == 'id out of range' and held:
                    i = rng.choice(held)
                    a = t.held[i]
                    bad = rng.choice((0x1ff, 0x1000, 0xfff + 5, 0))
                    t.write_fields(a, [(0xc, struct.pack('<i', bad))])
                    t.op = f'{what}: createScenarioObject({bad:#x}) of a part id out of range'
                    try:
                        t.call(CREATE_SCENARIO, ecx=t.scenario, args=(bad,))
                        raise Fail(f'{what}: the original made an object of id {bad:#x}')
                    except GameEnded:
                        pass
                    p.probe_sp_create_scenario(bad)
                    t.compare_fatals(what, first=True)
                    t.write_fields(a, [(0xc, struct.pack('<i', 0x200 + i))])
                else:
                    continue
                t.compare_fatals(what)
                counts[f'extra: {way}'] = counts.get(f'extra: {way}', 0) + 1
            else:
                cand = [i for i in t.made if o.r32(t.part_table + PART_SIZE * i + 0x14) == 0
                        and t.made[i] in t.kind and t.kind[t.made[i]] in (ELEMENTAL, GV)
                        and not (t.kind[t.made[i]] == GV and o.r32(t.made[i] + 0x930))]
                if not cand:
                    counts['idle: nothing to destroy'] = counts.get('idle: nothing to destroy', 0) + 1
                    continue
                i = rng.choice(cand)
                a = t.made[i]
                gone = i not in t.held  # (a held-back object isn't on objectList: not deleted)
                if gone:
                    t.drop_before(a)
                t.op = f'{what}: destroyPartObject({i}) {fx.NAMES.get(t.kind.get(a))} held {not gone}'
                t.call(DESTROY_PART, ecx=t.scenario, args=(i,))
                p.probe_sp_destroy_part(i)
                t.compare_fatals(what)
                if gone:
                    t.drop_after(a)
                    del t.made[i]
                    (free if rng.random() < 0.5 else t.dead).append(i)  # (its slot made again, or left destroyed)
                counts['parts destroyed' + ('' if gone else ' (held back)')] = \
                    counts.get('parts destroyed' + ('' if gone else ' (held back)'), 0) + 1
            t.check_world(what)
            for i in range(PARTS):
                t.compare_part(i, what)
            if r % 20 == 19:
                t.compare_heaps(f'after {what}')
        t.compare_heaps('the end')
        # createPartObject's guards, asked of the port alone: the original reads and writes through 0 where the part
        # has no pilot, its object no appearance, or the mission no home team.
        slot = free[0] if free else 0  # (the case uses the slot and puts its bytes back)
        for mode, name in ((0, 'no pilot'), (1, 'no appearance'), (2, 'no home team')):
            out = (I32 * 4)()
            p.probe_sp_guard(slot, mode, out)
            t.check(f'createPartObject, {name}: made, its part number', [1, slot], list(out)[:2])
            counts[f'createPartObject guard: {name}'] = 1
            t.compare_heaps(f'createPartObject, {name}')
        t.destroy_world(rng)
        p.probe_sp_restore()
        p.probe_sp_mp(0, 0)
        p.probe_mr_unhook()
        p.probe_el_unhook()
        p.probe_bd_unhook()
        p.probe_to_unhook()
        p.probe_tr_unhook()
        p.probe_fx_unhook()
        t.pilots_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e} (during {getattr(t, "op", None)}; after {counts})')
    except UcError as e:
        eip = o.uc.reg_read(UC_X86_REG_EIP)
        finish(False, f'FAIL: the original stopped at {eip:#x} ({e}) during {getattr(t, "op", None)}, after {counts}')
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    finish(True, f'PASS: {rounds} rounds ({fns}); {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
