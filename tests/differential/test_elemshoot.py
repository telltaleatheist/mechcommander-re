"""Elemental::fireWeapon (MC1-163, docs/elementals.md "Fired"), against the original x86. On test_elemfire.py's world
(the real map and Terrain, the sides, real pilots, the elementals made from type 653 "Hicks" with a profile).

    .venv/bin/python tests/differential/test_elemshoot.py [rounds]

Each round draws one elemental, its weapon (mostly an item of its weapons), a target (another elemental, set near it,
its class 3, 4, 8 or 2 with body locations of the test's, or none), an aimed location or not, the clock, the
difficulty, the skills, the ranges, the fire modifiers, the anti-missile systems, the pilot's gunnery, the scenario's
sight and reveal ranges, the clan and Inner Sphere mech lists (members of the elementals), a group to tell, the random
seed; and the class of the object createObject makes (a bullet, a laser or a projectile laser). Then fireWeapon on
both sides: the answer, the object made (its owner, target, hot spots, target position and shots) and its place on
the weapon list, both elementals, the pilots, the Fatal reports and the seed; the map's every 100 rounds.

createObject is stood in for on both sides (the original's by the test, the port's through the object type hook), the
original's connects, Bullet::setTargetPosition and BaseObjectWatcher::setWatcher run real. The shot's damage is left as
it is (the port's difficulty hook unset). A null target with a point or an aimed shot at a null target is not asked
(the original dereferences the null target at 0x65e992); a weapon whose FX number is 6 or past the table's 32 is not
drawn (createObject(-1); the original reads past the table). A round is also drawn with MPlayer set and its +0x2e8 clear
(a network client: the range check, 0x65e879) or none. The server isn't drawn: _WeaponShotInfo::init and the other weapon
hits still read weaponChunkHooks' network answers, so a server's shots are in quarter points on one side only.
"""
import ctypes
import math
import random
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402

import test_buildings as tb  # noqa: E402
import netchunks  # noqa: E402
import test_effects as fx  # noqa: E402
from original import finish  # noqa: E402
from terrain import TER_MARK_RADIUS, Fail, bits, f32  # noqa: E402
from test_effects import F, I32, U64  # noqa: E402
from test_elemfire import ANTI_STATS, CLAN_ANTI, ElemFire, SCENARIO_TIME  # noqa: E402
from test_elementals import (DIFFICULTY, ENEMY_SKILLS, FIRE_MODIFIERS, MAX_STATIONARY, PACKET_KIND,  # noqa: E402
                             PLAYER_SKILLS, WEAPON_RANGE, u32)
from test_terrobjs import terrobj_world  # noqa: E402
from fastfiles import s32  # noqa: E402

FIRE, CREATE_OBJECT, WATCHER_SET, APPLY_DIFFICULTY_WEAPON = 0x0065e730, 0x0068dea0, 0x00690d70, 0x0072fd00
WEAPON_LIST, CLAN_LIST, INNER_LIST, SCENARIO = 0x007e3728, 0x007e371c, 0x007e3720, 0x00809404
MASTER_LIST, FRAME_LENGTH = 0x007dd054, 0x00794730
# fireWeapon's returns of 4 and what the original's count says about them.
NO_SHOT = {0x65e7b1: 'a drone just made', 0x65e7cd: 'target destroyed', 0x65e7ea: 'no line of sight',
           0x65e841: 'no sight of the point', 0x65e887: 'out of range', 0x65e8e3: 'no line of fire',
           0x65e918: 'no line of fire to the point', 0x65e93b: 'no shots left', 0x65e970: 'aimed missile or no point'}
PATHS = {0x65eb06: 'hit, missiles', 0x65edf8: 'hit, one shot', 0x65f052: 'miss, missiles', 0x65f2eb: 'miss, one shot'}
P = ctypes.c_void_p
SIZES = {0x12: 0x124, 0xe: 0xd4, 0x1a: 0x130}
NAMES = {0x12: 'bullet', 0xe: 'laser', 0x1a: 'projectile laser'}
# Where each kind's fields are in the original's object (as probe_sh_get's image has them): its owner, target, the
# owner's and target's hot spots, the target position's pointer, the shots (count word, first), the one shot.
LAYOUT = {0x12: dict(owner=0x88, target=0x90, hot=(0x8c, 0x94), position=0x98, count=0xa4, shots=0xa8),
          0xe: dict(owner=0x94, target=0x9c, hot=(0x98, 0xa0), position=0xa4, shot=0xa8),
          0x1a: dict(owner=0x88, target=0x90, hot=(0x8c, 0x94), position=0x98, shot=0xa4)}


