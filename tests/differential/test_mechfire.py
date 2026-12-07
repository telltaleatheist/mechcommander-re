"""The BattleMechs, part 7 (docs/mechs.md "Weapon fire", MC1-132): a mech fires its weapons, against the original x86.
BattleMech::fireWeapon and handleWeaponFire, with the four they call that are the mech's own: relFacingTo,
isWeaponReady, calcAttackChance and calcHitLocation, each real on both sides. On test_mechmove.py's world (the real
map and object map, real pilots, mechs made from OBJECT2.PAK's BattleMechType packets with the disc's profiles, their
real MechActors, bodies and inventories).

    .venv/bin/python tests/differential/test_mechfire.py [rounds]   (10000 by default, about 3 minutes)

Each round draws the state of two walkers as test_mechmove.py's updateMovement rounds do (their legs, status, actor
state, torso turn), then one of: fireWeapon, handleWeaponFire, or one of the four small functions called alone.
For the two fire functions: the firer's weapon (mostly an item of its weapons: a weapon of the parts table, broken or
not, ready or not, an ammunition type its totals hold, the totals' shots), its pilot's gunnery and rank, the target
(the other walker set near it on the map, standing as its class 2 or as 3, 4, 8 or another; or none), a point on
the map, an aimed location or not (now and then aimed while moving: a sure miss), the firer's speed, the clock,
SkillTry, SkillSuccess, RankVersusChassisCombatModifier, the anti-missile systems and their stats, the scenario's sight and reveal ranges, the clan and Inner Sphere mech lists, a
weapon list holding 200 objects now and then, the mines about both walkers, a network game (the server with its
roster, a client) or none, the random seed; and the class of the object createObject makes (a bullet, a laser or a
projectile laser). Then the call on both sides, compared: the answer, the types createObject was asked for, the
object made (its owner, target, hot spots, target position and shots) and its place on the weapon list, both walkers
(their inventories, ammunition and recycle times) with their actors, orders, paths and pilots (skill points and
attackers), the chunks sent, the map's cells, the Fatal reports and the seed; the whole world every 100 rounds.

createObject is stood in for on both sides (the original's by the test, the port's through the object type hook); the
original's connects and BaseObjectWatcher::setWatcher run real. The shot's damage is left as it is (the original's
ApplyDifficultyWeapon answers its damage; the port's hook is unset).

Never asked (tests/test_mechfire_bounds.cpp): a streak's network miss (the original's Assert); an aimed shot or a
point-less shot at no target (the original reads through 0); a rank and class past the modifier table, a source past
the hit section table; a weapon whose FX number is 6 or past the table's 32; a shot past 255 points or more than 15
missiles (the chunk's and the shot's own Asserts); a firer, target or point off the map (the line of fire reads the
words before the map's cells on the original; a fire round with its firer off the map is idle). The run fails unless
every block of the six functions is reached but the streak miss's.
"""
import ctypes
import math
import os
import re
import random
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP, UC_X86_REG_ESP  # noqa: E402

import netchunks  # noqa: E402
from fastfiles import s32  # noqa: E402
from original import finish  # noqa: E402
from terrain import TER_MARK_RADIUS, Fail, bits, f32  # noqa: E402
from test_effects import F, I32, P, U64  # noqa: E402
from test_effects import FRAME_LENGTH  # noqa: E402
from test_elementals import (DIFFICULTY, ENEMY_SKILLS, FIRE_MODIFIERS, MAX_STATIONARY, PLAYER_SKILLS,  # noqa: E402
                             WEAPON_RANGE, u32)
from test_elemfire import ANTI_STATS, CLAN_ANTI, SCENARIO_TIME  # noqa: E402
from test_elemshoot import (APPLY_DIFFICULTY_WEAPON, CLAN_LIST, CREATE_OBJECT, INNER_LIST, LAYOUT, MASTER_LIST,  # noqa: E402
                            NAMES, SCENARIO, SIZES, WATCHER_SET, WEAPON_LIST)
from test_marines import RAND_SEED  # noqa: E402
from test_mechmove import ACTOR_FIELDS, HIT_LOCATION, MechMove  # noqa: E402
from test_mechs import MECH, PACKET_KIND, PROFILES  # noqa: E402
from test_teams import FATAL  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402

FIRE, HANDLE = 0x0067ff00, 0x00681970
SMALL = {0: (0x0067e2b0, 'relFacingTo'), 1: (0x0067e380, 'isWeaponReady'), 2: (0x0067e3d0, 'calcAttackChance'),
         3: (0x0067e450, 'calcHitLocation')}
