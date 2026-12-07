"""The ground vehicles, part 5 (docs/vehicles.md, MC1-122): GroundVehicle::fireWeapon and handleWeaponFire against the
original x86.

    .venv/bin/python tests/differential/test_gvfire.py [worlds [steps]]

test_gvhits.py's world (the real map, real pilots, vehicles with a type, an appearance and a control), each round one
call on a vehicle whose weapon, ammunition and crew are drawn: fireWeapon at another vehicle (its class 2, 3, 4, 8 or
another), at a point or at none, aimed or not, in a network game (the server or a client) or not; or handleWeaponFire
for a shot another machine sent (a hit, with its missiles and the anti-missile systems' count, or a miss at a point).
createObject is stood in for on both sides (the original's by the test, the port's through the object type hook) and
makes a bullet, a laser or a projectile laser; the original's connects run real. Compared after each call: the
answer, the types createObject was asked for, the object made (its owner, target, hot spots, target position and
shots) and its place on the weapon list, the vehicle, its target and the pilots, the network's chunks, the Fatal
reports and the random seed.
"""
import ctypes
import math
import os
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402
from original import finish  # noqa: E402
import netchunks  # noqa: E402
from terrain import GAME_MAP, TER_MARK_RADIUS, Fail, bits, f32  # noqa: E402
from test_effects import F, I32, P, U64  # noqa: E402
from test_elemshoot import (APPLY_DIFFICULTY_WEAPON, CLAN_LIST, CREATE_OBJECT, INNER_LIST, LAYOUT, SCENARIO, SIZES,  # noqa: E402
                            WEAPON_LIST, WATCHER_SET, ElemShoot)
from test_elementals import u32  # noqa: E402
from test_elemfire import ANTI_STATS, CLAN_ANTI  # noqa: E402
from test_gvhits import GVHits  # noqa: E402
from test_gvmove import F32P  # noqa: E402
from test_refit import TMAP_GLOBAL, VEHICLE  # noqa: E402
from test_mover import HEAP_FREE  # noqa: E402
from test_wchunk import FILE_CTOR, FILE_DELETE, FILE_DTOR, FILE_NEW, FILE_WRITE_STRING  # noqa: E402
from fastfiles import FAST_FILES, FF_INIT, MAX_FAST_FILES, archives, s32  # noqa: E402
import test_gvhits  # noqa: E402
import test_mover  # noqa: E402

test_mover.PAIRED = (*test_mover.PAIRED, 0x894)  # (calcAttackChance's stationary target: a unit in this world)
import test_effects as fx  # noqa: E402

FIRE, HANDLE = 0x006703a0, 0x006719a0
INIT_LIST, WATCHERS = 0x00656810, 0x007e3740
MASTER_LIST, NUM_COMPONENTS, CLAN_AMS, IS_AMS = 0x007dd054, 0x007dd050, 0x0078ebc0, 0x0078ebc4
# The blocks the rounds must reach in the original: each function's decisions, by address.
BLOCKS = {
    'fireWeapon': {
        0x6703b5: 'status not 0', 0x6703d5: 'not a weapon', 0x6703f2: 'not ready', 0x67040d: 'a drone just made',
        0x67046f: 'no target', 0x6704d4: 'no shot', 0x670571: 'in range', 0x67057b: 'no crew', 0x6705c4: 'a unit target',
        0x670727: 'hit', 0x670769: 'hit, missiles', 0x670cde: 'hit, one shot', 0x6707eb: 'all missiles shot down',
        0x6708f2: 'hit, missiles, as the server', 0x670d72: 'hit, one shot, as the server', 0x670e63: 'hit at a point, as the server',
        0x670caa: 'hit at a point', 0x6711a6: 'miss', 0x6711ef: 'miss, missiles', 0x67153f: 'miss, one shot',
        0x671387: 'miss, missiles, as the server', 0x671692: 'miss, one shot, as the server',
        0x6706cc: 'aimed at a moving unit', 0x67070b: 'aimed hit', 0x671875: 'target pilot alarm',
        0x67188a: 'clan mech list', 0x6718da: 'inner sphere mech list', 0x671941: 'group', 0x67194b: 'group told'},
    'handleWeaponFire': {
        0x6719fa: 'hit', 0x671a3b: 'hit, missiles', 0x671cce: 'hit, one shot', 0x671f71: 'miss', 0x671ee1: 'miss at a point',
        0x672012: 'miss, missiles', 0x67215e: 'miss, one shot', 0x6722a1: 'tail', 0x6722bf: 'target pilot told',
        0x6722f3: 'clan mech list', 0x672343: 'inner sphere mech list', 0x6723aa: 'group', 0x671f38: 'hit at a point'}}