class ElemShoot(ElemFire):
    def __init__(self, rng):
        super().__init__(rng)
        p = self.probe
        p.probe_ef_world.argtypes, p.probe_ef_world.restype = [ctypes.c_float, ctypes.c_float], None
        p.probe_ef_lists.argtypes = [I32, ctypes.POINTER(P), I32, ctypes.POINTER(P)]
        p.probe_ef_lists.restype = None
        p.probe_ef_unlink.argtypes, p.probe_ef_unlink.restype = [P], None
        p.probe_em_place.argtypes, p.probe_em_place.restype = [P, I32, I32], None
        p.probe_ef_team.argtypes, p.probe_ef_team.restype = [P, P], None
        p.probe_ef_group.argtypes, p.probe_ef_group.restype = [P, I32], None
        p.probe_ef_body.argtypes, p.probe_ef_body.restype = [P, I32, ctypes.c_char_p], None
        p.probe_ef_fire.argtypes, p.probe_ef_fire.restype = [P, P, I32, ctypes.POINTER(U64)], I32
        p.probe_ef_made.argtypes, p.probe_ef_made.restype = [], P
        p.probe_ef_clear.argtypes, p.probe_ef_clear.restype = [], None
        p.probe_ef_listed.argtypes, p.probe_ef_listed.restype = [ctypes.POINTER(P)], I32
        p.probe_sh_get.argtypes, p.probe_sh_get.restype = [P, P, ctypes.POINTER(U64)], None
        self.fire_on = False
        self.kind_next = 0
        self.made = 0
        self.made_types = []

    def make_fx(self, o):
        number = o.arg(0) & 0xffffffff
        self.made_types.append(number)
        if number == 0xffffffff or self.kind_next == 0:
            return 0
        self.made = o.alloc(SIZES[self.kind_next])
        o.write(self.made, bytes(SIZES[self.kind_next]))
        o.u32(self.made + 4, self.kind_next)
        return self.made

    def fire_world(self, rng):
        o, p = self.o, self.probe
        for a in self.walkers:  # (each on a real team: the line of sight is its team's)
            team = rng.choice(self.teams)
            o.u32(a + 0x40, team)
            p.probe_ef_team(self.o2p[a], self.o2p[team])
        self.nodes = {}
        for name, at in (('weapons', WEAPON_LIST), ('clan', CLAN_LIST), ('inner', INNER_LIST)):
            self.nodes[name] = o.alloc(0x18)
            o.write(self.nodes[name], bytes(0x18))
            o.u32(at, self.nodes[name])
        self.scenario_block = o.alloc(0x300)
        o.write(self.scenario_block, bytes(0x300))
        o.u32(SCENARIO, self.scenario_block)
        o.write(APPLY_DIFFICULTY_WEAPON, b'\xd9\x44\x24\x04\xc3')  # (the port's difficulty hook is unset)
        p.probe_ef_world(0.0, 0.0)
        # The whole map seen by both sides (the teams' line of sight), about each elemental.
        for a in self.walkers:
            x, y, z = self.position(a)
            for who in (1, 2):
                self.call(TER_MARK_RADIUS, ecx=self.land, args=(self.vec(x, y, z), self.vec(0, 0, 0), bits(360.0),
                                                                bits(3000.0), who))
                p.probe_ter_mark(1, x, y, z, 360.0, 3000.0, who)
        for a in self.walkers:
            if o.r32(a + 0x10) or o.r32(a + 0x188):
                raise Fail(f'elemental {a:#x} listed or in a group (test bug)')
        for at, why in NO_SHOT.items():
            o.uc.hook_add(UC_HOOK_CODE, lambda uc, address, size, user: self.counts.update(
                {user: self.counts.get(user, 0) + 1}), user_data='no shot: ' + why, begin=at, end=at)
        for at, why in PATHS.items():
            o.uc.hook_add(UC_HOOK_CODE, lambda uc, address, size, user: self.counts.update(
                {user: self.counts.get(user, 0) + 1}), user_data='path: ' + why, begin=at, end=at)
        o.stub_function(CREATE_OBJECT, self.make_fx, 0, when=lambda orig: self.fire_on)

    def made_list(self):
        """The original's weapon list: how many objects, the first."""
        o = self.o
        n, at = 0, o.r32(self.nodes['weapons'] + 0xc)
        first = at
        while at and n < 8:
            n, at = n + 1, o.r32(at + 0x10)
        return n, first

    def compare_fx(self, what, kind, a, target):
        o, p = self.o, self.probe
        got = p.probe_ef_made()
        img, ptrs = ctypes.create_string_buffer(0x140), (U64 * 18)()
        p.probe_sh_get(got, img, ptrs)
        im = img.raw
        lay = LAYOUT[kind]
        orig = bytes(o.read(self.made, SIZES[kind]))
        w = lambda blob, off: struct.unpack_from('<I', blob, off)[0]
        who = lambda ptr: self.p2o.get(ptr, ptr) if ptr else 0
        self.check(f'{what}: made fx class', kind, w(orig, 4))
        self.check(f'{what}: fx owner', (w(orig, lay['owner']), w(orig, lay['target'])),
                   (who(ptrs[7]), who(ptrs[8])))
        if kind == 0xe:
            self.check(f'{what}: fx hot spots', (w(orig, 0x98), w(orig, 0xa0)), (w(im, 0x98), w(im, 0xa0)))
        else:
            self.check(f'{what}: fx hot spots', (w(orig, lay['hot'][0]), w(orig, lay['hot'][1])),
                       (w(im, 0x8c), w(im, 0x94)))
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
            self.check(f'{what}: fx shot at +{off:#x}',
                       (w(orig, off), orig[off + 4:off + 0x14].hex()),
                       (who(attacker), im[off + 4:off + 0x14].hex()))

    def round(self, rng, r):
        o, p = self.o, self.probe
        counts = self.counts
        a = rng.choice(self.walkers)
        what = f'round {r}: elemental {a:#x}'
        self.draw(rng, a)
        self.random_fields(rng, a)
        items, other, weapons = self.items(a)
        if not items:
            counts['idle: no items'] = counts.get('idle: no items', 0) + 1
            return
        widx = other + rng.randrange(weapons) if weapons and rng.random() < 0.9 else rng.randrange(len(items))
        clock = f32(rng.choice((0.0, 10.0, 200.0, rng.uniform(0, 400))))
        types = s32(o.r32(a + 0x120) << 24) >> 24
        pool = [i for f in (6, 7, 8, 9) for i in self.by_form.get(f, [])] + self.ams[:2]

        def change(item):  # (a weapon of the test's, working and ready mostly, its ammo type one the totals hold)
            if rng.random() < 0.75:
                item[0] = rng.choice(pool)
            if types > 0:
                struct.pack_into('<h', item, 0xe, rng.randrange(-1, types) if rng.random() < 0.1 else rng.randrange(types))
            struct.pack_into('<i', item, 4, rng.choice((0, 0, 0, 0, 1)))
            struct.pack_into('<f', item, 0x10, rng.choice((clock, clock - 1.0, 0.0, clock - 5.0, clock + 1.0)))
        self.set_item(a, widx, change)
        items, other, weapons = self.items(a)
        totals = o.r32(a + 0x11c)
        if totals and types > 0 and rng.random() < 0.6:
            j = struct.unpack_from('<h', items[widx][1], 0xe)[0]
            if 0 <= j < types:
                v = rng.choice((0, 3, 20, 9999, 400))
                o.u32(totals + 0xc * j + 4, u32(v))
                p.probe_el_set_ammo_word(self.o2p[a], 3 * j + 1, v)
        master_id = items[widx][1][0]
        master = o.r32(MASTER_LIST) + 0x84 * master_id
        fxn = o.read(master + 0x7c, 1)[0]
        form = o.r32(master + 8)
        if fxn == 6 or fxn >= 32:
            counts['idle: no FX number'] = counts.get('idle: no FX number', 0) + 1
            return
        o.write(SCENARIO_TIME, struct.pack('<f', clock))
        stats = [rng.choice((0, 1, 2, 3)), rng.randrange(1, 8), rng.choice((0, 1, 2)), rng.randrange(1, 8)]
        clan = rng.choice([it[1][0] for it in items] + [255, 0])
        o.write(ANTI_STATS, struct.pack('<4i', *stats))
        o.u32(CLAN_ANTI, clan)
        p.probe_em_anti((I32 * 4)(*stats), clan, clock)
        diff = rng.choice((0, 1, 2))
        skills = [rng.randrange(0, 150) for _ in range(4)]
        ranges = [f32(rng.uniform(0, 300)) for _ in range(3)]
        ranges[1] = f32(ranges[0] + rng.uniform(0, 400))
        stationary = f32(rng.choice((0.0, 1.0, 5.0, rng.uniform(0, 20))))
        mods = [f32(rng.uniform(-100, 100)) for _ in range(30)]
        length = f32(rng.choice((0.016, 0.05, 0.25)))
        o.u32(DIFFICULTY, diff)
        o.write(PLAYER_SKILLS, struct.pack('<2i', *skills[:2]))
        o.write(ENEMY_SKILLS, struct.pack('<2i', *skills[2:]))
        o.write(WEAPON_RANGE, struct.pack('<3f', *ranges))
        o.write(MAX_STATIONARY, struct.pack('<f', stationary))
        o.write(FIRE_MODIFIERS, struct.pack('<30f', *mods))
        o.write(FRAME_LENGTH, struct.pack('<f', length))
        p.probe_el_fire_world(diff, (I32 * 4)(*skills), (F * 3)(*ranges), stationary, (F * 30)(*mods), length)
        self.write_pilot_skill(a, rng.choice((rng.randrange(-5, 20), rng.randrange(60, 127), 100, 127)))
        sight, reveal = rng.choice((0.0, 100.0, 500.0, 5000.0)), rng.choice((0.0, 30.0, 300.0))
        o.write(self.scenario_block + 0x278, struct.pack('<2f', sight, reveal))
        p.probe_ef_world(sight, reveal)
        self.write_fields(a, [(0x30, struct.pack('<i', rng.choice((0, 0, 0, 0, 0, 0, 0, 1, 2, 4, 5))))])
        # The target, near the elemental.
        others = [x for x in self.walkers if x != a]
        target = rng.choice(others) if others and rng.random() < 0.92 else 0
        aim = -1 if rng.random() < 0.7 else rng.choice((0, 1, 2, 3, -2, 5))
        cls_before = 0
        body_set = False
        if target:
            x, y, z = self.position(a)
            reach = struct.unpack('<4f', bytes(o.read(master + 0x68, 16)))
            d = rng.choice((rng.uniform(0, 30), rng.uniform(reach[0], max(reach[3], reach[0] + 1)), rng.uniform(0, 400)))
            angle = rng.uniform(0, 6.283)
            self.write_fields(target, [(0x18, struct.pack('<3f', f32(x + d * math.cos(angle)),
                                                          f32(y + d * math.sin(angle)), f32(z)))])
            cls_before = o.r32(target + 4)
            titems, _, _ = self.items(target)
            ttypes = s32(o.r32(target + 0x120) << 24) >> 24
            usable = [i for i, it in titems if 0 <= struct.unpack_from('<h', it, 0xe)[0] < ttypes]
            if usable and rng.random() < 0.5:
                self.write_fields(target, [(0x150, bytes([rng.randrange(0, 5)] + [rng.choice(usable) for _ in range(4)]))])
            self.write_fields(target, [(0x30, struct.pack('<i', rng.choice((0, 0, 0, 0, 0, 0, 4, 5))))])
            cls = rng.choice((8, 8, 8, 3, 4, 2))
            if cls == 2:
                n = rng.randrange(1, 5)
                data = bytes(rng.randrange(256) for _ in range(n))
                block = o.alloc(0x14 * 8)
                o.write(block, bytes(0x14 * 8))
                for k in range(n):
                    o.write(block + 0x14 * k + 0x10, data[k:k + 1])
                self.target_body = (target, o.r32(target + 0xf8), o.read(target + 0xfc, 1)[0])
                o.u32(target + 0xf8, block)
                o.write(target + 0xfc, bytes([n]))
                p.probe_ef_body(self.o2p[target], n, data)
                body_set = True
                if aim != -1:
                    aim = rng.randrange(0, n)
            self.write_fields(target, [(4, struct.pack('<i', cls))])
        else:
            aim = -1
        vel = rng.choice((bytes(12), bytes(12), struct.pack('<3f', 1.0, 0.0, 0.0), struct.pack('<3f', 0.0, -2.5, 0.5)))
        self.write_fields(a, [(0x94, vel)])
        # The mech lists and the group.
        members = list(self.walkers)
        clan_list, inner_list = rng.sample(members, rng.randrange(0, 4)), rng.sample(members, rng.randrange(0, 4))
        for name, lst, at in (('clan', clan_list, self.nodes['clan']), ('inner', inner_list, self.nodes['inner'])):
            for k, m in enumerate(lst):
                o.u32(m + 0x10, lst[k + 1] if k + 1 < len(lst) else 0)
            o.u32(at + 0xc, lst[0] if lst else 0)
            o.u32(at + 0x10, lst[-1] if lst else 0)
        p.probe_ef_lists(len(clan_list), (P * 4)(*[self.o2p[m] for m in clan_list]), len(inner_list),
                         (P * 4)(*[self.o2p[m] for m in inner_list]))
        grouped = rng.random() < 0.3
        if grouped:
            group = rng.sample(self.walkers, rng.randrange(0, min(len(self.walkers), 6) + 1))
            block = o.alloc(0x50)
            o.write(block, bytes(0x50))
            o.u32(block + 8, len(group))
            for i, g in enumerate(group):
                o.u32(block + 0xc + 4 * i, g)
            p.probe_em_group(len(group), (P * 12)(*[self.o2p[g] for g in group]))
            p.probe_ef_group(self.o2p[a], 1)
            o.u32(a + 0x188, block)
        # Its place on the map (isRevealed's cell).
        row, col = rng.randrange(0, 160), rng.randrange(0, 160)
        place = o.alloc(0x24)
        o.write(place, bytes(0x24))
        o.write(place + 4, struct.pack('<2i', row, col))
        o.u32(a + 0x3c, place)
        p.probe_em_place(self.o2p[a], row, col)
        seed = rng.randrange(1 << 32)
        o.u32(fx.RAND_SEED, seed)
        p.probe_mr_seed(1, seed)
        kind = rng.choice((0x12, 0x12, 0xe, 0x1a))
        attack_type = rng.choice((0, 1, 2, 5))
        rng_arg = f32(rng.uniform(0, 400))
        net = rng.choice((0, 0, 2))  # no network game or a client (MPlayer set, its +0x2e8 clear: 0x65e879)
        was = o.r32(netchunks.MPLAYER)
        o.u32(netchunks.MPLAYER, self.mplayer if net else 0)
        o.u32(self.mplayer + 0x2e8, int(net == 1))
        p.probe_nc_player(int(net != 0))
        p.probe_nc_server(int(net == 1))
        self.fire_on, self.kind_next, self.made, self.made_types = True, kind, 0, []
        ans = s32(self.call(FIRE, ecx=a, args=(target, bits(rng_arg), widx, u32(attack_type), u32(aim), 0)) & 0xffffffff)
        self.fire_on = False
        words = (U64 * 12)(bits(rng_arg), widx, u32(attack_type), 0, 0, 0, u32(aim), 0)
        c = p.probe_ef_fire(self.o2p[a], self.o2p[target] if target else None, kind, words)
        buf = (U64 * 4096)()
        n, k, port_types = p.probe_el_log(buf, 4096), 0, []
        while k < n:
            if buf[k + 1] == 9:
                port_types.append(buf[k + 2] & 0xffffffff)
            k += 1 + buf[k]
        self.check(f'{what}: the types createObject was asked for', self.made_types, port_types)
        self.check(f'{what}: fireWeapon(weapon {widx}, form {form}, aim {aim}, target {target:#x}) answer', ans, c)
        made = p.probe_ef_made()
        self.check(f'{what}: an object made', bool(self.made), bool(made))
        ports = ctypes.c_void_p()
        listed = p.probe_ef_listed(ctypes.byref(ports))
        orig_listed, first = self.made_list()
        self.check(f'{what}: the weapon list', (orig_listed, first), (listed, self.made if listed else 0))
        key = f'answer {ans}'
        counts[key] = counts.get(key, 0) + 1
        counts[f'network {("none", "server", "client")[net]}'] = counts.get(f'network {("none", "server", "client")[net]}', 0) + 1
        o.u32(netchunks.MPLAYER, was)
        p.probe_nc_player(int(was != 0))
        if self.made:
            self.compare_fx(what, kind, a, target)
            key = f'fired form {form}, a {NAMES[kind]}, aim {"none" if aim == -1 else "set"}'
            counts[key] = counts.get(key, 0) + 1
        # Put the world back.
        o.u32(a + 0x3c, 0)
        p.probe_em_place(self.o2p[a], -1, 0)
        if self.made and kind == 0xe:
            self.call(WATCHER_SET, ecx=self.made + 0x94, args=(0,))
            self.call(WATCHER_SET, ecx=self.made + 0x9c, args=(0,))
        p.probe_ef_clear()
        o.u32(self.nodes['weapons'] + 0xc, 0)
        o.u32(self.nodes['weapons'] + 0x10, 0)
        for m in set(clan_list + inner_list):
            o.u32(m + 0x10, 0)
            p.probe_ef_unlink(self.o2p[m])
        o.u32(self.nodes['clan'] + 0xc, 0)
        o.u32(self.nodes['clan'] + 0x10, 0)
        o.u32(self.nodes['inner'] + 0xc, 0)
        o.u32(self.nodes['inner'] + 0x10, 0)
        if grouped:
            p.probe_ef_group(self.o2p[a], 0)
            o.u32(a + 0x188, 0)
        if body_set:
            t, body, n = self.target_body
            p.probe_ef_body(self.o2p[t], -1, None)
            o.u32(t + 0xf8, body)
            o.write(t + 0xfc, bytes([n]))
        if target:
            self.write_fields(target, [(4, struct.pack('<i', cls_before))])
        self.compare_state(a, f'{what}: fired')
        if target:
            self.compare_state(target, f'{what}: its target')
        self.check(f'{what}: the random seed', o.r32(fx.RAND_SEED), p.probe_mr_seed(0, 0))
        self.compare_pilots(what)
        self.compare_fatals(what)
        if r % 100 == 99:
            self.compare_all(f'{what}: the world')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 1500
    start = time.time()
    rng = random.Random(1163)
    t = ElemShoot(rng)
    o, p = t.o, t.probe
    counts = t.counts
    t.ident_of = {}
    done = 0
    try:
        terrobj_world(t, rng, PACKET_KIND)
        t.make_sides()
        p.probe_bd_hooks()
        t.setup_elementals()
        t.compare_all('the sides made')
        for k in tb.BUILDINGS:
            for ident in t.idents[k]:
                t.piece_world()
                t.new_building(k, f'{fx.NAMES[k]} {ident}', ident, listed=0)
        t.marine_world(rng)
        t.prepare(rng)
        t.compare_all('the walkers\' world made')
        o.stubs.pop(0x0068bc40, None)  # (Mover::calcOptimalRange is ported: real on both sides)
        t.fire_world(rng)
        for r in range(rounds):
            t.round(rng, r)
            done += 1
        p.probe_mr_unhook()
        p.probe_el_unhook()
        p.probe_bd_unhook()
        p.probe_to_unhook()
        p.probe_tr_unhook()
        p.probe_fx_unhook()
        t.pilots_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e} (after {counts})')
    except UcError as e:
        eip = o.uc.reg_read(UC_X86_REG_EIP)
        from unicorn.x86_const import UC_X86_REG_ESP  # noqa: E402
        esp = o.uc.reg_read(UC_X86_REG_ESP)
        trail = [hex(w) for w in struct.unpack('<64I', bytes(o.read(esp, 256))) if 0x600000 <= w < 0x77c000]
        finish(False, f'FAIL: the original stopped at {eip:#x} ({e}), code words on the stack {trail}, after {counts}')
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    finish(True, f'PASS: {done} of {rounds} rounds ({fns}); {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