SKILL_TRY, SKILL_SUCCESS, RANK_TABLE = 0x007dfe64, 0x007dfeb0, 0x00790c64
ROSTER_COUNT = 0x2c
PILOT_RANK, PILOT_GUNNERY = 0x20, 0x24
TYPES = (2, 2, 2, 2, 2, 3, 4, 8)
OTHERS = (1, 5, 0x10, 0x15, 0x1c, 0x1c, 0x1d, 0x1d, 0x1d)
STANDING = (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 20)  # (gestures whose body state is 1 to 6)
SIGNATURES = {
    'probe_bf_call': ([P, I32, P, ctypes.POINTER(U64), ctypes.POINTER(U64)], I32),
    'probe_bf_globals': ([ctypes.POINTER(F)] * 3, None), 'probe_bf_drone_time': ([P, F], F),
    'probe_bf_weapons': ([I32], None), 'probe_bf_missiles': ([I32, I32], I32),
    'probe_bm_actor': ([P, I32, ctypes.POINTER(I32)], I32), 'probe_sh_cell_of': ([F, F, F], I32),
    'probe_ef_world': ([F, F], None), 'probe_ef_lists': ([I32, ctypes.POINTER(P), I32, ctypes.POINTER(P)], None),
    'probe_ef_unlink': ([P], None), 'probe_em_anti': ([ctypes.POINTER(I32), I32, F], None),
    'probe_el_item': ([P, I32, ctypes.c_char_p], None), 'probe_el_set_item': ([P, I32, ctypes.c_char_p], None),
    'probe_el_set_ammo_word': ([P, I32, I32], None), 'probe_ter_mark': ([I32, F, F, F, F, F, I32], None),
    'probe_gf_fire': ([P, P, I32, ctypes.POINTER(U64)], I32), 'probe_gf_handle': ([P, P, I32, ctypes.POINTER(U64)], I32),
    'probe_gf_made': ([], P), 'probe_gf_types': ([ctypes.POINTER(U64), I32], I32), 'probe_gf_clear': ([], None),
    'probe_gf_listed': ([ctypes.POINTER(P)], I32), 'probe_sh_get': ([P, P, ctypes.POINTER(U64)], None),
    'probe_bm_roster': ([I32], None), 'probe_bm_net_hooks': ([], None), 'probe_bm_net_unhook': ([], None),
    'probe_nc_player': ([I32], None), 'probe_nc_server': ([I32], None),
    'probe_nc_words': ([ctypes.POINTER(ctypes.c_uint32), I32], I32),
}
# The original's basic blocks (a jump's target and the instruction after a conditional one; relFacingTo's switch
# cases from its table at 0x67e33c).
BLOCKS = {
    'relFacingTo': (0x67e2d5, 0x67e2e4, 0x67e2ec, 0x67e2f4, 0x67e2fc, 0x67e302, 0x67e30a, 0x67e317, 0x67e322, 0x67e32f,
                    0x67e335),
    'isWeaponReady': (0x67e3a0, 0x67e3a6, 0x67e3b6, 0x67e3bc),
    'calcAttackChance': (0x67e3e3, 0x67e3f1, 0x67e3fb, 0x67e418, 0x67e43b),
    'calcHitLocation': (0x67e46c, 0x67e48e, 0x67e4a6, 0x67e4b3, 0x67e4c0, 0x67e4c6, 0x67e4d3, 0x67e4e0, 0x67e4e9,
                        0x67e4f6, 0x67e503, 0x67e50a, 0x67e50c, 0x67e511, 0x67e517, 0x67e527, 0x67e52e, 0x67e53e,
                        0x67e545, 0x67e55c, 0x67e568, 0x67e570),
    'fireWeapon': (
        0x67ff1a, 0x67ff23, 0x67ff2c, 0x67ff35, 0x67ff45, 0x67ff58, 0x67ff6b, 0x67ff7d, 0x67ff8b, 0x67ff96, 0x67ff9c,
        0x67ffb7, 0x67ffc5, 0x67ffd3, 0x67ffe1, 0x67fff0, 0x67fffe, 0x680022, 0x68002d, 0x680053, 0x680061, 0x680072,
        0x68008b, 0x680095, 0x680099, 0x6800a7, 0x6800d8, 0x6800dc, 0x6800e0, 0x6800e4, 0x6800f3, 0x680101, 0x680108,
        0x68012e, 0x68013c, 0x68014e, 0x68015c, 0x680167, 0x680189, 0x6801e8, 0x6801fd, 0x680212, 0x68021e, 0x68022a,
        0x680230, 0x68026b, 0x680272, 0x68027d, 0x680287, 0x68029c, 0x6802b1, 0x6802bd, 0x6802d1, 0x6802d4, 0x6802e2,
        0x6802ea, 0x6802ef, 0x6802f4, 0x6802f9, 0x68031b, 0x680334, 0x68033d, 0x68034a, 0x680376, 0x68038f, 0x680394,
        0x6803b0, 0x6803b7, 0x6803c1, 0x6803c4, 0x6803d5, 0x6803eb, 0x6803f3, 0x680439, 0x68043d, 0x680443, 0x680455,
        0x68045b, 0x680472, 0x680479, 0x6804f6, 0x6804fd, 0x6804ff, 0x68051e, 0x68052c, 0x68056f, 0x680577, 0x68057c,
        0x680581, 0x680586, 0x6805b5, 0x6805ba, 0x6805da, 0x6805e3, 0x6805ff, 0x680617, 0x68063e, 0x6806d7, 0x6806e6,
        0x680700, 0x680729, 0x680734, 0x680784, 0x680794, 0x6807f0, 0x6807fb, 0x680800, 0x68080b, 0x68084b, 0x68086e,
        0x680873, 0x6808a8, 0x6808cc, 0x6808f5, 0x680919, 0x68091e, 0x680929, 0x680966, 0x680994, 0x6809a1, 0x6809cb,
        0x6809f5, 0x6809f9, 0x6809ff, 0x680a13, 0x680a1a, 0x680a7b, 0x680a89, 0x680acc, 0x680ad4, 0x680ad9, 0x680ade,
        0x680ae3, 0x680b0c, 0x680b11, 0x680b2f, 0x680b36, 0x680b52, 0x680b6a, 0x680b8f, 0x680c1d, 0x680c2c, 0x680c46,
        0x680c93, 0x680c9e, 0x680ceb, 0x680cfb, 0x680d64, 0x680d8b, 0x680d91, 0x680da8, 0x680db0, 0x680dbb, 0x680dfe,
        0x680e1e, 0x680e23, 0x680e58, 0x680e7c, 0x680ea2, 0x680ec6, 0x680ece, 0x680ed9, 0x680f19, 0x680f35, 0x680f42,
        0x680f5a, 0x680f70, 0x680f83, 0x680f8b, 0x680f91, 0x680f99, 0x680fac, 0x680fb7, 0x680fc0, 0x680fcd, 0x680ffe,
        0x681020, 0x68102a, 0x68102d, 0x681034, 0x681039, 0x681041, 0x68109f, 0x6810a6, 0x6810a8, 0x6810be, 0x6810c6,
        0x6810cc, 0x68113d, 0x68114a, 0x68114d, 0x681174, 0x681182, 0x681233, 0x681242, 0x68125d, 0x6812a7, 0x6812f7,
        0x681307, 0x68135e, 0x681374, 0x681393, 0x68139e, 0x6813e1, 0x6813fa, 0x681400, 0x68141f, 0x68143c, 0x681453,
        0x68145e, 0x68148e, 0x681496, 0x68149c, 0x68151a, 0x681527, 0x68152a, 0x681551, 0x68155f, 0x681640, 0x68164f,
        0x681670, 0x6816ba, 0x68170a, 0x68171a, 0x681776, 0x681795, 0x6817a0, 0x6817ef, 0x681808, 0x68180e, 0x68182a,
        0x681844, 0x681857, 0x68185f, 0x681865, 0x68186f, 0x68187a, 0x681882, 0x681884, 0x681888, 0x681893, 0x681896,
        0x68189e, 0x6818c9, 0x6818cd, 0x6818d2, 0x6818d4, 0x6818d8, 0x6818e3, 0x6818e6, 0x6818ea, 0x681915, 0x681917,
        0x681939, 0x681943, 0x68194c, 0x681957),
    'handleWeaponFire': (
        0x6819d0, 0x6819d9, 0x6819ec, 0x681a10, 0x681a17, 0x681a29, 0x681a5b, 0x681a65, 0x681a69, 0x681a6e, 0x681a71,
        0x681a75, 0x681a78, 0x681a80, 0x681aa2, 0x681aad, 0x681afa, 0x681b0a, 0x681b62, 0x681b8a, 0x681b90, 0x681ba5,
        0x681bfc, 0x681c03, 0x681c05, 0x681c22, 0x681c27, 0x681c32, 0x681c5c, 0x681c7f, 0x681c84, 0x681cb9, 0x681cdd,
        0x681d06, 0x681d2a, 0x681d2f, 0x681d3a, 0x681d64, 0x681d67, 0x681d80, 0x681d8a, 0x681d8d, 0x681da5, 0x681dbb,
        0x681dca, 0x681ddd, 0x681de8, 0x681df3, 0x681e45, 0x681e49, 0x681e4e, 0x681e51, 0x681e55, 0x681e58, 0x681e60,
        0x681e86, 0x681e91, 0x681ede, 0x681eee, 0x681f41, 0x681f57, 0x681f7e, 0x681f84, 0x681f9b, 0x681fa3, 0x681fae,
        0x681ff1, 0x682011, 0x682016, 0x68204b, 0x68206f, 0x682095, 0x6820b9, 0x6820c1, 0x6820cc, 0x682109, 0x682111,
        0x682120, 0x68215c, 0x682187, 0x682190, 0x68219d, 0x6821c7, 0x6821d2, 0x6821e2, 0x6821e6, 0x6821eb, 0x6821ee,
        0x6821f2, 0x6821f5, 0x6821fd, 0x682220, 0x68222b, 0x68227b, 0x68228b, 0x6822f8, 0x682361, 0x682368, 0x68236a,
        0x682384, 0x68238f, 0x6823b9, 0x6823d8, 0x6823e5, 0x682400, 0x68241b, 0x682468, 0x68246c, 0x682471, 0x682474,
        0x682478, 0x68247b, 0x682483, 0x6824a9, 0x6824b4, 0x682501, 0x682511, 0x682569, 0x68258a, 0x682595, 0x6825d5,
        0x6825ee, 0x6825f4, 0x682610, 0x68262a, 0x68263d, 0x682645, 0x68264b, 0x682652, 0x68265a, 0x68265f, 0x682664,
        0x682669, 0x68268f, 0x682697, 0x682699, 0x68269d, 0x6826a8, 0x6826ab, 0x6826b3, 0x6826de, 0x6826e2, 0x6826e7,
        0x6826e9, 0x6826ed, 0x6826f8, 0x6826fb, 0x6826ff, 0x68272a, 0x68272c, 0x68274e, 0x682758, 0x682761),
}
# Blocks the rounds don't reach, each with why.
NOT_REACHED = {
    0x68215c: "handleWeaponFire's streak miss: the original's Assert(0) (the bounds test)",
}
COVER = {a: f'{name} {a:#x}' for name, blocks in BLOCKS.items() for a in blocks if a not in NOT_REACHED}