COVER = {a: f'{fn} {name} {a:#x}' for fn, blocks in BLOCKS.items() for a, name in blocks.items()}
NOT_REACHED = {}
TYPES = (2, 3, 4, 8)
OTHERS = (1, 5, 0x10, 0x15, 0x1c)


class GVFire(GVHits):
    def __init__(self):
        super().__init__()
        p, o = self.probe, self.o
        sigs = {'probe_mc_init_list': ([ctypes.c_char_p, I32, ctypes.c_float, ctypes.c_float], I32), 'probe_ot_fastfile_slot': ([], None),
                'probe_fastfile_init': ([ctypes.c_char_p], I32), 'probe_ef_world': ([ctypes.c_float, ctypes.c_float], None),
                'probe_ef_team': ([P, P], None), 'probe_em_anti': ([ctypes.POINTER(ctypes.c_int32), ctypes.c_int32, ctypes.c_float], None),
                'probe_el_set_item': ([P, I32, ctypes.c_char_p], None), 'probe_el_item': ([P, I32, ctypes.c_char_p], None),
                'probe_el_set_ammo_word': ([P, I32, I32], None), 'probe_ef_body': ([P, I32, ctypes.c_char_p], None),
                'probe_ter_mark': ([I32, F, F, F, F, F, I32], None),
                'probe_gf_fire': ([P, P, I32, ctypes.POINTER(U64)], I32),
                'probe_gf_handle': ([P, P, I32, ctypes.POINTER(U64)], I32),
                'probe_gf_made': ([], P), 'probe_gf_types': ([ctypes.POINTER(U64), I32], I32), 'probe_gf_clear': ([], None),
                'probe_gf_listed': ([ctypes.POINTER(P)], I32),
                'probe_gf_lists': ([I32, ctypes.POINTER(P), I32, ctypes.POINTER(P)], None), 'probe_gf_unlink': ([P], None),
                'probe_gf_group': ([P, I32, ctypes.POINTER(P)], None), 'probe_gf_watchers': ([I32], None), 'probe_gf_crew': ([P, I32], None), 'probe_gf_free_parts': ([], None),
                'probe_sh_get': ([P, P, ctypes.POINTER(U64)], None), 'probe_mr_seed': ([I32, ctypes.c_uint32], ctypes.c_uint32)}
        for name, (args, res) in sigs.items():
            fn = getattr(p, name, None)
            if fn is not None:
                fn.argtypes, fn.restype = args, res
        self.fire_on, self.kind_next, self.made, self.made_types = False, 0, 0, []
        self.reached_f = {}

        def reach(uc, address, size, name):
            self.reached_f[name] = self.reached_f.get(name, 0) + 1
        for address, name in COVER.items():
            o.uc.hook_add(UC_HOOK_CODE, reach, name, begin=address, end=address)
        o.stub_function(CREATE_OBJECT, self.make_fx, 0, when=lambda orig: self.fire_on)
        self.master_weapons = []

    make_fx = ElemShoot.make_fx
    made_list = ElemShoot.made_list
    compare_fx = ElemShoot.compare_fx

    def load_components(self):
        """MISC.FST (the parts table) registered in a slot added on both sides and the master list read from it."""
        o, p = self.o, self.probe
        count = o.r32(MAX_FAST_FILES)
        slots = o.alloc(4 * (count + 1))
        old = o.r32(FAST_FILES)
        for i in range(count):
            o.u32(slots + 4 * i, o.r32(old + 4 * i))
        o.u32(slots + 4 * count, 0)
        o.u32(FAST_FILES, slots)
        o.u32(MAX_FAST_FILES, count + 1)
        p.probe_ot_fastfile_slot()
        fst = str(archives()['MISC.FST'])
        a, c = self.call(FF_INIT, args=(self.cstr(fst),)), p.probe_fastfile_init(fst.encode())
        if a != c:
            raise Fail(f'FastFileInit MISC.FST: original {a}, port {c}')
        files = {a: o.stubs.pop(a) for a in (FILE_NEW, FILE_CTOR, FILE_WRITE_STRING, FILE_DTOR, FILE_DELETE) if a in o.stubs}
        try:  # (the tactical map's file stand-ins are not the parts table's)
            a = self.call(INIT_LIST, args=(self.cstr('data\\objects\\compbas.csv'), 0xff, bits(1.0), bits(1.0)))
        finally:
            o.stubs.update(files)
        c = p.probe_mc_init_list(b'data\\objects\\compbas.csv', 0xff, 1.0, 1.0)
        self.check('initMasterComponentListEXCEL', a, c)

    def free_components(self):
        """The master list let go on both sides (the heap is as the map's unload expects it)."""
        o, p = self.o, self.probe
        parts = o.r32(MASTER_LIST)
        self.call(HEAP_FREE, ecx=self.sys_orig, args=(parts,))
        o.u32(MASTER_LIST, 0)
        p.probe_gf_free_parts()

    def world_made(self, rng, w):
        super().world_made(rng, w)
        o, p = self.o, self.probe
        self.nodes = {}
        self.saved_globals = {a: o.r32(a) for a in (WEAPON_LIST, CLAN_LIST, INNER_LIST, SCENARIO)}
        for name, at in (('weapons', WEAPON_LIST), ('clan', CLAN_LIST), ('inner', INNER_LIST)):
            self.nodes[name] = o.alloc(0x18)
            o.write(self.nodes[name], bytes(0x18))
            o.u32(at, self.nodes[name])
        self.saved_globals[WATCHERS] = o.r32(WATCHERS)
        block, array = o.alloc(12), o.alloc(800)
        o.write(block, bytes(12))
        o.write(array, bytes(800))
        o.u32(block + 4, 200)
        o.u32(block + 8, array)
        o.u32(WATCHERS, block)
        p.probe_gf_watchers(1)
        self.scenario_block = o.alloc(0x300)
        o.write(self.scenario_block, bytes(0x300))
        o.u32(SCENARIO, self.scenario_block)
        p.probe_ef_world(0.0, 0.0)
        for m in self.mine:  # (every movers' team: the line of sight is its team's)
            team = rng.choice(self.teams)
            o.u32(m + 0x40, team)
            p.probe_ef_team(self.ports[m], self.o2p[team])
        for m in self.mine:  # (the whole map seen by both sides about each)
            x, y, z = struct.unpack('<3f', o.read(m + 0x18, 12))
            for who in (1, 2):
                self.call(TER_MARK_RADIUS, ecx=self.land, args=(self.vec(x, y, z), self.vec(0, 0, 0), bits(360.0),
                                                                bits(3000.0), who))
                p.probe_ter_mark(1, x, y, z, 360.0, 3000.0, who)
        parts = o.r32(MASTER_LIST)
        self.masters = {}
        for i in range(s32(o.r32(NUM_COMPONENTS))):
            if s32(o.r32(parts + 0x84 * i)) == -1:
                continue
            self.masters.setdefault(s32(o.r32(parts + 0x84 * i + 8)), []).append(i)
        self.weapons = [i for f in (6, 7, 8, 9) for i in self.masters.get(f, [])]
        self.energy = [i for i in self.weapons if o.read(parts + 0x84 * i + 0x64, 1)[0] == 0]
        self.ams = [v for v in (s32(o.r32(CLAN_AMS)), s32(o.r32(IS_AMS))) if 0 <= v < 0x100]
        self.compare_everything(f'{w}: the fire world made')

    def world_ending(self, rng, w):
        o, p = self.o, self.probe
        for m in self.mine:
            p.probe_ef_team(self.ports[m], None)
            o.u32(m + 0x40, 0)
        for a, v in self.saved_globals.items():
            o.u32(a, v)
        p.probe_gf_watchers(0)
        super().world_ending(rng, w)

    def items_of(self, m):
        o = self.o
        inv = o.r32(m + 0x114)
        other, weapons = o.read(m + 0x118, 2)
        return inv, other, weapons

    def set_item(self, m, i, change):
        o, p = self.o, self.probe
        inv = o.r32(m + 0x114)
        item = bytearray(o.read(inv + 0x1c * i, 0x18))
        change(item)
        o.write(inv + 0x1c * i, bytes(item))
        p.probe_el_set_item(self.ports[m], i, bytes(item))

    def draw_ams(self, rng, target, force=False):
        """The target's anti-missile systems (+0x150: the count, then the items): items with an ammo type its totals
        hold (the original reads through it); 0 or more of them. Whether it has any."""
        o = self.o
        inv, other, weapons = self.items_of(target)
        types = s32(o.r32(target + 0x120) << 24) >> 24
        usable = [i for i in range(other + weapons)
                  if 0 <= struct.unpack_from('<h', o.read(inv + 0x1c * i, 0x18), 0xe)[0] < types] if inv else []
        if not usable or (not force and rng.random() < 0.4):
            self.mover_set(target, [(0x150, bytes([0, 0, 0, 0, 0]))])
            return False
        n = rng.randrange(1, 5)
        self.mover_set(target, [(0x150, bytes([n] + [rng.choice(usable) for _ in range(4)]))])
        return True

    def draw_target(self, rng, m, master, aim):
        """Another vehicle near m, or none: (target, class before, body set)."""
        o, p = self.o, self.probe
        others = [a for a in self.mine if a != m and self.kinds[a] == VEHICLE and o.r32(a + 0x3c)]
        if not others or rng.random() < 0.15:
            return 0, 0, False, aim
        target = rng.choice(others)
        x, y, z = struct.unpack('<3f', o.read(m + 0x18, 12))
        reach = struct.unpack('<4f', bytes(o.read(master + 0x68, 16)))
        d = rng.choice((rng.uniform(0, 30), rng.uniform(reach[0], max(reach[3], reach[0] + 1)), rng.uniform(0, 400)))
        angle = rng.uniform(0, 6.283)
        self.mover_set(target, [(0x18, struct.pack('<3f', f32(x + d * math.cos(angle)), f32(y + d * math.sin(angle)), f32(z)))])
        cls = o.r32(target + 4)
        nbody = struct.unpack('<b', o.read(target + 0xfc, 1))[0]
        newcls = rng.choice(TYPES * 4 + OTHERS)
        if newcls in TYPES and not o.r32(target + 0x124):  # (no pilot to tell: the original calls through 0, FIX (A))
            newcls = rng.choice(OTHERS)
        if newcls == 2 and nbody < 5:  # (a hit location past its body locations: the original reads past the array, FIX (A))
            newcls = 3
        clock = struct.unpack('<f', o.read(test_gvhits.SCENARIO_TIME, 4))[0]
        self.mover_set(target, [(0x30, struct.pack('<i', rng.choice((0, 0, 0, 0, 0, 0, 4, 5)))),
                                (4, struct.pack('<i', newcls)), (0xc, struct.pack('<i', rng.randrange(1, 200))),
                                (0xbc, struct.pack('<f', f32(clock + rng.choice((-5.0, -2.0, -1.0, 0.0, 1.0, 3.0)))))])
        self.draw_ams(rng, target)
        if aim != -1 and aim >= 0:
            aim = rng.randrange(0, max(1, struct.unpack('<b', o.read(target + 0xfc, 1))[0]))
        return target, cls, True, aim

    def with_roster(self, rng, call, units):
        """The call in a network game whose roster holds `units` (its size and the others drawn, the server or a
        client; each unit's index set), the chunks it sent kept as with_net's."""
        o = self.o
        self.sent = ((0, []), (0, []))
        slots = [rng.choice(self.mine + [0, 0]) for _ in range(24)] + [0] * (8 * 12)
        order = rng.sample(range(24), len(units))
        for u, k in zip(units, order):
            slots[k] = u
        saved = {u: struct.unpack('<i', o.read(u + 0x1dc, 4))[0] for u in units}
        for u, k in zip(units, order):
            self.mover_set(u, [(0x1dc, struct.pack('<i', k))])
        if not getattr(self, 'mplayer', 0):
            self.mplayer = o.alloc(netchunks.MPLAYER_SIZE)
        o.write(self.mplayer, bytes(netchunks.MPLAYER_SIZE))
        self.set_network(1, rng.choice((0, 1)), slots)
        n = max(max(order) + 1, rng.choice((0, 3, 24, rng.randrange(25))))
        o.u32(self.mplayer + 0x2c, n)
        self.probe.probe_gn_roster(n)
        self.net_rounds += 1
        self.last_net = (self.network[1], n)
        try:
            return call()
        finally:
            self.sent = (netchunks.original_words(o, self.mplayer), netchunks.port_words(self.probe))
            self.set_network(self.mp)
            self.mplayer = 0
            for u, v in saved.items():
                self.mover_set(u, [(0x1dc, struct.pack('<i', v))])

    def set_clock(self, rng):
        clock = f32(rng.choice((0.0, 10.0, 200.0, rng.uniform(0, 400))))
        return clock

    def fire_step(self, rng, w):
        prep = self.prepare(rng, w)
        if prep is None:
            self.counts['idle: no vehicle'] = self.counts.get('idle: no vehicle', 0) + 1
            return
        m, pilot = prep
        o, p = self.o, self.probe
        inv, other, weapons = self.items_of(m)
        items = sum(o.read(m + 0x118, 3))
        if inv and items and not weapons:  # (some of its items its weapons)
            other = rng.randrange(0, items)
            weapons = items - other
            self.mover_set(m, [(0x118, bytes([other, weapons, 0]))])
        if not inv or not weapons or not self.weapons:
            key = f'idle: inventory {bool(inv)} weapons {weapons} masters {len(self.weapons)}'
            self.counts[key] = self.counts.get(key, 0) + 1
            return
        what = f'{w} round {sum(self.rounds.values())}: vehicle {m:#x}'
        self.environment(rng)
        clock = struct.unpack('<f', o.read(test_gvhits.SCENARIO_TIME, 4))[0]
        parts = o.r32(MASTER_LIST)
        handle = rng.random() < 0.3
        widx = other + rng.randrange(weapons) if rng.random() < 0.92 or handle else rng.randrange(other + weapons + 3)
        types = s32(o.r32(m + 0x120) << 24) >> 24

        totals_now = o.r32(m + 0x11c)
        pool = self.weapons if totals_now and types > 0 else self.energy  # (a shot's ammunition is read through its totals)

        def change(item):
            if rng.random() < 0.85:
                item[0] = rng.choice(pool + (self.ams if rng.random() < 0.1 else []))
            if types > 0:
                struct.pack_into('<h', item, 0xe, rng.randrange(types))
            struct.pack_into('<i', item, 4, rng.choice((0,) * 9 + (1,)))
            struct.pack_into('<f', item, 0x10, rng.choice((clock, clock - 1.0, 0.0, clock - 5.0, clock - 20.0, 0.0, clock + 1.0)))
        if widx < other + weapons + 1 and widx < sum(o.read(m + 0x118, 3)):
            self.set_item(m, widx, change)
        totals = o.r32(m + 0x11c)
        if totals and types > 0 and widx < sum(o.read(m + 0x118, 3)) and rng.random() < 0.6:
            j = struct.unpack_from('<h', o.read(inv + 0x1c * widx, 0x18), 0xe)[0]
            if 0 <= j < types:
                v = rng.choice((9999, 400, 1000))  # (a total run to 0 re-rates the ranges through the items' null rating lists)
                o.u32(totals + 0xc * j + 4, u32(v))
                p.probe_el_set_ammo_word(self.ports[m], 3 * j + 1, v)
        master_id = o.read(inv + 0x1c * widx, 1)[0] if widx < sum(o.read(m + 0x118, 3)) else 0
        master = parts + 0x84 * master_id
        fxn = o.read(master + 0x7c, 1)[0]
        form = s32(o.r32(master + 8))
        damage = struct.unpack('<f', o.read(master + 0x58, 4))[0]
        nmiss = s32(o.r32(master + 0x60))
        if not 0 <= damage * max(nmiss, 1) <= 255:  # (the shot's damage past 255 is init's Assert: the shots' own test)
            self.counts['idle: damage past 255'] = self.counts.get('idle: damage past 255', 0) + 1
            return
        if not handle and form == 9 and nmiss > 15:  # (a chunk holds up to 15 anti-missile hits: the original's Assert, the bounds test's)
            self.counts['idle: more than 15 missiles'] = self.counts.get('idle: more than 15 missiles', 0) + 1
            return
        uses_ammo = o.read(master + 0x64, 1)[0] != 0
        if uses_ammo and widx < sum(o.read(m + 0x118, 3)):
            ammo_type = struct.unpack_from('<h', o.read(inv + 0x1c * widx, 0x18), 0xe)[0]
            if not totals or not 0 <= ammo_type < types:  # (the original reads the shots through the totals: through 0)
                self.counts['idle: an ammunition weapon with no totals'] = self.counts.get('idle: an ammunition weapon with no totals', 0) + 1
                return
        if fxn == 6 or fxn >= 32:
            self.counts['idle: no FX number'] = self.counts.get('idle: no FX number', 0) + 1
            return
        skill = rng.choice((rng.randrange(-5, 20), rng.randrange(60, 127), 100, 127))  # (its pilot's gunnery)
        self.pilot_write(pilot, 0x24, bytes([skill & 0xff]))
        stats = [rng.choice((0, 1, 2, 3)), rng.randrange(1, 3), rng.choice((0, 1, 2)), rng.randrange(1, 3)]  # (a chunk holds up to 15 shot down: 6 x 2 at most)
        clan = rng.choice([master_id, 255, 0])
        o.write(ANTI_STATS, struct.pack('<4i', *stats))
        o.u32(CLAN_ANTI, clan)
        p.probe_em_anti((I32 * 4)(*stats), clan, clock)
        sight, reveal = rng.choice((0.0, 100.0, 500.0, 5000.0)), rng.choice((0.0, 30.0, 300.0))
        o.write(self.scenario_block + 0x278, struct.pack('<2f', sight, reveal))
        p.probe_ef_world(sight, reveal)
        self.mover_set(m, [(0x30, struct.pack('<i', rng.choice((0,) * 17 + (1, 2, 4, 5)))),
                           (0x34, struct.pack('<i', rng.choice((1, -1, -1, 1, 0))))])
        crew = rng.choice((1,) * 19 + (0,))
        o.u32(m + 0x8b4, crew)
        p.probe_gf_crew(self.ports[m], crew)
        aim = -1 if rng.random() < 0.7 else rng.choice((0, 1, 2, 3, 5))  # (-2: the Assert, the original stops there)
        target, cls_before, _, aim = self.draw_target(rng, m, master, aim)
        point = (0, 0, 0)
        use_point = (not target and rng.random() < 0.8) or rng.random() < 0.05
        if use_point:
            x, y, z = struct.unpack('<3f', o.read(m + 0x18, 12))
            d = rng.choice((rng.uniform(0, 30), rng.uniform(0, 400)))
            angle = rng.uniform(0, 6.283)
            point = (f32(x + d * math.cos(angle)), f32(y + d * math.sin(angle)), f32(z))
        if not target:  # (an aimed shot at no target: the original reads the null target in calcAttackChance, 0x68c927)
            aim = -1
        vel = rng.choice((bytes(12), bytes(12), struct.pack('<3f', 1.0, 0.0, 0.0), struct.pack('<3f', 0.0, -2.5, 0.5)))
        self.mover_set(m, [(0x94, vel)])
        members = list(self.mine)
        clan_list, inner_list = rng.sample(members, rng.randrange(0, 4)), rng.sample(members, rng.randrange(0, 4))
        for name, lst, at in (('clan', clan_list, self.nodes['clan']), ('inner', inner_list, self.nodes['inner'])):
            for k, mm in enumerate(lst):
                o.u32(mm + 0x10, lst[k + 1] if k + 1 < len(lst) else 0)
            o.u32(at + 0xc, lst[0] if lst else 0)
            o.u32(at + 0x10, lst[-1] if lst else 0)
        p.probe_gf_lists(len(clan_list), (P * 4)(*[self.ports[x] for x in clan_list]), len(inner_list),
                         (P * 4)(*[self.ports[x] for x in inner_list]))
        grouped = rng.random() < 0.3
        group = []
        if grouped:
            group = rng.sample(self.mine, rng.randrange(0, min(len(self.mine), 6) + 1))
            block = o.alloc(0x50)
            o.write(block, bytes(0x50))
            o.u32(block + 8, len(group))
            for i, g in enumerate(group):
                o.u32(block + 0xc + 4 * i, g)
            old_group = o.r32(m + 0x188)
            p.probe_gf_group(self.ports[m], len(group), (P * 12)(*[self.ports[g] for g in group]))
            o.u32(m + 0x188, block)
        seed = rng.randrange(1 << 32)
        o.u32(test_gvhits.RAND_SEED, seed)
        p.probe_mr_seed(1, seed)
        kind = rng.choice((0x12, 0x12, 0xe, 0x1a))
        attack_type = rng.choice((0, 1, 2, 5))
        rng_arg = f32(rng.uniform(0, 400))
        pt = o.alloc(12)
        o.write(pt, struct.pack('<3f', *point))
        flags = o.read(master + 0x78, 1)[0]
        streak = flags & 1
        handle_args = None
        if handle:
            hit = 1 if rng.random() < 0.7 or streak else 0
            if hit == 0 or not target:  # (a hit with no target is at a point: the original copies the null point)
                target, use_point = 0, True
                if not any(point):
                    point = (f32(rng.uniform(0, 300)), f32(rng.uniform(0, 300)), 0.0)
                    o.write(pt, struct.pack('<3f', *point))
            nm = rng.choice((0, 1, 4, 10, 20, -2))
            nh = rng.choice((0, 1, 3, max(nm, 0), 25))
            nh = min(nh, max(0, int(255 / max(damage, 0.001))))
            nm = min(nm, max(nm if nm < 0 else 0, int(255 / max(damage, 0.001)))) if nm > 0 else nm
            na = rng.choice((0, 0, 1, 3, -1))
            if na > 0 and (not target or not self.draw_ams(rng, target, True)):
                na = 0
            loc = rng.choice((-1, 0, 1, 2, 3, 4))  # (-2: the Assert, the original stops there: the bounds test's)
            if target and o.r32(target + 4) == 2:
                loc = rng.randrange(0, 5)
            angle = f32(rng.choice((0.0, 0.5, -1.0, 3.0, rng.uniform(-180, 180))))
            handle_args = (widx, hit, angle, nm, nh, na, loc)
        self.fire_on, self.kind_next, self.made, self.made_types = True, kind, 0, []
        self.hlog = []
        self.fatals_logged()
        self.rounds['handle' if handle else 'fire'] = self.rounds.get('handle' if handle else 'fire', 0) + 1
        net_force = None if rng.random() < 0.5 else True
        port_words = (U64 * 12)()
        out = {}

        def both():
            if handle:
                ans = s32(self.call(HANDLE, ecx=m, args=(widx, target, pt if use_point else 0, handle_args[1],
                                                         bits(handle_args[2]), u32(handle_args[3]), u32(handle_args[4]),
                                                         u32(handle_args[5]), u32(handle_args[6]))) & 0xffffffff)
                words = (U64 * 12)(widx, *[bits(x) for x in point], int(use_point), handle_args[1], bits(handle_args[2]),
                                   u32(handle_args[3]), u32(handle_args[4]), u32(handle_args[5]), u32(handle_args[6]))
                c = p.probe_gf_handle(self.ports[m], self.ports[target] if target else None, kind, words)
            else:
                ans = s32(self.call(FIRE, ecx=m, args=(target, bits(rng_arg), widx, u32(attack_type), u32(aim),
                                                       pt if use_point else 0)) & 0xffffffff)
                words = (U64 * 12)(bits(rng_arg), widx, u32(attack_type), *[bits(x) for x in point], u32(aim), int(use_point))
                c = p.probe_gf_fire(self.ports[m], self.ports[target] if target else None, kind, words)
            return ans, c
        try:
            if not handle:
                if rng.random() < 0.6:
                    ans, c = self.with_roster(rng, both, [m] + ([target] if target else []))
                else:
                    self.sent = ((0, []), (0, []))
                    ans, c = both()
            else:
                ans, c = self.with_net(rng, both, net_force)
        except UcError as e:
            raise Fail(f'{what}: the original stopped ({e}) at {o.uc.reg_read(UC_X86_REG_EIP):#x}; vehicle {m:#x}, target {target:#x}')
        finally:
            self.fire_on = False
            self.fatals_ended()
        self.check(f'{what}: the answer ({"handleWeaponFire" if handle else "fireWeapon"} weapon {widx}, form {form}, '
                   f'aim {aim}, target {target:#x}, handle args {handle_args}, point {use_point}, net {self.network})', ans, c)
        buf = (U64 * 64)()
        n = p.probe_gf_types(buf, 64)
        self.check(f'{what}: the types createObject was asked for', self.made_types, list(buf[:n]))
        ports = ctypes.c_void_p()
        listed = p.probe_gf_listed(ctypes.byref(ports))
        orig_listed, first = self.made_list()
        self.check(f'{what}: the weapon list', (orig_listed, first), (listed, self.made if listed else 0))
        made = p.probe_gf_made()
        self.check(f'{what}: an object made', bool(self.made), bool(made))
        self.counts[f'answer {ans}'] = self.counts.get(f'answer {ans}', 0) + 1
        if self.made:
            self.compare_fx_gv(f'{what} ({"handle" if handle else "fire"}, form {form}, a {fx_names[kind]}, target {target:#x}, point {point if use_point else None}, aim {aim}, answer {ans})', kind, made)
            key = f'{"handled" if handle else "fired"} form {form}, a {fx_names[kind]}'
            self.counts[key] = self.counts.get(key, 0) + 1
        self.check(f'{what}: the chunks sent', *self.sent) if self.sent != ((0, []), (0, [])) else None
        # Put the world back.
        if self.made and kind == 0xe:
            self.call(WATCHER_SET, ecx=self.made + 0x94, args=(0,))
            self.call(WATCHER_SET, ecx=self.made + 0x9c, args=(0,))
        p.probe_gf_clear()
        o.u32(self.nodes['weapons'] + 0xc, 0)
        o.u32(self.nodes['weapons'] + 0x10, 0)
        for mm in set(clan_list + inner_list):
            o.u32(mm + 0x10, 0)
            p.probe_gf_unlink(self.ports[mm])
        for name in ('clan', 'inner'):
            o.u32(self.nodes[name] + 0xc, 0)
            o.u32(self.nodes[name] + 0x10, 0)
        if grouped:
            p.probe_gf_group(self.ports[m], -1, None)
            o.u32(m + 0x188, old_group)
        if target:
            self.mover_set(target, [(4, struct.pack('<i', cls_before))])
        self.check(f'{what}: the random seed', o.r32(test_gvhits.RAND_SEED), p.probe_mr_seed(0, 0))
        self.compare_everything(what)

    def compare_fx_gv(self, what, kind, got):
        o, p = self.o, self.probe
        img, ptrs = ctypes.create_string_buffer(0x140), (U64 * 18)()
        p.probe_sh_get(got, img, ptrs)
        im = img.raw
        lay = LAYOUT[kind]
        orig = bytes(o.read(self.made, SIZES[kind]))
        w = lambda blob, off: struct.unpack_from('<I', blob, off)[0]
        who = lambda ptr: self.p2o.get(ptr, ptr) if ptr else 0
        self.check(f'{what}: made fx class', kind, w(orig, 4))
        self.check(f'{what}: fx owner', (w(orig, lay['owner']), w(orig, lay['target'])), (who(ptrs[7]), who(ptrs[8])))
        if kind == 0xe:
            self.check(f'{what}: fx hot spots', (w(orig, 0x98), w(orig, 0xa0)), (w(im, 0x98), w(im, 0xa0)))
        else:
            self.check(f'{what}: fx hot spots', (w(orig, lay['hot'][0]), w(orig, lay['hot'][1])), (w(im, 0x8c), w(im, 0x94)))
        at = w(orig, lay['position'])
        self.check(f'{what}: fx has a target position', bool(at), bool(ptrs[9]))
        if at:
            self.check(f'{what}: fx target position', bytes(o.read(at, 12)).hex(), im[0x130:0x13c].hex())
        if kind == 0x12:
            n = w(orig, 0xa4)
            self.check(f'{what}: fx shots', n, w(im, 0xa4))
            shots = [(0xa8 + 0x14 * k, ptrs[13 + k]) for k in range(min(n, 5))]
        else:
            shots = [(lay['shot'], ptrs[13])]
        for off, attacker in shots:
            self.check(f'{what}: fx shot at +{off:#x}', (w(orig, off), orig[off + 4:off + 0x14].hex()),
                       (who(attacker), im[off + 4:off + 0x14].hex()))

    def step(self, rng, what):
        self.fire_step(rng, what)


