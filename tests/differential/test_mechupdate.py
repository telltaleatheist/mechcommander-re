"""The BattleMechs, part 5 (docs/mechs.md "Each turn", MC1-130): BattleMech::update, a mech's turn (its sight, its
control, its dynamics, its step and the network's warp, its path locks and mines, the arms it throws, its actor, its
footprints, its jump jets and smoke, and a destroyed mech's slide, explosion and burnt-out crater), against the
original x86. On test_mechmove.py's world (the real map and object map, real pilots, mechs made from OBJECT2.PAK's
BattleMechType packets with the disc's profiles and their real MechActors, the crater manager).

    .venv/bin/python tests/differential/test_mechupdate.py [rounds]

Each round draws one walker's state as test_mechmove.py's draw does for updateMovement, then what update reads
besides: its status (destroyed now and then), awake, side, selection and its time, how far it has walked since it
last looked about, the map-edge flag and its pilot's ejection, the network's status chunk (a step on the map or off
it) and WarpFactor, the burn-out's timers and flags, its orders' arm-off flags, its jump jets, its smoke (none to
four, their times), its actor's flips, held frame, paint, jump direction and arms, its frame near its gesture's
footprint frames now and then, god mode, the sight range, footPrints, onScreen's and isRevealed's answers and the
control's; then runs update 1 to 4 times on both sides and compares after each: the answer, the whole mech (pointers
by what they name, floats within a tolerance) with its actor and pilot, its orders and paths, the logs, the seed,
the Fatal reports, the craters, the movers' block list, the pieces thrown, the smoke and (when it looked about) the
seen flags.

Stood in for on both sides, logged and compared in order: the control (update answers the drawn word: the AI's
brain is the pilot's, not this), BattleMech::onScreen (0x0067afd0, MC1-131: the drawn answer), Mover::isRevealed
(0x00687d40 for the walkers: the drawn answer), Jet::update (0x00672b20, 87), InterfaceObject::RemoveMech
(0x006d05f0, 88), BattleMechType::handleDestruction (0x00675f80, 89), createObject for the arm pieces' types (90:
a Debris of the test's, its type's yaw and range drawn, real Debris code after), Smoke::update (91) and Smoke's
deleting destructor (92) on smoke of the test's. The type's explosion is -1 (no explosion made). test_mechmove.py's
stand-ins stay (the jets' made and deleted, the pilot check, the hits, the mine chunk; the sound counted).

Never asked (tests/test_mechmove_bounds.cpp): no pilot, control, dynamics, actor, orders, scenario, terrain, crater
manager, sound system, object list or map; a footprint hot spot at its type's table's count or below 0; a smoke puff's hot spot
for a gesture past the type's hot spots; a piece that is no Debris. A walker sent off the map leaves the object map
through the original's ObjectMap::removeObject on both sides and is put back.
"""
import ctypes
import math
import random
import re
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402

from fastfiles import s32  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail, MOVER_BLOCKS, f32  # noqa: E402
from test_effects import I32, P, U64  # noqa: E402
from test_elementals import u32  # noqa: E402
from test_marines import RAND_SEED  # noqa: E402
import test_effects as fx  # noqa: E402
from test_artlry import MAP_REMOVE  # noqa: E402
from test_mechmove import MAP_CELL_TO_WORLD, MechMove, OBJECT_LIST, f_of  # noqa: E402
from test_move import OBJECT_MAP, OM_ADD  # noqa: E402
from test_mechs import MECH, PACKET_KIND, PROFILES  # noqa: E402
from test_teams import FATAL  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402