class MechFire(MechMove):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o = self.o
        self.fire_on, self.kind_next, self.made, self.made_types = False, 0, 0, []
        self.fire_reached = {}

        def reach(uc, address, size, name):
            self.fire_reached[name] = self.fire_reached.get(name, 0) + 1
        for address, name in COVER.items():
            o.uc.hook_add(UC_HOOK_CODE, reach, name, begin=address, end=address)

    def make_fx(self, o):
        number = o.arg(0) & 0xffffffff
        self.made_types.append(number)
        if number == 0xffffffff or self.kind_next == 0:
            return 0
        self.made = o.alloc(SIZES[self.kind_next])
        o.write(self.made, bytes(SIZES[self.kind_next]))
        o.u32(self.made + 4, self.kind_next)
        return self.made

    # The world.
    def fire_world(self, rng):
        """The movement's stand-ins taken off (calcHitLocation real on both sides), the lists, the scenario, the
        whole map seen by both sides about each walker, the network's MultiPlayer and createObject's stand-in."""
        o, p = self.o, self.probe
        p.probe_bm_jump_unhook()
        o.stubs.pop(HIT_LOCATION, None)
        for a in self.walkers:
            if o.r32(a + 0x10):
                raise Fail(f'walker {a:#x} on a list (test bug)')
        self.nodes = {}
        for name, at in (('weapons', WEAPON_LIST), ('clan', CLAN_LIST), ('inner', INNER_LIST)):
            self.nodes[name] = o.alloc(0x18)
            o.write(self.nodes[name], bytes(0x18))
            o.u32(at, self.nodes[name])
        self.scenario_block = o.alloc(0x300)
        o.write(self.scenario_block, bytes(0x300))
        o.u32(SCENARIO, self.scenario_block)
        o.write(APPLY_DIFFICULTY_WEAPON, b'\xd9\x44\x24\x04\xc3')  # (fld [esp+4]; ret: the port's hook is unset)
        p.probe_ef_world(0.0, 0.0)
        for a in self.walkers:
            x, y, z = self.position(a)
            for who in (1, 2):
                self.call(TER_MARK_RADIUS, ecx=self.land, args=(self.vec(x, y, z), self.vec(0, 0, 0), bits(360.0),
                                                                bits(3000.0), who))
                p.probe_ter_mark(1, x, y, z, 360.0, 3000.0, who)
        self.mplayer = o.alloc(netchunks.MPLAYER_SIZE)
        o.write(self.mplayer, bytes(netchunks.MPLAYER_SIZE))
        p.probe_bm_net_hooks()
        self.fillers = o.alloc(0x14 * 200)
        o.write(self.fillers, bytes(0x14 * 200))
        for k in range(200):
            o.u32(self.fillers + 0x14 * k + 0x10, self.fillers + 0x14 * (k + 1) if k < 199 else 0)
        self.rank_table = struct.unpack('<20f', bytes(o.read(RANK_TABLE, 80)))
        o.stub_function(CREATE_OBJECT, self.make_fx, 0, when=lambda orig: self.fire_on)
        self.compare_all('the fire world made')

    def items(self, a):
        o = self.o
        inv, (other, weapons, ammos) = o.r32(a + 0x114), self.item_counts(a)
        return [(i, bytes(o.read(inv + 0x1c * i, 0x1c))) for i in range(other + weapons + ammos)], other, weapons

    def set_item(self, a, i, change):
        o = self.o
        buf = ctypes.create_string_buffer(0x1c)
        self.probe.probe_el_item(self.o2p[a], i, buf)
        item = bytearray(buf.raw[:0x18])
        change(item)
        o.write(o.r32(a + 0x114) + 0x1c * i, bytes(item))
        self.probe.probe_el_set_item(self.o2p[a], i, bytes(item))

    def draw_globals(self, rng):
        o, p = self.o, self.probe
        tries = [f32(rng.choice((0.0, 1.0, 2.5, rng.uniform(0, 10)))) for _ in range(4)]
        wins = [f32(rng.choice((0.0, 1.0, 5.0, rng.uniform(0, 20)))) for _ in range(4)]
        rank = list(self.rank_table) if rng.random() < 0.5 else [f32(rng.uniform(-30, 30)) for _ in range(20)]
        o.write(SKILL_TRY, struct.pack('<4f', *tries))
        o.write(SKILL_SUCCESS, struct.pack('<4f', *wins))
        o.write(RANK_TABLE, struct.pack('<20f', *rank))
        p.probe_bf_globals((F * 4)(*tries), (F * 4)(*wins), (F * 20)(*rank))
        diff = rng.choice((0, 1, 2))
        skills = [rng.randrange(0, 150) for _ in range(4)]
        ranges = [f32(rng.uniform(0, 300)) for _ in range(3)]
        ranges[1] = f32(ranges[0] + rng.uniform(0, 400))
        stationary = f32(rng.choice((0.0, 1.0, 5.0, rng.uniform(0, 20))))
        mods = [f32(rng.uniform(-100, 100)) for _ in range(30)]
        length = struct.unpack('<f', o.read(FRAME_LENGTH, 4))[0]
        o.u32(DIFFICULTY, diff)
        o.write(PLAYER_SKILLS, struct.pack('<2i', *skills[:2]))
        o.write(ENEMY_SKILLS, struct.pack('<2i', *skills[2:]))
        o.write(WEAPON_RANGE, struct.pack('<3f', *ranges))
        o.write(MAX_STATIONARY, struct.pack('<f', stationary))
        o.write(FIRE_MODIFIERS, struct.pack('<30f', *mods))
        p.probe_el_fire_world(diff, (I32 * 4)(*skills), (F * 3)(*ranges), stationary, (F * 30)(*mods), length)

    def draw_pilot(self, rng, a):
        """Its pilot's gunnery and rank (a rank and the mech's class inside the modifier table: past it the original
        reads the table after it)."""
        pilot = self.pilot_of[a]
        self.pilot_write(pilot, PILOT_GUNNERY, bytes([rng.choice((rng.randrange(0, 20), rng.randrange(60, 127), 100,
                                                                   127)) & 0xff]))
        cls = struct.unpack('<b', self.o.read(a + 0x8a0, 1))[0]
        ranks = [r for r in range(4) if 0 <= r * 5 + cls < 20]
        if ranks:
            self.pilot_write(pilot, PILOT_RANK, bytes([rng.choice(ranks)]))

    def draw_ams(self, rng, target):
        o = self.o
        titems, _, _ = self.items(target)
        ttypes = s32(o.r32(target + 0x120) << 24) >> 24
        usable = [i for i, it in titems if 0 <= struct.unpack_from('<h', it, 0xe)[0] < ttypes]
        if usable and rng.random() < 0.6:
            self.write_fields(target, [(0x150, bytes([rng.randrange(0, 5)] + [rng.choice(usable) for _ in range(4)]))])
            return True
        self.write_fields(target, [(0x150, bytes(5))])
        return False

    def stand(self, rng, a):
        """Now and then a walker up and working (status 0, a gesture whose body state fires): most of the draw's
        are down, jumping or shut down."""
        o, p = self.o, self.probe
        if rng.random() < 0.3:
            return
        self.write_fields(a, [(0x30, bytes(4))])
        app = o.r32(a + 0x1c4)
        w = [s32(o.r32(app + off)) for off in ACTOR_FIELDS]
        w[0] = rng.choice(STANDING)
        o.u32(app + ACTOR_FIELDS[0], w[0])
        p.probe_bm_actor(self.o2p[a], 1, (I32 * 9)(*w))

    def mine_at(self, rng, x, y, z):
        """The tile at a point given a mine of either kind (word 1's 0x1800 and 0x6000 pairs), one gone off, or none."""
        k = self.probe.probe_sh_cell_of(x, y, z)
        if k < 0:
            return
        w0, w1 = self.cell(k)
        bits = rng.choice((0x1000, 0x4000, 0x4000, 0x0800 | 0x4000, 0x1800 | 0x4000, 0x1000 | 0x2000, 0x1800, 0x6000, 0))
        self.set_cell(k, w0, (w1 & ~0x7800) | bits)

    def body_count(self, a):
        return struct.unpack('<b', self.o.read(a + 0xfc, 1))[0]

    def on_map(self, x, y, z):
        return self.probe.probe_sh_cell_of(x, y, z) >= 0

    def place_near(self, rng, a, b, master):
        """b about a, on the map (off it, the line of fire reads past the map's cells on the original)."""
        x, y, z = self.position(a)
        reach = struct.unpack('<4f', bytes(self.o.read(master + 0x68, 16)))
        at = (x, y, z)
        for _ in range(10):
            d = rng.choice((rng.uniform(0, 30), rng.uniform(reach[0], max(reach[3], reach[0] + 1)),
                            rng.uniform(0, max(reach[3], 1)), rng.uniform(0, 400)))
            angle = rng.uniform(0, 6.283)
            spot = (f32(x + d * math.cos(angle)), f32(y + d * math.sin(angle)), f32(z))
            if self.on_map(*spot):
                at = spot
                break
        self.write_fields(b, [(0x18, struct.pack('<3f', *at))])

    def set_lists(self, rng):
        o, p = self.o, self.probe
        members = list(self.walkers)
        self.clan_list = rng.sample(members, rng.randrange(0, min(4, len(members)) + 1))
        self.inner_list = rng.sample(members, rng.randrange(0, min(4, len(members)) + 1))
        for lst, at in ((self.clan_list, self.nodes['clan']), (self.inner_list, self.nodes['inner'])):
            for k, m in enumerate(lst):
                o.u32(m + 0x10, lst[k + 1] if k + 1 < len(lst) else 0)
            o.u32(at + 0xc, lst[0] if lst else 0)
            o.u32(at + 0x10, lst[-1] if lst else 0)
        p.probe_ef_lists(len(self.clan_list), (P * 4)(*[self.o2p[m] for m in self.clan_list]), len(self.inner_list),
                         (P * 4)(*[self.o2p[m] for m in self.inner_list]))

    def clear_lists(self):
        o, p = self.o, self.probe
        for m in set(self.clan_list + self.inner_list):
            o.u32(m + 0x10, 0)
            p.probe_ef_unlink(self.o2p[m])
        for name in ('clan', 'inner'):
            o.u32(self.nodes[name] + 0xc, 0)
            o.u32(self.nodes[name] + 0x10, 0)

    def net_on(self, rng, units, net):
        """A network game (net 1 the server, 2 a client) whose roster holds `units`, or none (0)."""
        o, p = self.o, self.probe
        self.roster_saved = {}
        if not net:
            self.set_network(0)
            p.probe_nc_player(0)
            p.probe_nc_server(0)
            return
        slots = [rng.choice(self.walkers + [0, 0]) for _ in range(24)]
        order = rng.sample(range(24), len(units))
        for u, k in zip(units, order):
            slots[k] = u
            self.roster_saved[u] = o.read(u + 0x1dc, 4)
            self.write_fields(u, [(0x1dc, struct.pack('<i', k))])
        o.write(self.mplayer, bytes(netchunks.MPLAYER_SIZE))
        self.set_network(1, int(net == 1), slots)
        n = max(max(order) + 1, rng.choice((3, 24, rng.randrange(25))))
        o.u32(self.mplayer + ROSTER_COUNT, n)
        p.probe_bm_roster(n)
        p.probe_nc_player(1)
        p.probe_nc_server(int(net == 1))

    def net_off(self):
        o, p = self.o, self.probe
        sent = (netchunks.original_words(o, self.mplayer), netchunks.port_words(p)) if self.network[0] else None
        self.set_network(0)
        p.probe_nc_player(0)
        p.probe_nc_server(0)
        for u, v in self.roster_saved.items():
            self.write_fields(u, [(0x1dc, bytes(v))])
        return sent

    def compare_fx(self, what, kind, made, target):
        o, p = self.o, self.probe
        img, ptrs = ctypes.create_string_buffer(0x140), (U64 * 18)()
        p.probe_sh_get(made, img, ptrs)
        im = img.raw
        lay = LAYOUT[kind]
        orig = bytes(o.read(self.made, SIZES[kind]))
        w = lambda blob, off: struct.unpack_from('<I', blob, off)[0]
        who = lambda ptr: self.p2o.get(ptr, ptr) if ptr else 0
        self.check(f'{what}: made fx class', kind, w(orig, 4))
        self.check(f'{what}: fx owner', (w(orig, lay['owner']), w(orig, lay['target'])), (who(ptrs[7]), who(ptrs[8])))
        hot = (w(orig, 0x98), w(orig, 0xa0)) if kind == 0xe else (w(orig, lay['hot'][0]), w(orig, lay['hot'][1]))
        port_hot = (w(im, 0x98), w(im, 0xa0)) if kind == 0xe else (w(im, 0x8c), w(im, 0x94))
        location = s32(w(orig, (0xa8 if kind == 0x12 else lay['shot']) + 0xc))
        if target and o.r32(target + 4) == 2 and location >= self.body_count(target):
            # (a rear torso hit, 8 to 10, on a mech's 8 body locations: the original reads the target's hot spot past
            # its body block; the port's is 0, FIX (A))
            hot = (hot[0], 0)
            self.count('a hot spot past the body')
        self.check(f'{what}: fx hot spots', hot, port_hot)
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

    def made_list(self):
        o = self.o
        n, at = 0, o.r32(self.nodes['weapons'] + 0xc)
        first = at
        while at and n < 8:
            n, at = n + 1, o.r32(at + 0x10)
        return n, first

    # The rounds.
    def fire_round(self, rng, r, handle):
        o, p = self.o, self.probe
        a = rng.choice(self.walkers)
        b = rng.choice([m for m in self.walkers if m != a])
        name = 'handleWeaponFire' if handle else 'fireWeapon'
        what = f'round {r}: {name}, mech {a:#x}'
        self.draw(rng, b, 26)
        self.draw(rng, a, 26)
        self.stand(rng, a)
        self.stand(rng, b)
        self.set_network(0)
        items, other, weapons = self.items(a)
        if not items or not weapons:
            self.count('idle: no weapons')
            return
        widx = other + rng.randrange(weapons) if rng.random() < 0.92 or handle else rng.randrange(len(items))
        clock = struct.unpack('<f', o.read(SCENARIO_TIME, 4))[0]
        types = s32(o.r32(a + 0x120) << 24) >> 24
        totals = o.r32(a + 0x11c)
        pool = [i for f in (6, 7, 8, 9) for i in self.by_form.get(f, [])]
        energy = [i for i in pool if o.read(o.r32(MASTER_LIST) + 0x84 * i + 0x64, 1)[0] == 0]
        pool = pool if totals and types > 0 else energy
        missiles = [i for i in pool if i in self.by_form.get(9, [])]
        drone_hit = not handle and rng.random() < 0.03  # (the server's missiles at a camera drone: buildCameraDroneTarget)
        sure_miss = not handle and not drone_hit and rng.random() < 0.06  # (aimed while moving: chance 0)

        def change(item):
            if rng.random() < 0.75:
                item[0] = rng.choice(missiles if missiles and (drone_hit or rng.random() < 0.15) else
                                     pool + (self.ams[:2] if rng.random() < 0.1 else []))
            if types > 0:
                struct.pack_into('<h', item, 0xe, rng.randrange(types))
            struct.pack_into('<i', item, 4, rng.choice((0,) * 9 + (1,)))
            struct.pack_into('<f', item, 0x10, rng.choice((clock, clock - 1.0, 0.0, clock - 5.0, clock + 1.0)))
        self.set_item(a, widx, change)
        items, other, weapons = self.items(a)
        if totals and types > 0 and rng.random() < 0.6:
            j = struct.unpack_from('<h', items[widx][1], 0xe)[0]
            if 0 <= j < types:
                v = rng.choice((9999, 400, 1000, 1, 0))
                o.u32(totals + 0xc * j + 4, u32(v))
                p.probe_el_set_ammo_word(self.o2p[a], 3 * j + 1, v)
        master_id = items[widx][1][0]
        master = o.r32(MASTER_LIST) + 0x84 * master_id
        fxn = o.read(master + 0x7c, 1)[0]
        form = s32(o.r32(master + 8))
        no_missiles = None
        if form == 9 and rng.random() < 0.15:  # (a missile weapon of none: none of the parts table's)
            no_missiles = (master_id, s32(o.r32(master + 0x60)), p.probe_bf_missiles(master_id, 0))
            o.u32(master + 0x60, 0)
        damage = struct.unpack('<f', o.read(master + 0x58, 4))[0]
        nmiss = s32(o.r32(master + 0x60))
        streak = o.read(master + 0x78, 1)[0] & 1
        if fxn == 6 or fxn >= 32:
            return self.count('idle: no FX number')
        if not 0 <= damage * max(nmiss, 1) <= 255:
            return self.count('idle: damage past 255')
        if form == 9 and nmiss > 15:
            return self.count('idle: more than 15 missiles')
        if o.read(master + 0x64, 1)[0]:
            ammo_type = struct.unpack_from('<h', items[widx][1], 0xe)[0]
            if not totals or not 0 <= ammo_type < types:
                return self.count('idle: an ammunition weapon with no totals')
        self.draw_globals(rng)
        self.draw_pilot(rng, a)
        stats = [rng.choice((0, 1, 2, 3)), rng.randrange(1, 3), rng.choice((0, 1, 2)), rng.randrange(1, 3)]
        clan = rng.choice([master_id, 255, 0])
        o.write(ANTI_STATS, struct.pack('<4i', *stats))
        o.u32(CLAN_ANTI, clan)
        p.probe_em_anti((I32 * 4)(*stats), clan, clock)
        sight, reveal = rng.choice((0.0, 100.0, 500.0, 5000.0)), rng.choice((0.0, 30.0, 300.0))
        o.write(self.scenario_block + 0x278, struct.pack('<2f', sight, reveal))
        p.probe_ef_world(sight, reveal)
        if not handle and not self.on_map(*self.position(a)):
            return self.count('idle: the shooter off the map')
        # The target: the other walker near it, standing as a class, or none.
        net = 1 if drone_hit else rng.choice((0, 0, 1, 1, 2)) if not handle else rng.choice((0, 0, 1, 2))
        target = b if drone_hit or sure_miss or rng.random() < 0.7 else 0
        cls_before, drone = 0, None
        aim = 0 if sure_miss else -1 if rng.random() < 0.7 else 0
        if target:
            self.place_near(rng, a, target, master)
            cls_before = o.r32(target + 4)
            cls = 0x1c if drone_hit else rng.choice(TYPES * 3 + OTHERS + ((0x1c,) * 4 if net == 1 else ()))
            if cls == 0x1c:
                t = f32(clock + (-5.0 if drone_hit else rng.choice((-5.0, -2.0, -1.0, 0.0, 1.0, 3.0))))
                drone = (bytes(o.read(target + 0xbc, 4)), p.probe_bf_drone_time(self.o2p[target], t))
                o.write(target + 0xbc, struct.pack('<f', t))
            self.write_fields(target, [(4, struct.pack('<i', cls))])
            self.draw_ams(rng, target)
            if aim != -1:
                aim = rng.randrange(0, max(1, self.body_count(target)))
        else:
            aim = -1
        point = (0.0, 0.0, 0.0)
        use_point = (not target and rng.random() < 0.85) or rng.random() < 0.25
        if use_point:
            x, y, z = self.position(a)
            point = (x, y, z)
            for _ in range(10):
                d = rng.choice((rng.uniform(0, 30), rng.uniform(0, 200)) +
                               ((rng.uniform(400, 3000),) if net == 2 else ()))
                angle = rng.uniform(0, 6.283)
                spot = (f32(x + d * math.cos(angle)), f32(y + d * math.sin(angle)), f32(z))
                if self.on_map(*spot):
                    point = spot
                    break
        vel = struct.pack('<3f', 1.0, 0.0, 0.0) if sure_miss else \
            rng.choice((bytes(12), bytes(12), struct.pack('<3f', 1.0, 0.0, 0.0), struct.pack('<3f', 0.0, -2.5, 0.5)))
        self.write_fields(a, [(0x94, vel), (0x8e4, struct.pack('<2f', f32(rng.uniform(-60, 60)), f32(rng.uniform(-60, 60))))])
        if rng.random() < 0.7:
            self.draw_mines(rng, a)
            if target:
                self.draw_mines(rng, target)
        self.set_lists(rng)
        listed = rng.choice((0,) * 12 + (1, 3, 199, 200))
        if listed:
            for k in range(listed):
                o.u32(self.fillers + 0x14 * k + 0x10, self.fillers + 0x14 * (k + 1) if k + 1 < listed else 0)
            o.u32(self.nodes['weapons'] + 0xc, self.fillers)
            o.u32(self.nodes['weapons'] + 0x10, self.fillers + 0x14 * (listed - 1))
            p.probe_bf_weapons(listed)
        kind = rng.choice((0x12, 0x12, 0xe, 0x1a, 0, 0))
        attack_type = rng.choice((0, 1, 2, 3, 3, 5))
        rng_arg = f32(rng.uniform(0, 400))
        pt = o.alloc(12)
        o.write(pt, struct.pack('<3f', *point))
        args = None
        if handle:
            hit = 1 if rng.random() < 0.7 or streak else 0
            if hit == 0 or not target:  # (a miss is at a point with no target; a hit at no target is at a point)
                target, use_point = 0, True
                if not any(point):
                    x, y, z = self.position(a)
                    point = (f32(x + rng.uniform(-30, 30)), f32(y + rng.uniform(-30, 30)), f32(z))
                    o.write(pt, struct.pack('<3f', *point))
            nm = rng.choice((0, 1, 4, 10, 15, -2))
            nh = rng.choice((0, 1, 3, max(nm, 0), 15))
            nh = min(nh, max(0, int(255 / max(damage, 0.001))))
            nm = min(nm, max(0, int(255 / max(damage, 0.001)))) if nm > 0 else nm
            na = rng.choice((0, 0, 1, 3, -1)) if target else rng.choice((0, -1))  # (at no target: read through 0)
            loc = rng.choice((-1, 0, 1, 2, 3, 4))
            if target and o.r32(target + 4) == 2:
                loc = rng.randrange(0, max(1, self.body_count(target)))
            angle = f32(rng.choice((0.0, 0.5, -1.0, 3.0, rng.uniform(-180, 180))))
            args = (widx, hit, angle, nm, nh, na, loc)
        spots = ([point] if use_point else []) + ([self.position(target)] if target else [])
        for at in spots:
            if rng.random() < 0.6:
                self.mine_at(rng, *at)
        self.net_on(rng, [a] + ([target] if target else []), net)
        seed = rng.randrange(1 << 32)
        o.u32(RAND_SEED, seed)
        p.probe_mr_seed(1, seed)
        self.fire_on, self.kind_next, self.made, self.made_types = True, kind, 0, []
        self.fatals_logged()
        try:
            if handle:
                ans = s32(self.call(HANDLE, ecx=a, args=(widx, target, pt if use_point else 0, args[1], bits(args[2]),
                                                         u32(args[3]), u32(args[4]), u32(args[5]), u32(args[6])))
                          & 0xffffffff)
                words = (U64 * 12)(widx, *[bits(x) for x in point], int(use_point), args[1], bits(args[2]),
                                   u32(args[3]), u32(args[4]), u32(args[5]), u32(args[6]))
                c = p.probe_gf_handle(self.o2p[a], self.o2p[target] if target else None, kind, words)
            else:
                ans = s32(self.call(FIRE, ecx=a, args=(target, bits(rng_arg), widx, u32(attack_type), u32(aim),
                                                       pt if use_point else 0)) & 0xffffffff)
                words = (U64 * 12)(bits(rng_arg), widx, u32(attack_type), *[bits(x) for x in point], u32(aim),
                                   int(use_point))
                c = p.probe_gf_fire(self.o2p[a], self.o2p[target] if target else None, kind, words)
        except UcError as e:
            raise Fail(f'{what}: the original stopped ({e}) at {o.uc.reg_read(UC_X86_REG_EIP):#x}; target {target:#x}')
        finally:
            self.fire_on = False
            self.fatals_ended()
        if os.environ.get('MF_TRACE'):
            text, k = ctypes.create_string_buffer(512), 0
            p.probe_ar_fatal_report.argtypes, p.probe_ar_fatal_report.restype = [I32, ctypes.c_char_p, I32], I32
            while p.probe_ar_fatal_report(k, text, 512) >= 0:
                print('port report', text.value[:120], flush=True)
                k += 1
        sent = self.net_off()
        self.check(f'{what}: the answer (weapon {widx}, form {form}, aim {aim}, target {target:#x}, args {args}, '
                   f'point {use_point}, net {net})', ans, c)
        buf = (U64 * 64)()
        n = p.probe_gf_types(buf, 64)
        self.check(f'{what}: the types createObject was asked for', self.made_types, list(buf[:n]))
        made = p.probe_gf_made()
        self.check(f'{what}: an object made', bool(self.made), bool(made))
        first = ctypes.c_void_p()
        count = p.probe_gf_listed(ctypes.byref(first))
        if listed:  # (the object made last on the list, after the test's)
            tail = o.r32(self.nodes['weapons'] + 0x10)
            self.check(f'{what}: the weapon list of {listed}', (tail == self.made) if self.made else tail == self.fillers + 0x14 * (listed - 1),
                       count == listed + (1 if made else 0))
        else:
            self.check(f'{what}: the weapon list', self.made_list(), (count, self.made if count else 0))
        if sent is not None:
            self.check(f'{what}: the chunks sent', *sent)
            self.count(f'{name}: chunks sent {sent[0][0]} ({("none", "server", "client")[net]})')
        self.count(f'{name} answers {ans}')
        if self.made:
            self.compare_fx(f'{what} (form {form}, a {NAMES[kind]})', kind, made, target)
            self.count(f'{name}: form {form}, a {NAMES[kind]} made')
        elif kind == 0 and self.made_types:
            self.count(f'{name}: none made')
        # Put the world back.
        if self.made and kind == 0xe:
            self.call(WATCHER_SET, ecx=self.made + 0x94, args=(0,))
            self.call(WATCHER_SET, ecx=self.made + 0x9c, args=(0,))
        p.probe_gf_clear()
        o.u32(self.nodes['weapons'] + 0xc, 0)
        o.u32(self.nodes['weapons'] + 0x10, 0)
        self.clear_lists()
        if b != a and o.r32(b + 4) != cls_before and cls_before:
            self.write_fields(b, [(4, struct.pack('<i', cls_before))])
        if no_missiles is not None:
            o.u32(master + 0x60, u32(no_missiles[1]))
            p.probe_bf_missiles(no_missiles[0], no_missiles[2])
        if drone is not None:
            o.write(b + 0xbc, drone[0])
            p.probe_bf_drone_time(self.o2p[b], drone[1])
        self.compare_state(a, what)
        self.compare_state(b, f'{what}: the other walker')
        self.compare_pilots(what)
        self.compare_cells(what)
        self.compare_fatals(what)

    def small_round(self, rng, r):
        o, p = self.o, self.probe
        a = rng.choice(self.walkers)
        b = rng.choice([m for m in self.walkers if m != a])
        fn = rng.choice((0, 0, 0, 1, 2, 2, 3, 3, 3))
        address, name = SMALL[fn]
        what = f'round {r}: {name}, mech {a:#x}'
        self.draw(rng, b, 26)
        self.draw(rng, a, 26)
        self.set_network(0)
        self.write_fields(a, [(0x8e0, struct.pack('<3f', *[f32(rng.uniform(-180, 180)) for _ in range(3)]))])
        items, other, weapons = self.items(a)
        out = (U64 * 8)()
        other_obj = 0
        if fn == 0:
            x, y, z = self.position(a)
            d, angle = rng.uniform(0, 300), rng.uniform(0, 6.283)
            goal = (f32(x + d * math.cos(angle)), f32(y + d * math.sin(angle)), f32(z))
            if rng.random() < 0.05:
                goal = (x, y, z)
            elif rng.random() < 0.04:  # (unordered: no normalizing, the angle's sign kept; 0x685fba, 0x686019)
                goal = (float('nan'), rng.choice((y, float('nan'))), z)
            loc = rng.choice((-1, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12))
            args = (*[bits(v) for v in goal], u32(loc))
            words = (U64 * 8)(*args)
        elif fn == 1:
            if not items:
                return self.count('idle: no items')
            clock = struct.unpack('<f', o.read(SCENARIO_TIME, 4))[0]
            widx = rng.randrange(len(items))

            def change(item):
                struct.pack_into('<i', item, 4, rng.choice((0, 0, 1)))
                struct.pack_into('<f', item, 0x10, rng.choice((clock, clock + 1.0, clock - 1.0, 0.0, float('nan'),
                                                               f32(rng.uniform(0, 400)))))
            self.set_item(a, widx, change)
            args = (widx,)
            words = (U64 * 8)(widx)
        elif fn == 2:
            self.draw_pilot(rng, a)
            self.draw_globals(rng)
            other_obj = b
            self.place_near(rng, a, b, o.r32(MASTER_LIST) + 0x84 * (items[other][1][0] if weapons else 0))
            widx = other + rng.randrange(weapons) if weapons and rng.random() < 0.85 else \
                rng.randrange(max(1, len(items) + 2))
            aim = rng.choice((-1, -1, -1, 0, 1, 2, 3, 5)) if rng.random() < 0.9 else -1
            mods = f32(rng.choice((0.0, 0.0, 10.0, -20.0, rng.uniform(-50, 50))))
            use_point = rng.random() < 0.2
            x, y, z = self.position(b)
            point = (f32(x + 3.0), f32(y - 2.0), f32(z))
            pt = o.alloc(12)
            o.write(pt, struct.pack('<3f', *point))
            rc = o.alloc(4)
            o.u32(rc, u32(-77))
            args = (b, u32(aim), bits(f32(rng.uniform(0, 400))), widx, bits(mods), rc, pt if use_point else 0)
            words = (U64 * 8)(u32(aim), widx, bits(mods), *[bits(v) for v in point], int(use_point))
        else:
            other_obj = b if rng.random() < 0.85 else 0
            source = rng.choice((0, 1, 2, 3, 3, 3, 4))
            args = (other_obj, rng.randrange(8), source, rng.choice((0, 1, 2, 5)))
            words = (U64 * 8)(args[1], source, args[3])
        seed = rng.randrange(1 << 32)
        o.u32(RAND_SEED, seed)
        p.probe_mr_seed(1, seed)
        self.fatals_logged()
        try:
            ans = self.call(address, ecx=a, args=args) & 0xffffffff
            st0 = o.st0() if fn in (0, 2) else None
            c = p.probe_bf_call(self.o2p[a], fn, self.o2p[other_obj] if other_obj else None, words, out)
        finally:
            self.fatals_ended()
        if fn == 0:
            x, y = f32(float(st0)), struct.unpack('<f', struct.pack('<I', out[0] & 0xffffffff))[0]
            if not (x == y or (x != x and y != y) or abs(x - y) <= 1e-5 * max(1.0, abs(x))):
                raise Fail(f'{what}: location {args[3]}: original {x!r}, port {y!r}')
            self.count(f'relFacingTo{" within tolerance" if x != y and x == x else ""}')
        elif fn == 2:
            x = float(st0)
            y = struct.unpack('<d', struct.pack('<2I', out[0] & 0xffffffff, out[1] & 0xffffffff))[0]
            if not (x == y or abs(x - y) <= 1e-9 * max(1.0, abs(x))):
                raise Fail(f'{what}: original {x!r}, port {y!r} (weapon {args[3]}, aim {s32(args[1])})')
            self.check(f'{what}: the range class', s32(o.r32(args[5])), s32(out[2] & 0xffffffff))
            self.count(f'calcAttackChance{" -1000" if x == -1000.0 else ""}')
        else:
            self.check(f'{what}: the answer', s32(ans), c)
            self.count(f'{name} answers {c}')
        self.check(f'{what}: the random seed', o.r32(RAND_SEED), p.probe_mr_seed(0, 0))
        self.compare_state(a, what)
        self.compare_fatals(what)

    def compare_fatals(self, what, first=False):
        """The Fatal and Assert reports since the last call, each by its code (objtypes.py's compares the last one's
        code only: a shot can report two different ones)."""
        p = self.probe
        p.probe_ar_fatal_report.argtypes, p.probe_ar_fatal_report.restype = [I32, ctypes.c_char_p, I32], I32
        text, port = ctypes.create_string_buffer(512), []
        while p.probe_ar_fatal_report(len(port), text, 512) >= 0:
            m = re.search(r'([0-9A-F]{8})', text.value.decode('latin-1'))
            port.append(int(m.group(1), 16) if m else -1)
        p.probe_ar_fatals(text)
        orig, self.orig_fatals = [f & 0xffffffff for f in self.orig_fatals], []
        if orig != port:
            raise Fail(f'{what}: Fatal reports: original {[hex(f) for f in orig]}, port {[hex(f) for f in port]}')
        if orig:
            self.count(f'reports {[hex(f) for f in orig]}')

    def fatals_logged(self):
        """Fatal counted, not ended: both sides go on past one."""
        self.fatal_stub = self.o.stubs[FATAL]
        def fatal(o):
            self.orig_fatals.append(o.arg(0))
            if os.environ.get('MF_TRACE'):
                esp = o.uc.reg_read(UC_X86_REG_ESP)
                print('fatal', hex(o.arg(0)), o.read(o.arg(1), 80).split(b'\0')[0], 'from', hex(o.r32(esp)), flush=True)
        self.o.stubs[FATAL] = (fatal, 0)
        if os.environ.get('MF_TRACE'):
            def asserted(o):
                if o.arg(0) == 0:
                    self.orig_fatals.append(o.arg(1))
                    esp = o.uc.reg_read(UC_X86_REG_ESP)
                    print('assert', hex(o.arg(1)), o.read(o.arg(2), 80).split(b'\0')[0], 'from', hex(o.r32(esp)), flush=True)
                return 0
            self.assert_stub = self.o.stubs[0x00644250]
            self.o.stubs[0x00644250] = (asserted, 0)

    def fatals_ended(self):
        self.o.stubs[FATAL] = self.fatal_stub
        if os.environ.get('MF_TRACE'):
            self.o.stubs[0x00644250] = self.assert_stub

    def round(self, rng, r):
        roll = rng.random()
        if roll < 0.55:
            self.fire_round(rng, r, False)
        elif roll < 0.8:
            self.fire_round(rng, r, True)
        else:
            self.small_round(rng, r)
        if r % 100 == 99:
            self.compare_all(f'round {r}: the world')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 10000
    start = time.time()
    rng = random.Random(1321)
    t = MechFire(rng)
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
        o.stubs.pop(0x0068bc40, None)  # (Mover::calcOptimalRange is ported: real on both sides)
        t.fire_world(rng)
        for r in range(rounds):
            t.round(rng, r)
            done += 1
        t.set_network(0)
        p.probe_bm_net_unhook()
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
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    if os.environ.get('MF_COUNTS'):
        print(sorted(t.fire_reached.items()), flush=True)
    missed = [n for n in COVER.values() if n not in t.fire_reached]
    finish(not missed, f'{"PASS" if not missed else "FAIL: never reached " + str(missed)}: {done} of {rounds} rounds '
                       f'({fns}); {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