fx_names = {0x12: 'bullet', 0xe: 'laser', 0x1a: 'projectile laser'}


def main():
    worlds = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    steps = int(sys.argv[2]) if len(sys.argv) > 2 else 50
    rng = random.Random(12206)
    t = GVFire()
    name = 'Achilles'
    try:
        if t.load(name) != 0:
            raise Fail(f'{name}: the map did not load')
        t.dump_stubs()
        gm = t.o.r32(GAME_MAP)
        t.gm, t.height, t.width = gm, s32(t.o.r32(gm + 4)), s32(t.o.r32(gm + 8))
        t.anywhere, _ = t.points(rng, 40)
        t.map_name = name
        t.make_move_map(rng)
        t.load_components()
        for _ in range(worlds):
            t.world(rng, steps)
        t.drop_move_map()
        t.free_components()
        for a in (FILE_NEW, FILE_CTOR, FILE_WRITE_STRING, FILE_DTOR, FILE_DELETE):
            t.o.stubs.pop(a, None)
        t.o.u32(TMAP_GLOBAL, 0)
        t.unload(name)
        t.probe.probe_mo_unhook()
        t.probe.probe_tm_unhook()
        t.probe.probe_gn_unhook()
        t.probe.probe_gh_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    missed = [n for a, n in COVER.items() if n not in t.reached_f and a not in NOT_REACHED]
    counts = ', '.join(f'{k}: {v}' for k, v in sorted(t.counts.items(), key=str))
    rounds = ', '.join(f'{k} {v}' for k, v in sorted(t.rounds.items(), key=str))
    finish(not missed, f'{"ok" if not missed else "NOT REACHED " + str(missed)}: {worlds} worlds of {steps} rounds ({rounds}; {counts}): as the original')


if __name__ == '__main__':
    main()