F = ctypes.c_float
SIGNATURES = {
    'probe_bm_update_hooks': ([ctypes.POINTER(ctypes.c_uint32), I32], None), 'probe_bm_update_unhook': ([], None),
    'probe_bm_update_mech': ([P], None), 'probe_bm_update_world': ([ctypes.POINTER(F), ctypes.POINTER(I32)], None),
    'probe_bm_smoke_reset': ([ctypes.c_uint32], None),
    'probe_bm_smoke_get': ([ctypes.c_uint32, ctypes.POINTER(F), ctypes.POINTER(I32)], P),
    'probe_bm_debris': ([I32, ctypes.POINTER(ctypes.c_uint32), ctypes.POINTER(F), ctypes.POINTER(I32),
                         ctypes.POINTER(I32)], I32),
    'probe_bm_debris_clear': ([], None), 'probe_bm_debris_unlist': ([], None),
    'probe_bm_actor_more': ([P, I32, ctypes.POINTER(I32)], I32),
}
UPDATE = 0x0067b780
ON_SCREEN, IS_REVEALED, JET_UPDATE = 0x0067afd0, 0x00687d40, 0x00672b20
REMOVE_MECH, MECH_DESTRUCTION, CREATE_OBJECT = 0x006d05f0, 0x00675f80, 0x0068dea0
SMOKE_VT, SMOKE_UPDATE, SMOKE_DELETE = 0x0077f6c4, 0x00693e80, 0x00693710
DEBRIS_VT = 0x0077d1f8
MARK_SEEN_CALL = 0x0067b8c0
HOT_SPOT_INDEX = 0x0063cf30  # MechActor::getHotSpotIndex
SCENARIO, FOOTPRINTS, WARP, METERS_PER_VERTEX = 0x00809404, 0x007a1c44, 0x007a9e30, 0x00809f2c
ARM_A, ARM_B = 0x7f01, 0x7f02  # the arm pieces' types (probe_mechs.cpp's)
POOL = 4096
ACTOR_MORE = (0xa4, 0x160, 0x158, 0x100, 0x104, 0x108, 0x12c, 0x130, 0x18c)
SEEN_HEAPS = range(2, 6)  # terrain.py's HEAP_NAMES: the visible and seen flags
# update's basic blocks (a jump's target, the instruction after a conditional one).
BLOCKS = (
    0x67b780, 0x67b7d6, 0x67b7e4, 0x67b7e7, 0x67b7ef, 0x67b7fb, 0x67b80a, 0x67b81c, 0x67b82e, 0x67b840, 0x67b84f,
    0x67b862, 0x67b86a, 0x67b890, 0x67b895, 0x67b8b9, 0x67b8c5, 0x67b8cb, 0x67b8de, 0x67b8f1, 0x67b8fa, 0x67b90e,
    0x67b91c, 0x67b92c, 0x67b932, 0x67b946, 0x67b956, 0x67b969, 0x67b97c, 0x67b986, 0x67b992, 0x67b99d, 0x67b9ab,
    0x67b9fb, 0x67bafc, 0x67bb06, 0x67bb0d, 0x67bb7c, 0x67bb8a, 0x67bbf3, 0x67bc15, 0x67bc25, 0x67bc2e, 0x67bc34,
    0x67bc6d, 0x67bc6f, 0x67bc74, 0x67bc7f, 0x67bc8a, 0x67bc8f, 0x67bca0, 0x67bcaa, 0x67bd17, 0x67bd23, 0x67bd81,
    0x67bd89, 0x67bda0, 0x67bdba, 0x67bddd, 0x67bf29, 0x67bf41, 0x67bf61, 0x67bf70, 0x67bf80, 0x67bf8f, 0x67bfa5,
    0x67c00a, 0x67c00c, 0x67c019, 0x67c049, 0x67c086, 0x67c08b, 0x67c0ae, 0x67c1fa, 0x67c212, 0x67c232, 0x67c241,
    0x67c251, 0x67c260, 0x67c276, 0x67c2db, 0x67c2dd, 0x67c2ea, 0x67c31a, 0x67c353, 0x67c359, 0x67c36c, 0x67c377,
    0x67c391, 0x67c3b4, 0x67c500, 0x67c518, 0x67c538, 0x67c547, 0x67c557, 0x67c566, 0x67c57c, 0x67c5e1, 0x67c5e3,
    0x67c5f0, 0x67c626, 0x67c663, 0x67c668, 0x67c68b, 0x67c7c1, 0x67c7d9, 0x67c7f9, 0x67c808, 0x67c818, 0x67c827,
    0x67c83d, 0x67c8a2, 0x67c8a4, 0x67c8b1, 0x67c8e7, 0x67c920, 0x67c926, 0x67c936, 0x67c94a, 0x67c94e, 0x67c95a,
    0x67c965, 0x67c973, 0x67c99b, 0x67c9ac, 0x67c9b1, 0x67c9b5, 0x67c9b7, 0x67c9d5, 0x67c9de, 0x67c9ec, 0x67c9fa,
    0x67ca01, 0x67ca0c, 0x67ca19, 0x67ca23, 0x67ca35, 0x67ca61, 0x67ca69, 0x67ca77, 0x67ca91, 0x67ca9c, 0x67caaa,
    0x67caf6, 0x67caf8, 0x67cb3d, 0x67cb40, 0x67cb60, 0x67cb6f, 0x67cb7f, 0x67cb8e, 0x67cba4, 0x67cc1b, 0x67cc1e,
    0x67cc2b, 0x67cc36, 0x67cc44, 0x67cc93, 0x67cc9b, 0x67ccbe, 0x67ccc1, 0x67cd0c, 0x67cd1b, 0x67cd23, 0x67cd28,
    0x67cd31, 0x67cd40, 0x67cd50, 0x67cd5f, 0x67cd75, 0x67cdee, 0x67cdf7, 0x67ce00, 0x67ce09, 0x67ce0e, 0x67ce28,
    0x67ce33, 0x67ce41, 0x67ce8d, 0x67ce8f, 0x67ced4, 0x67ced7, 0x67cefd, 0x67cf0c, 0x67cf1c, 0x67cf2b, 0x67cf41,
    0x67cf73, 0x67cfa4, 0x67cffe, 0x67d001, 0x67d00e, 0x67d019, 0x67d027, 0x67d076, 0x67d07e, 0x67d0a1, 0x67d0a4,
    0x67d0f5, 0x67d104, 0x67d10c, 0x67d111, 0x67d11a, 0x67d129, 0x67d139, 0x67d148, 0x67d15e, 0x67d190, 0x67d1c1,
    0x67d21a, 0x67d21f, 0x67d224, 0x67d229, 0x67d233, 0x67d23d, 0x67d242, 0x67d24c, 0x67d251, 0x67d25e, 0x67d267,
    0x67d284, 0x67d28a, 0x67d291, 0x67d29c, 0x67d2a4, 0x67d2ac, 0x67d2b3, 0x67d2c7, 0x67d486, 0x67d4ae, 0x67d4b8,
    0x67d4cc, 0x67d4eb, 0x67d4f5, 0x67d520, 0x67d531, 0x67d53f, 0x67d57a, 0x67d5ef, 0x67d5ff, 0x67d65d)
# Blocks the rounds don't reach, each with why.
FORTY = ('a footprint turned exactly 45 or -45 degrees, its own sine and cosine: a footprint\'s angle is a multiple of '
         '40 (its facing\'s step times 40), never 45')
NEGATIVE = ('a negative footprint index on an unflipped actor: the actor\'s update flips its frame whenever its facing is '
            'below 0 (SpriteTree::setGesture), so unflipped its facing is 0 or -0 and the index 0; a gesture with no '
            'frames keeps it unflipped, not drawn by the rounds')
NOT_REACHED = {
    0x67cb60: FORTY, 0x67cb7f: FORTY, 0x67cd0c: FORTY, 0x67cd50: FORTY, 0x67cefd: FORTY, 0x67cf1c: FORTY,
    0x67d0f5: FORTY, 0x67d139: FORTY,
    0x67cf73: 'the unflipped footprint\'s second look at flips[0] (turning it by pi): the branch is taken only with it 0',
    0x67d190: 'the same, for the second footprint',
    0x67ced4: NEGATIVE, 0x67d0a1: NEGATIVE,
}
COVER = {a: f'update {a:#x}' for a in BLOCKS if a not in NOT_REACHED}


class MechUpdate(MechMove):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o = self.o
        self.idle = {}
        self.upd_reached = {}
        self.mined = False

        def hit(uc, address, size, name):
            self.upd_reached[name] = self.upd_reached.get(name, 0) + 1
        for address, name in COVER.items():
            o.uc.hook_add(UC_HOOK_CODE, hit, name, begin=address, end=address)
        self.marked = 0

        def mark(uc, address, size, data):
            self.marked += 1
        o.uc.hook_add(UC_HOOK_CODE, mark, None, begin=MARK_SEEN_CALL, end=MARK_SEEN_CALL)

    def mfloats(self):
        return super().mfloats() | {0x794, 0x7c8, 0x88c, 0x91c, 0x920, 0x924, 0x928}

    # The update's world.
    def update_world(self, rng):
        o, p = self.o, self.probe

        def log(entry):
            self.mlog.append(entry)
        self.answer = o.alloc(4)
        o.u32(self.answer, 1)
        self.screen, self.revealed = 0, 0
        o.stub_function(ON_SCREEN, lambda o: self.screen, 0)
        o.stub_function(IS_REVEALED, lambda o: self.revealed, 0, when=lambda o: o.ecx in self.idle)
        o.stub_function(JET_UPDATE, lambda o: log((87, o.ecx, 0, 0)) or 1, 0)
        o.stub_function(REMOVE_MECH, lambda o: log((88, o.arg(0), 0, 0)) or 0, 4)
        o.stub_function(MECH_DESTRUCTION, lambda o: log((89, o.arg(0), 0, 0)) or 0, 8)
        o.stub_function(SMOKE_UPDATE, lambda o: log((91, o.ecx, 0, 0)) or 1, 0)
        o.stub_function(SMOKE_DELETE, lambda o: log((92, o.ecx, 0, 0)) or o.ecx, 4)
        # The arm pieces: Debris blocks of the test's (Debris' vtable, a type with the yaw, an appearance for the paint).
        self.debris_type = o.alloc(0x50)
        o.write(self.debris_type, bytes(0x50))
        base = o.alloc(0x100 * POOL)
        o.write(base, bytes(0x100 * POOL))
        self.debris_pool = [base + 0x100 * k for k in range(POOL)]
        apps = o.alloc(0x80 * POOL)
        o.write(apps, bytes(0x80 * POOL))
        for k, d in enumerate(self.debris_pool):
            o.u32(d, DEBRIS_VT)
            o.u32(d + 0x14, self.debris_type)
            o.u32(d + 0x88, apps + 0x80 * k)
            o.u32(apps + 0x80 * k + 0x64, 0xffffffff)
        self.debris_next, self.debris_round = 0, []

        def create(o):
            log((90, o.arg(0), 0, 0))
            d = self.debris_pool[self.debris_next] if self.debris_next < POOL else 0
            self.debris_next += 1
            self.debris_round.append(d)
            return d
        o.stub_function(CREATE_OBJECT, create, 0, when=lambda o: o.arg(0) in (ARM_A, ARM_B))
        p.probe_bm_update_hooks((ctypes.c_uint32 * POOL)(*self.debris_pool), POOL)
        # ObjectMap::removeObject the original's own (a walker sent off the map leaves it on both sides).
        o.stubs.pop(MAP_REMOVE, None)
        # The mission: its sight range and god mode.
        self.scenario = o.alloc(0x300)
        o.write(self.scenario, bytes(0x300))
        o.u32(SCENARIO, self.scenario)
        # Each walker's idle control (update answers the drawn word), its type's arm pieces and no explosion.
        idle = o.code(b'\xb8\x01\x00\x00\x00\xc3')
        upd = o.code(b'\xa1' + struct.pack('<I', self.answer) + b'\xc3')
        vt = o.alloc(0x20)
        for k in range(8):
            o.u32(vt + 4 * k, upd if k == 2 else idle)
        self.ejected = {}
        for a in self.walkers:
            ctl = o.alloc(0xc)
            o.write(ctl, struct.pack('<3I', vt, a, o.r32(o.r32(a + 0x1c8) + 8)))
            o.u32(a + 0x1c8, ctl)
            self.idle[a] = ctl
            t = o.r32(a + 0x14)
            o.u32(t + 0x84, ARM_A)
            o.u32(t + 0x88, ARM_B)
            o.u32(t + 0x14, 0xffffffff)
            p.probe_bm_update_mech(self.o2p[a])
            self.ejected[a] = bytes(o.read(self.pilot_of[a] + 0x34, 4))
            self.compare_mech(a, f'walker {a:#x}: given its idle control')

    def replace(self, rng, a, what):
        """A walker that left the map put back on it (a cell's middle, on the object map), as test_mechmove.py's
        prepare places it."""
        o, p = self.o, self.probe
        cell = o.alloc(12)
        R, C = rng.randrange(12, self.height * 3 - 12), rng.randrange(12, self.width * 3 - 12)
        self.call(MAP_CELL_TO_WORLD, args=(R, C, cell))
        self.write_fields(a, [(0x18, bytes(o.read(cell, 12)))])
        self.call(OM_ADD, ecx=o.r32(OBJECT_MAP), args=(a,))
        p.probe_mv_objmap(1, self.o2p[a], 0, 0)
        img, ptrs = ctypes.create_string_buffer(0x8a0), (U64 * 64)()
        p.probe_mo_get(self.o2p[a], img, ptrs)
        rec = o.r32(a + 0x3c)
        if not rec or not ptrs[fx.POINTERS[0x3c]]:
            raise Fail(f'{what}: no place on the object map again (test bug)')
        self.pair(rec, ptrs[fx.POINTERS[0x3c]])
        self.compare_mech(a, f'{what}: put back on the map')
        self.count('put back on the map')

    def port_image(self, addr):
        # (the idle control is the test's: the original's block stands for it)
        img, extra = super().port_image(addr)
        if addr in self.idle:
            img = bytearray(img)
            struct.pack_into('<I', img, 0x1c8, self.idle[addr])
            img = bytes(img)
        return img, extra

    def part_blocks(self):
        idle = set(self.idle.values())
        return [b for b in super().part_blocks() if b not in idle]

    def new_smoke(self):
        """A smoke of the test's on both sides (Smoke's vtable, its owner's place and speed made), never reused."""
        o = self.o
        s = o.alloc(0xc0)
        o.write(s, bytes(0xc0))
        o.u32(s, SMOKE_VT)
        for off in (0x9c, 0xa0):
            v = o.alloc(12)
            o.write(v, bytes(12))
            o.u32(s + off, v)
        self.probe.probe_bm_smoke_reset(s)
        return s

    # The state.
    def draw_update(self, rng, a):
        o, p = self.o, self.probe
        r = rng.random
        self.draw(rng, a, 40)  # (crashAvoidanceSystem's short frames)
        if r() < 0.3 or not self.mined:
            self.draw_mines(rng, a)
            self.mined = True
        ch = []
        # (a walker near the map's edge is warped back to the middle: live, its control letting it on, the map's
        # edge not checked; one off the map goes to ObjectMap::removeObject, the original's test_artlry.py's stand-in)
        rec = o.r32(a + 0x3c)
        row, col = (s32(o.r32(rec + 4)), s32(o.r32(rec + 8))) if rec else (-1, -1)
        back = not (4 <= row < self.height - 4 and 4 <= col < self.width - 4)
        status = 0 if back else rng.choice((0, 0, 0, 0, 0, 1, 2, 2, 2, 4, 5))
        ch.append((0x30, struct.pack('<i', status)))
        if r() < 0.15:  # (its frame turned a hair below 0: a facing of -0, the actor unflipped)
            ang = -1e-5
            ch += [(0xa0, struct.pack('<2f', f32(math.cos(ang)), f32(math.sin(ang)))),
                   (0xac, struct.pack('<2f', f32(-math.sin(ang)), f32(math.cos(ang))))]
        flags = o.read(a + 0x5c, 1)[0]
        ch.append((0x5c, bytes([(flags & ~1) | (0 if r() < 0.1 and not back else 1)])))
        ch.append((0x34, struct.pack('<i', rng.choice((1, 1, -1, 0)))))
        ch.append((0x28, struct.pack('<i', rng.choice((0, 1)))))
        clock = struct.unpack('<f', o.read(0x007f09c4, 4))[0]
        ch.append((0x88c, struct.pack('<f', f32(rng.choice((0.0, 0.0, clock - 1.0, clock + 2.0, clock))))))
        mpv = struct.unpack('<f', o.read(METERS_PER_VERTEX, 4))[0]
        ch.append((0x7c8, struct.pack('<f', f32(rng.choice((0.0, mpv, mpv - 0.5, 1000.0, rng.uniform(0, 2 * mpv)))))))
        ch.append((0x79c, struct.pack('<i', 1 if r() < 0.15 and not back else 0)))
        # the network's status chunk: a step on the map (now and then off it: the Fatal)
        off = not back and r() < 0.05
        ch.append((0x20c, struct.pack('<i', 1 if off or back or r() < 0.2 else 0)))
        ch.append((0x204, struct.pack('<i', 0 if off or back else rng.choice((0, 0, 1)))))
        if off:  # (only for the Fatal, with no warp and no network game: elsewhere it puts the mech off the map)
            step = (rng.randrange(self.height, 240), rng.randrange(self.width - 2), rng.randrange(3), rng.randrange(3))
        elif back:
            step = (self.height // 2, self.width // 2, 1, 1)
            self.count('warped back from the edge')
        else:
            step = (rng.randrange(4, self.height - 4), rng.randrange(4, self.width - 4), rng.randrange(3),
                    rng.randrange(3))
        ch.append((0x210, struct.pack('<4i', *step)))
        # the burn-out
        ch.append((0x794, struct.pack('<f', f32(rng.choice((1.0, 0.5, 0.41, 0.2, 0.0, -0.5, 3.0))))))
        ch.append((0x798, struct.pack('<i', rng.choice((0, 0, 1)))))
        ch.append((0x8ec, struct.pack('<i', rng.choice((0, 0, 1)))))
        ch.append((0x8f0, struct.pack('<i', rng.choice((0, 0, 0, 1)))))
        ch.append((0x8d8, struct.pack('<2i', rng.choice((0, 1)), rng.choice((0, 1)))))
        # its jets and smoke
        jets = rng.choice(((0, 0), (0, 0), (0, 0), (1, 1), (1, 0), (0, 1)))
        ch.append((0x92c, struct.pack('<2I', *[self.fake_jet() if j else 0 for j in jets])))
        smoke = [self.new_smoke() if r() < 0.25 else 0 for _ in range(4)]
        ch.append((0x8fc, struct.pack('<4I', *smoke)))
        ch.append((0x90c, struct.pack('<4I', *[rng.choice((0, 1, 2, 5, 9)) for _ in range(4)])))
        ch.append((0x91c, struct.pack('<4f', *[f32(rng.choice((0.01, 0.5, 5.0, -1.0, 0.0))) for _ in range(4)])))
        self.write_fields(a, ch)
        if off or back:
            self.set_network(0)
        # the pilot ejected now and then
        self.pilot_write(self.pilot_of[a], 0x34, struct.pack('<i', 2) if r() < 0.1 else self.ejected[a])
        # its order a ram now and then (curTacOrder.attackKind, +0xa48: update reads it and does nothing)
        self.pilot_write(self.pilot_of[a], 0xa48, struct.pack('<i', 2 if r() < 0.3 else 0))
        # the orders' arm-off flags
        orders = o.r32(o.r32(a + 0x1c8) + 8)
        img = bytearray(o.read(orders + 4, 0x24))
        struct.pack_into('<2i', img, 0x10, 1 if r() < 0.08 else 0, 1 if r() < 0.08 else 0)
        o.write(orders + 4, bytes(img))
        p.probe_bm_orders(self.o2p[a], 1, bytes(img))
        # the actor's other words, and now and then its frame near a footprint's
        app = o.r32(a + 0x1c4)
        w = [rng.choice((0, 0, 1)), rng.choice((0, 0, 1)), rng.choice((-1, 0, 3, 7)),
             bits_of(f32(rng.uniform(-1, 1))), bits_of(f32(rng.uniform(-1, 1))), bits_of(f32(rng.uniform(-1, 1))),
             rng.choice((0, 0, 1)), rng.choice((0, 0, 1)), rng.choice((0, 0, 0, 1))]
        for at, v in zip(ACTOR_MORE, w):
            o.u32(app + at, u32(v))
        p.probe_bm_actor_more(self.o2p[a], 1, (I32 * 9)(*w))
        self.hot_spot_gesture(rng, a, app)
        if r() < 0.5:
            self.footprint_frame(rng, a, app)
        # the world
        warp = 1.0e9 if off else 0.0 if back else rng.choice((0.0, 5.0, 50.0, 1000.0))
        sight, warp = f32(rng.choice((0.0, 50.0, 200.0))), f32(warp)
        # (an arm's angle of exactly 45 or -45, its own sine and cosine: yaw 45 or -45 for the right arm, 225 or 135
        # for the left, and no spread)
        yaw = f32(rng.choice((0.0, 15.0, -30.0, 45.0, -45.0, 225.0, 135.0)))
        spread = f32(0.0 if r() < 0.5 else rng.choice((10.0, 40.0)))
        answer = 1 if back else rng.choice((1, 1, 1, 1, 1, 1, 0, 2))
        self.screen = rng.choice((0, 1, 1))
        self.revealed = rng.choice((0, 1, 1))
        god, prints = int(r() < 0.1), rng.choice((1, 1, 1, 0))
        o.u32(self.answer, answer)
        o.write(self.scenario + 0x278, struct.pack('<f', sight))
        o.write(self.scenario + 0x289, bytes([god]))
        o.write(FOOTPRINTS, bytes([prints]))
        o.write(WARP, struct.pack('<f', warp))
        o.write(self.debris_type + 0x30, struct.pack('<2f', yaw, spread))
        p.probe_bm_update_world((F * 4)(sight, warp, yaw, spread),
                                (I32 * 5)(answer, self.screen, self.revealed, god, prints))
        seed = rng.randrange(1 << 32)
        o.u32(RAND_SEED, seed)
        p.probe_mr_seed(1, seed)
        self.drawn_status = status

    def hot_spot_gesture(self, rng, a, app):
        """A gesture whose hot spots its type has (one past them: getPositionFromHS reads through the table's zero
        slack, tests/test_mechmove_bounds.cpp's)."""
        o, p = self.o, self.probe
        count = s32(o.r32(o.r32(a + 0x14) + 0x60))
        gesture = s32(o.r32(app + 0xcc))
        if s32(self.call(HOT_SPOT_INDEX, ecx=app, args=(u32(gesture),))) < count:
            return
        w = (I32 * 9)()
        p.probe_bm_actor(self.o2p[a], 0, w)
        w[0] = rng.choice((0, 1, 2, 3, 4, 7, 8, 11))
        o.u32(app + 0xcc, w[0])
        p.probe_bm_actor(self.o2p[a], 1, w)
        self.count('gesture past the hot spots redrawn')

    def footprint_frame(self, rng, a, app):
        """The actor's frame within 2 of its gesture's footprint frames (frameB, frameA in its hot spot entry)."""
        o, p = self.o, self.probe
        gesture = s32(o.r32(app + 0xcc))
        t = o.r32(a + 0x14)
        table, count = o.r32(t + 0x5c), s32(o.r32(t + 0x60))
        spot = s32(self.call(HOT_SPOT_INDEX, ecx=app, args=(u32(gesture),)))
        if not table or not 0 <= spot < count:
            return
        frame_a, frame_b = s32(o.r32(table + 0x20 * spot)), s32(o.r32(table + 0x20 * spot + 0x10))
        f = max(0, rng.choice((frame_a, frame_b)) + rng.randrange(-3, 4))  # (a frame below 0: getPositionFromHS reads before its table)
        o.u32(app + 0x50, u32(f))
        w = (I32 * 9)()
        p.probe_bm_actor(self.o2p[a], 0, w)
        w[8] = f
        p.probe_bm_actor(self.o2p[a], 1, w)
        self.count('frame near a footprint')

    # The compare.
    def compare_update(self, a, what):
        o, p = self.o, self.probe
        self.compare_state(a, what)
        w = (I32 * 9)()
        p.probe_bm_actor_more(self.o2p[a], 0, w)
        app = o.r32(a + 0x1c4)
        self.check(f'{what}: its actor\'s other words', [s32(o.r32(app + off)) for off in ACTOR_MORE], list(w))
        self.check(f'{what}: the movers\' block list', o.read(MOVER_BLOCKS, 0x510).hex(),
                   ctypes.string_at(p.probe_ter_lists(1), 0x510).hex())
        self.compare_craters(what)
        self.compare_fatals(what)
        # the smoke still there
        for k in range(4):
            s = o.r32(a + 0x8fc + 4 * k)
            if not s:
                continue
            fl, ints = (F * 6)(), (I32 * 2)()
            owner = p.probe_bm_smoke_get(s, fl, ints)
            if ints[0] == -1:
                raise Fail(f'{what}: smoke {k} ({s:#x}) gone from the port')
            got = struct.unpack('<3f', o.read(o.r32(s + 0x9c), 12)) + struct.unpack('<3f', o.read(o.r32(s + 0xa0), 12))
            close(f'{what}: smoke {k}\'s place and speed', got, tuple(fl))
            self.check(f'{what}: smoke {k}\'s owner, hot spot and depth',
                       (o.r32(s + 0x94), s32(o.r32(s + 0x98)), s32(o.r32(s + 0xb0))),
                       (self.p2o.get(owner or 0, owner or 0), ints[0], ints[1]))
        # the pieces thrown
        listed = self.first_list()
        for k, d in enumerate(self.debris_round):
            twin, fl, paint, on = ctypes.c_uint32(), (F * 15)(), I32(), I32()
            if not p.probe_bm_debris(k, ctypes.byref(twin), fl, ctypes.byref(paint), ctypes.byref(on)):
                raise Fail(f'{what}: piece {k} not made by the port')
            self.check(f'{what}: piece {k}', hex(d), hex(twin.value))
            got = struct.unpack('<3f', o.read(d + 0x18, 12)) + struct.unpack('<3f', o.read(d + 0xa0, 12)) + \
                struct.unpack('<9f', o.read(d + 0xac, 0x24))
            close(f'{what}: piece {k}\'s place, speed and frame', got, tuple(fl))
            self.check(f'{what}: piece {k}\'s paint and list', (s32(o.r32(o.r32(d + 0x88) + 0x64)), int(d in listed)),
                       (paint.value, on.value))
            self.count('arm thrown')
        if p.probe_bm_debris(len(self.debris_round), ctypes.byref(ctypes.c_uint32()), (F * 15)(),
                             ctypes.byref(I32()), ctypes.byref(I32())):
            raise Fail(f'{what}: the port made a piece more')

    def first_list(self):
        o = self.o
        node = o.r32(o.r32(OBJECT_LIST))
        out, obj = set(), o.r32(node + 0xc)
        while obj and len(out) < 100000:
            out.add(obj)
            obj = o.r32(obj + 0x10)
        return out

    def unlist_debris(self):
        o, made = self.o, set(self.debris_round)
        if made:
            node = o.r32(o.r32(OBJECT_LIST))
            keep, obj = [], o.r32(node + 0xc)
            while obj:
                if obj not in made:
                    keep.append(obj)
                obj = o.r32(obj + 0x10)
            for b, nxt in zip(keep, keep[1:] + [0]):
                o.u32(b + 0x10, nxt)
            o.u32(node + 0xc, keep[0] if keep else 0)
            o.u32(node + 0x10, keep[-1] if keep else 0)
        self.probe.probe_bm_debris_unlist()
        self.probe.probe_bm_debris_clear()
        self.debris_round = []

    def compare_seen(self, what):
        # (the flags' heaps hold no mover's parts: the plain heap compare, as the craters')
        oh, ph = self.orig_heaps(), self.port_heaps()
        self.in_craters = True
        try:
            for k in SEEN_HEAPS:
                if oh[k] and ph[k]:
                    self.heap_memory(f'{what}: seen flags {k}', oh[k], ph[k])
        finally:
            self.in_craters = False

    def round(self, rng, r):
        o, p = self.o, self.probe
        a = rng.choice(self.walkers)
        what = f'round {r}: mech {a:#x}'
        self.draw_update(rng, a)
        self.compare_state(a, f'{what}: drawn')
        looked = self.marked
        try:
            for turn in range(rng.choice((1, 1, 2, 3, 4))):
                w = f'{what}: update {turn}'
                self.fatals_logged()
                try:
                    ans = s32(self.call(UPDATE, ecx=a))
                    c = p.probe_bm_call(self.o2p[a], 50, (U64 * 12)(), (U64 * 8)())
                finally:
                    self.fatals_ended()
                self.check(f'{w}: its answer', ans, c)
                self.compare_update(a, w)
                self.count(f'update answers {c} ({"destroyed" if self.drawn_status == 2 else "live"})')
                self.unlist_debris()
                if not o.r32(a + 0x3c):
                    break
            if self.marked != looked:
                self.compare_seen(what)
                self.count('looked about')
        finally:
            self.unlist_debris()
        self.compare_pilots(what)
        if not o.r32(a + 0x3c):
            self.replace(rng, a, what)

    def compare_fatals(self, what, first=False):
        """Each report since the last call, in order: the original's Fatal or Assert code against the port's."""
        p = self.probe
        reports = []
        buf = ctypes.create_string_buffer(512)
        while p.probe_ar_fatal_report(len(reports), buf, 512) >= 0:
            reports.append(buf.value.decode('latin-1'))
        n = p.probe_ar_fatals(ctypes.create_string_buffer(512))
        orig, self.orig_fatals = self.orig_fatals, []
        port = [int(m.group(1), 16) if (m := re.match(r'ASSERT \(([0-9A-F]{8})', t)) else -1 for t in reports]
        if [f & 0xffffffff for f in orig] != port:
            raise Fail(f'{what}: Fatal reports: original {[hex(f) for f in orig]}, port {reports}')
        self.fatals += n

    def fatals_logged(self):
        self.fatal_stub = self.o.stubs[FATAL]
        self.o.stubs[FATAL] = (lambda o: self.orig_fatals.append(o.arg(0)), 0)

    def fatals_ended(self):
        self.o.stubs[FATAL] = self.fatal_stub



def bits_of(v):
    return struct.unpack('<i', struct.pack('<f', v))[0]


def close(what, got, port):
    if any(not (x == y or abs(x - y) <= 1e-4 * max(1.0, abs(x))) for x, y in zip(got, port)):
        raise Fail(f'{what}: original {got}, port {port}')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 3000
    start = time.time()
    rng = random.Random(1301)
    t = MechUpdate(rng)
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
        t.update_world(rng)
        for r in range(rounds):
            t.round(rng, r)
            done += 1
        t.set_network(0)
        p.probe_bm_update_unhook()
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
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    missed = [n for n in COVER.values() if n not in t.upd_reached]
    finish(not missed, f'{"PASS" if not missed else "FAIL: never reached " + str(missed)}: {done} of {rounds} rounds '
                       f'({fns}); blocks reached {len(COVER) - len(missed)}/{len(COVER)}; {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
