"""The BattleMechs, part 2 (docs/mechs.md "Movement", MC1-127): a mech walks its path, pivots, turns its torso and
keeps to its speeds, against the original x86. BattleMech::pivotTo, updateMoveStateGoal, updateMovePath,
setNextMovePath, updateTorso, setControlSettings, updateMovement, getSpeedState, getBodyState, calcMaxSpeed,
calcSlowSpeed, calcModerateSpeed and calcSpriteSpeed. On test_mechs.py's world (the real map and object map, real
pilots, mechs made from OBJECT2.PAK's BattleMechType packets with the disc's profiles and their real MechActors).

    .venv/bin/python tests/differential/test_mechmove.py [rounds]

Each walker is given an AI control with its orders, a place on the map's object map, a group of a commander of the
test's, and two paths for its pilot (written on both sides, steps near the mech and far, some of them jumps). Each
round draws one walker's state: its heading, status, the disable / shut down / start up / +0x1a8 asks, its legs,
jumping and the jump goal, the torso's turn, the pivot side, the hustle time, the network chunks' run and jump cell,
its orders' bytes, its actor's gesture, goal, state, jumping, jumpReady, inTransition and goalSet, its pilot's move
mode and goal, running, waits, target, tactical order (move, jump, attack point, group) and paths; the group's point;
the frame's length, the clock, MoveMarginOfError, a mech's FireArc, a network game (client or server) now and then
and the random seed.
Then one function on both sides, compared: the answer, the out words, the whole mech (pointers by what they name,
floats within a tolerance) with its actor and pilot, its orders, its paths, the logs, the seed and the Fatal reports.
updateMovement advances the world a frame, so later rounds start from where it left it.

Stood in for on both sides, logged (71, the mech) and compared in order: BattleMech::updateJump (0x00678c60, MC1-128),
its answer drawn. The original's playDigitalSample is test_buildings.py's stand-in (it answers -1, as with sound
off; its calls counted by sample); the port's sound system has useSound 0, so its playDigitalSample answers at once.
BattleMech::relFacingTo (MC1-133) is the original's own in its slot +0xe8; for the arguments the movement gives it
(-1 and 6) it answers as Mover's, the port's.
A fight's order drawn with no fighters counted (numWarriorsInCombat 0): when getLastTarget clears it, both sides
assert "numWarriorsInCombat >= 0" and go on (the port's says so on stderr, the original's __assert is silent).

Never asked (tests/test_mechmove_bounds.cpp): no pilot, path, control, orders, actor, type or sound system; a
gesture past the speed and body tables; a path step past the list.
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

import test_effects as fx  # noqa: E402
from fastfiles import s32  # noqa: E402
from original import finish  # noqa: E402
from sides import new_commander  # noqa: E402
from terrain import Fail, bits, f32  # noqa: E402
from test_effects import FRAME_LENGTH, I32, P, U64  # noqa: E402
from test_elementals import u32  # noqa: E402
from test_marines import RAND_SEED  # noqa: E402
from test_mechs import MECH, PACKET_KIND, PROFILES, TAIL_FLOATS, Mechs  # noqa: E402
from test_move import OBJECT_MAP, OM_ADD, PATH_NEW, PATH_SIZE  # noqa: E402
from test_teams import SCENARIO_TIME  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402
from warrior import PILOT_PATHS  # noqa: E402

SIGNATURES = {
    'probe_bm_move_hooks': ([I32], None),
    'probe_bm_world': ([ctypes.c_float] * 5 + [I32], None),
    'probe_bm_orders': ([P, I32, ctypes.c_char_p], I32), 'probe_bm_actor': ([P, I32, ctypes.POINTER(I32)], I32),
    'probe_mv_path_new': ([], P), 'probe_mv_address': ([ctypes.c_void_p], ctypes.c_uint32),
    'probe_mo_group_set': ([P, I32, P], None), 'probe_snd_set_global': ([ctypes.c_uint32, ctypes.c_uint32], None),
}
# The original's functions, probe_bm_call's numbers.
ORIG = {20: 0x00678e70, 21: 0x006794f0, 22: 0x006796f0, 23: 0x00679e10, 24: 0x00679e60, 25: 0x00679f90,
        26: 0x0067a190, 27: 0x006794d0, 28: 0x0067e360, 29: 0x00682770, 30: 0x006827c0, 31: 0x006827f0,
        32: 0x00682820}
NAME = {20: 'pivotTo', 21: 'updateMoveStateGoal', 22: 'updateMovePath', 23: 'setNextMovePath', 24: 'updateTorso',
        25: 'setControlSettings', 26: 'updateMovement', 27: 'getSpeedState', 28: 'getBodyState', 29: 'calcMaxSpeed',
        30: 'calcSlowSpeed', 31: 'calcModerateSpeed', 32: 'calcSpriteSpeed'}
WEIGHTS = [20] * 10 + [21] * 3 + [22] * 12 + [23] * 2 + [24] * 4 + [25] * 5 + [26] * 12 + [27, 28] + [29, 30, 31] + \
    [32] * 3
UPDATE_JUMP = 0x00678c60
MARGINS = 0x00790e34
FIRE_ARC = 0x007dfea4  # FireArc[0], a mech's
MAP_CELL_TO_WORLD = 0x006b9440
UNIT_X = 0x007d8f30  # UnitX, UnitY (+0x10), UnitZ (+0x20)
ACTOR_FIELDS = (0xcc, 0xd0, 0xd4, 0xec, 0x10c, 0x138, 0x148)  # gesture, goal, state, jumping, jumpReady,
#                                                                inTransition, goalSet
JUMP_GOAL = (0x8b8, 0x8bc, 0x8c0)
# The original's branches each run of the test must reach (its instructions' addresses).
COVER = {
    0x67903a: 'pivot 3: facing within 15', 0x679067: 'pivot 3: turn', 0x67909c: 'pivot: side 0 chosen',
    0x6790a5: 'pivot: side 1 chosen', 0x6790ce: 'pivot 3: 360 - facing', 0x6790e1: 'pivot 3: -360 - facing',
    0x679116: 'pivot 3: clamped +', 0x67911e: 'pivot 3: clamped -', 0x679161: 'pivot 3: no point',
    0x67926d: 'pivot 4: side 1', 0x679275: 'pivot 4: by its facing', 0x6792a9: 'pivot 4: clamped',
    0x679315: 'pivot 4: backing (mode 2)', 0x679320: 'pivot 4: done (goal 1)', 0x67936b: 'pivot 5: toward target',
    0x6793aa: 'pivot 5: within the arc', 0x6793c1: 'pivot 5: turn', 0x679426: 'pivot 5: running or no target',
    0x679477: 'pivot: mode from goal', 0x6794af: 'pivot: path resumed',
    0x679541: 'goal: a client running or limping', 0x6795a0: 'goal: the attack point',
    0x679670: 'goal: backward (2)', 0x6796b1: 'goal: forward (1)', 0x6796c4: 'goal: no steps',
    0x67983f: 'path: ahead of the point', 0x67986e: 'path: wait set (running sprite)',
    0x679895: 'path: paused to wait', 0x6798c5: 'path: resumed (behind the point)', 0x6798f1: 'path: legs gone',
    0x67993f: 'path: a route not done', 0x679950: 'path: first path cleared', 0x6799e4: 'path: step reached',
    0x679a19: 'path: next step a jump', 0x679aa9: 'path: this step a jump', 0x679a88: 'path: limping (5)',
    0x679ac4: 'path: running (3)', 0x679ad5: 'path: walking (2)', 0x679b3a: 'path: turn clamped +',
    0x679b41: 'path: turn clamped -', 0x679b6d: 'path: walk paced', 0x679b7b: 'path: throttle + 10',
    0x679b8b: 'path: throttle - 10', 0x679b90: 'path: throttle 100', 0x679bce: 'path 1: goal 2 paused',
    0x679bed: 'path 1: goal 3 paused', 0x679c0c: 'path 1: goal 4 paused', 0x679c26: 'path 1: other paused',
    0x679c4e: 'path: pivot toward (3)', 0x679c71: 'path 2: backing', 0x679c8d: 'path 2: facing < 0',
    0x679cd0: 'path 2: clamped +', 0x679cdf: 'path 2: clamped -', 0x679d0c: 'path 2: paced',
    0x679d5f: 'path 2: goal 3 paused', 0x679dd2: 'path: other mode, pivot away (4)', 0x679dec: 'path: no steps',
    0x679e3d: 'next: path cleared', 0x679e47: 'next: orders cleared',
    0x679eb2: 'torso: the attack point', 0x679ef2: 'torso: + 360', 0x679f07: 'torso: - 360',
    0x679f5b: 'torso: clamped -', 0x679f80: 'torso: within 2',
    0x679fb6: 'controls: jump over', 0x679fd3: 'controls: jump step', 0x67a04e: 'controls: a client\'s jump cell',
    0x67a085: 'controls: a client jumps', 0x67a0af: 'controls: jump order', 0x67a114: 'controls: jumping',
    0x67a123: 'controls: throttle 100', 0x67a13f: 'controls: throttle limited', 0x67a152: 'controls: low',
    0x67a15f: 'controls: high', 0x67a177: 'controls: steer',
    0x67a200: 'movement: disable done', 0x67a273: 'movement: shut down (status 5)',
    0x67a2d3: 'movement: started up (status 0)', 0x67a37b: 'movement: +0x1a8 done',
    0x67a3ac: 'movement: the path followed', 0x67a3ec: 'movement: next path', 0x67a402: 'movement: new mode',
    0x68277a: 'max speed: run', 0x68278c: 'max speed: walk', 0x68279c: 'max speed: limp', 0x6827aa: 'max speed: 0',
    0x682866: 'sprite speed: still', 0x682888: 'sprite speed: slow', 0x6828ad: 'sprite speed: walk',
    0x6828e2: 'sprite speed: walk flagged', 0x682907: 'sprite speed: run', 0x68292a: 'sprite speed: past run',
}


def s8(v):
    v &= 0xff
    return v - 256 if v > 127 else v


def f_of(w):
    return struct.unpack('<f', struct.pack('<I', w & 0xffffffff))[0]


class MechMove(Mechs):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o = self.o
        self.walkers, self.paths, self.groups = [], {}, []
        self.jump_answer = 0
        o.stub_function(UPDATE_JUMP, lambda o: self.mlog.append((71, o.ecx, 0, 0)) or self.jump_answer, 0)
        # The sounds: test_buildings.py's stand-in (none plays: -1), each sample counted by its bite and object.
        self.samples = {}

        def play_sample(o):
            key = (o.arg(0), o.arg(2))
            self.samples[key] = self.samples.get(key, 0) + 1
            return 0xffffffff
        o.stubs[fx.PLAY_SAMPLE] = (play_sample, 0x14)
        self.reached = {}

        def hit(uc, address, size, name):
            self.reached[name] = self.reached.get(name, 0) + 1
        for address, name in COVER.items():
            o.uc.hook_add(UC_HOOK_CODE, hit, name, begin=address, end=address)

    def mfloats(self):
        return super().mfloats() | set(JUMP_GOAL)

    # The walkers.
    def prepare(self, rng):
        o, p = self.o, self.probe
        # UnitX, UnitY, UnitZ (MechActor::setGestureGoal's facing): the port's, made by the original's startup.
        o.write(UNIT_X, struct.pack('<12f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0))
        # A commander of the test's, its groups the walkers'.
        cmd, _ = new_commander(self, 'the walkers\' commander')
        self.groups = [o.r32(cmd + 0xc + 4 * i) for i in range(4)]
        objmap = o.r32(OBJECT_MAP)
        cell = o.alloc(12)
        for a in [m for m in self.mechs if m in self.kind]:
            what = f'walker {a:#x}'
            self.set_mcontrol(a, 2, 1, what)
            if not o.r32(a + 0x1c8) or not o.r32(o.r32(a + 0x1c8) + 8) or not o.r32(a + 0x1c4) \
                    or not self.pilot_of.get(a):
                continue
            # Its place: a cell's middle, on the object map.
            R, C = rng.randrange(6, self.height * 3 - 6), rng.randrange(6, self.width * 3 - 6)
            self.call(MAP_CELL_TO_WORLD, args=(R, C, cell))
            self.write_fields(a, [(0x18, bytes(o.read(cell, 12)))])
            self.call(OM_ADD, ecx=objmap, args=(a,))
            p.probe_mv_objmap(1, self.o2p[a], 0, 0)
            img, ptrs = ctypes.create_string_buffer(0x8a0), (U64 * 64)()
            p.probe_mo_get(self.o2p[a], img, ptrs)
            rec = o.r32(a + 0x3c)
            if not rec or not ptrs[fx.POINTERS[0x3c]]:
                raise Fail(f'{what}: no place on the object map (test bug)')
            self.pair(rec, ptrs[fx.POINTERS[0x3c]])
            self.write_pointer(a, 0x188, rng.choice(self.groups))
            pilot = self.pilot_of[a]
            made = []
            for k in range(2):
                pa = self.call(PATH_NEW, args=(PATH_SIZE,)) & 0xffffffff
                pc = p.probe_mv_path_new()
                self.check('a path\'s block', hex(pa), hex(p.probe_mv_address(pc)))
                self.pair(pa, pc)
                self.pilot_write_pointer(pilot, PILOT_PATHS + 4 * k, pa, pc)
                made.append((pa, pc))
            self.paths[a] = made
            for path in made:
                self.write_path(rng, a, path)
            self.compare_mech(a, f'{what}: given its place, group and paths')
            self.walkers.append(a)
        if len(self.walkers) < 2:
            raise Fail('fewer than two mechs with a control, an actor and a pilot (test bug)')

    def position(self, a):
        return struct.unpack('<3f', self.o.read(a + 0x18, 12))

    def write_path(self, rng, a, path):
        pa, pc = path
        x, y, z = self.position(a)
        n = rng.choice((0, 1, 1, 2, 3, 5, 9))
        steps = []
        for i in range(n):
            reach = rng.choice((2.0, 4.0, 9.0, 30.0, 30.0, 300.0, 300.0))
            d = rng.choice((0, 1, 2, 3, 4, 5, 6, 7, 7, 8, 9, -1))
            dx, dy = f32(rng.uniform(-reach, reach)), f32(rng.uniform(-reach, reach))
            steps.append(struct.pack('<4hf3fb3B', rng.randrange(0, 20), rng.randrange(0, 20), rng.randrange(3),
                                     rng.randrange(3), f32(rng.uniform(0, 100)), f32(x + dx), f32(y + dy), z, d,
                                     *rng.randbytes(3)))
        steps += [bytes(0x1c)] * (200 - len(steps))
        nswnp = rng.choice((n, n, rng.randrange(n + 1)))
        cur = rng.choice((0, 0, 0, max(n - 1, 0), n, rng.randrange(max(n, 1))))
        goal = (f32(x + rng.uniform(-50, 50)), f32(y + rng.uniform(-50, 50)), z, f32(rng.uniform(0, 9)),
                f32(rng.uniform(0, 9)), f32(rng.uniform(0, 9)))
        head = struct.pack('<6f4i', *goal, n, nswnp, cur, rng.randrange(-3, 40))
        tail = struct.pack('<2i', rng.choice((0, 0, 1)), rng.choice((0, 1, 2, 5, 12, 79)))
        data = head + b''.join(steps) + tail
        self.o.write(pa, data)
        ctypes.memmove(pc, data, len(data))

    # The state.
    def draw(self, rng, a, fn):
        o, p = self.o, self.probe
        r = rng.random
        clock = f32(rng.choice((0.0, 5.0, rng.uniform(0, 600))))
        length = f32(rng.choice((0.016, 0.05, 0.05, 0.1, 0.25, 0.0, rng.uniform(0, 0.3), 2.0, 6.0)))
        margins = rng.choice(((5.0, 10.0), (5.0, 10.0), (12.0, 30.0), (1.0, 2.0)))
        o.write(SCENARIO_TIME, struct.pack('<f', clock))
        o.write(FRAME_LENGTH, struct.pack('<f', length))
        o.write(MARGINS, struct.pack('<2f', *margins))
        arc = f32(rng.choice((0.0, 45.0, 90.0, rng.uniform(0, 180))))
        o.write(FIRE_ARC, struct.pack('<f', arc))
        p.probe_bm_world(length, clock, margins[0], margins[1], arc, 1)
        self.jump_answer = rng.choice((0, 0, 0, 0, 0, 1))
        p.probe_bm_move_hooks(self.jump_answer)
        ch = []
        ang = rng.choice((0.0, 0.5, 1.0, 1.57, 3.14, -2.0, rng.uniform(-3.2, 3.2)))
        if r() < 0.6:
            ch.append((0xa0, struct.pack('<f', f32(math.cos(ang)))))
            ch.append((0xa4, struct.pack('<f', f32(math.sin(ang)))))
            ch.append((0xac, struct.pack('<f', f32(-math.sin(ang)))))
            ch.append((0xb0, struct.pack('<f', f32(math.cos(ang)))))
        ch.append((0x30, struct.pack('<i', rng.choice((0, 0, 0, 0, 0, 1, 2, 4, 5)))))
        for off in (0x17c, 0x180, 0x184, 0x1a8):
            ch.append((off, struct.pack('<i', 1 if r() < 0.06 else 0)))
        ch.append((0x170, struct.pack('<f', rng.choice((-1.0, -1.0, -1.0, -1.0, -5.0, 0.0, 2.5)))))
        ch.append((0x178, struct.pack('<f', f32(rng.choice((0.0, 12.0, 30.5, rng.uniform(0, 80)))))))
        ch.append((0x7bc, struct.pack('<i', rng.choice((-1, -1, 0, 1)))))
        ch.append((0x7c0, struct.pack('<f', f32(clock + rng.choice((-30.0, -1.0, -2.5, 0.5, 3.0))))))
        ch.append((0x260, struct.pack('<i', rng.choice((0, 0, 1)))))
        ch.append((0x1fa, struct.pack('<hh', rng.randrange(0, self.height * 3), rng.randrange(0, self.width * 3))))
        ch.append((0x204, struct.pack('<i', rng.choice((0, 0, 1)))))
        # (updateMovePath, on sound legs: a plain walk (mode and goal 1), a walk backward (2) or an escort that
        # neither runs nor hustles, waiting for its group's point)
        kind = rng.choice(('walk', 'walk', 'back', 'escort', None, None)) if fn == 22 else None
        ch.append((0x8a8, bytes([0 if kind else rng.choice((0, 0, 0, 0, 0, 1, 2, 2, 3))])))
        if kind == 'escort':
            ch += [(0x7c0, struct.pack('<f', f32(clock - 30.0))), (0x260, bytes(4))]
        ch.append((0x8b4, struct.pack('<i', rng.choice((0, 0, 0, 1)))))
        x, y, z = self.position(a)
        ch.append((0x8b8, struct.pack('<3f', f32(x + rng.uniform(-300, 300)), f32(y + rng.uniform(-300, 300)), z)))
        ch.append((0x8c8, struct.pack('<ii', rng.choice((0, 0, 1)), rng.choice((0, 0, 1)))))
        ch.append((0x8e0, struct.pack('<f', f32(rng.choice((0.0, 0.0, rng.uniform(-90, 90), rng.uniform(-200, 200)))))))
        self.write_fields(a, ch)
        # the orders
        orders = o.r32(o.r32(a + 0x1c8) + 8)
        img = struct.pack('<Ibbbbbxxx6i', rng.choice((0, 5, 0x10)), rng.choice((0, 16, -16, 40)),
                          rng.choice((100, 100, 0, 50, -1, rng.randrange(-100, 101))), rng.choice((0, 30, -64)),
                          rng.choice((0, 1)), rng.choice((0, 1)), rng.choice((-1, -1, 1, 2)), rng.choice((0, 1)),
                          0, 0, 0, rng.choice((0, 1)))
        o.write(orders + 4, img)
        p.probe_bm_orders(self.o2p[a], 1, img)
        # the actor
        app = o.r32(a + 0x1c4)
        w = [rng.choice((0, 1, 2, 3, 3, 4, 4, 7, 8, 11, 12, 16, 20, rng.randrange(28))), rng.choice((0, 1, 2, 3, 7)),
             rng.choice((0, 1, 1, 2, 2, 2, 3, 4, 5, 7, 8)), rng.choice((0, 0, 0, 1)), rng.choice((0, 1)),
             rng.choice((0, 0, 0, 1)), rng.choice((0, 0, 0, 0, 1))]
        for off, v in zip(ACTOR_FIELDS, w):
            o.u32(app + off, u32(v))
        p.probe_bm_actor(self.o2p[a], 1, (I32 * 7)(*w))
        # the pilot
        pilot = self.pilot_of[a]
        mode = rng.choice((1, 1, 1, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 6, 0))
        goal = rng.choice((mode, mode, 1, 1, 2, 2, 3, 4, 5, 0))
        if kind == 'walk':
            mode, goal = 1, rng.choice((1, 1, 1, 2, 3, 4))
        elif kind == 'back':
            mode, goal = 2, rng.choice((2, 2, 3))
        code = rng.choice((2, 2, 3, 0x11, 0x11, 0x10, 4, 5, 0, 6))
        write = [(0x1db8, struct.pack('<iii', mode, goal, rng.choice((0, 0, 1)))),
                 (0x1dc4, struct.pack('<f', f32(rng.choice((-1.0, -1.0, 0.0, 5.0))))),
                 (0x1dcc, struct.pack('<f', f32(rng.choice((-1.0, -1.0, -2.0, 0.0, clock - 1.0, clock + 4.0))))),
                 (0x1dd0, struct.pack('<i', 0 if kind == 'escort' else rng.choice((0, 0, 1)))),
                 (0x964, struct.pack('<i', rng.choice((2, 3)) if kind == 'escort' else code)),
                 (0x95c, struct.pack('<i', 1 if kind == 'escort' else rng.choice((0, 1, 1)))),
                 (0x970, struct.pack('<3f', f32(x + rng.uniform(-200, 200)), f32(y + rng.uniform(-200, 200)), z)),
                 (0xd74, struct.pack('<i', rng.choice((0, 1)))),
                 (0xda1, bytes([rng.choice((0, 30, 50, 70, 100, rng.randrange(0, 128)))])),
                 (0xe83, bytes([rng.choice((0, 1, 2, 2))])),
                 (0x1da8, bytes([rng.choice((0, 1, 3, 10))])),
                 (0x1e30, struct.pack('<2i', rng.choice((0, 1)), rng.choice((0, 1)))),
                 (0x1de4, struct.pack('<3f', f32(x + rng.uniform(-300, 300)), f32(y + rng.uniform(-300, 300)), z))]
        for off, data in write:
            self.pilot_write(pilot, off, data)
        t = rng.choice([m for m in self.walkers if m != a] + [0, 0])
        self.set_last_target(pilot, t)
        if r() < 0.6:
            self.write_path(rng, a, self.paths[a][rng.randrange(2)])
        # the group's point
        g = o.r32(a + 0x188)
        point = rng.choice([m for m in self.walkers if m != a] if kind == 'escort' else self.walkers + [a, 0])
        o.u32(g + 0x3c, point)
        p.probe_mo_group_set(self.o2p[g], s32(o.r32(g + 4)), self.o2p[point] if point else None)
        # a network game now and then
        on = kind != 'escort' and r() < 0.15
        self.set_network(1 if on else 0, rng.choice((0, 1)) if on else 0)
        seed = rng.randrange(1 << 32)
        o.u32(RAND_SEED, seed)
        p.probe_mr_seed(1, seed)

    def compare_state(self, a, what):
        o, p = self.o, self.probe
        self.compare_mech(a, what)
        orders = o.r32(o.r32(a + 0x1c8) + 8)
        img = ctypes.create_string_buffer(0x24)
        p.probe_bm_orders(self.o2p[a], 0, img)
        self.check(f'{what}: its orders', bytes(o.read(orders + 4, 0x24)).hex(), img.raw[:0x24].hex())
        w = (I32 * 7)()
        p.probe_bm_actor(self.o2p[a], 0, w)
        self.check(f'{what}: its actor\'s fields', [s32(o.r32(o.r32(a + 0x1c4) + off)) for off in ACTOR_FIELDS],
                   list(w))
        for k, (pa, pc) in enumerate(self.paths[a]):
            x, y = bytes(o.read(pa, PATH_SIZE)), ctypes.string_at(pc, PATH_SIZE)
            if x != y:
                i = next(i for i in range(PATH_SIZE) if x[i] != y[i]) & ~3
                raise Fail(f'{what}: its path {k} at +{i:#x}: original {x[i:i + 4].hex()}, port {y[i:i + 4].hex()}')
        self.check(f'{what}: the random seed', o.r32(RAND_SEED), p.probe_mr_seed(0, 0))

    def count(self, key):
        self.counts[key] = self.counts.get(key, 0) + 1

    def move_call(self, rng, a, what, fn):
        o, p = self.o, self.probe
        what = f'{what}: {NAME[fn]}'
        self.count(NAME[fn])
        out = (U64 * 8)()
        cells = o.alloc(0x20)
        o.write(cells, bytes(0x20))
        args, v = (), []
        if fn in (22, 25):
            v = [rng.choice((0, 0, rng.randrange(-64, 64))), rng.choice((-1, -1, 0, 100, 50, rng.randrange(-100, 101))),
                 bits(rng.choice((0.0, 12.5, -3.0))), rng.choice((-1, -1, 1, 2, 3, 4, 5, 6, 0, 9)),
                 rng.choice((-1, -1, 2, 35, -100)), rng.choice((35, 35, -100, 20, 100)), rng.choice((100, 100, 60, 20))]
            if fn == 25:
                v = v[:4] + v[5:]
            o.write(cells, struct.pack('<bbxx', v[0], v[1]) + struct.pack(f'<I{len(v) - 3}i', *v[2:]))
            args = tuple(cells + k for k in (0, 1, 4, 8, 0xc, 0x10, 0x14)[:len(v)])
        elif fn == 23:
            v = [rng.choice((0, 100, -1, 7)), rng.choice((-1, 0, 1, 2, 6))]
            o.write(cells, struct.pack('<bxxx', v[0]) + struct.pack('<i', v[1]))
            args = (cells, cells + 4)
        elif fn == 24:
            v = [bits(f32(rng.choice((0.0, 0.0, rng.uniform(-30, 30), rng.uniform(-400, 400)))))]
            args = (v[0],)
        elif fn == 32:
            speed = f32(rng.choice((0.0, rng.uniform(0, 5), rng.uniform(0, 60), 30.0, float('nan'))))
            v = [bits(speed), rng.choice((0, 1, 2, 3))]
            args = tuple(v) + (cells, cells + 4)
            o.write(cells, struct.pack('<ii', -7, -7))
        words = (U64 * 12)(*[u32(x) for x in v])
        pilot = self.pilot_of[a]
        before = (s32(o.r32(pilot + 0x1db8)), s32(o.r32(pilot + 0x1dbc)))
        ans = self.call(ORIG[fn], ecx=a, args=args)
        c = p.probe_bm_call(self.o2p[a], fn, words, out)
        if fn in (29, 30, 31):
            x, y = float(o.st0()), f_of(out[0])
            if not (x == y or abs(x - y) <= 1e-5 * max(1.0, abs(x)) or (math.isnan(x) and math.isnan(y))):
                raise Fail(f'{what}: original {x!r}, port {y!r}')
        elif fn in (20, 22, 27, 28, 32):
            self.check(f'{what}: its answer', s32(ans), c)
            key = f'{NAME[fn]} answers {c}'
            if fn == 20:
                key += f' (mode {before[0]}, goal {before[1]})'
            self.count(key)
        raw = bytes(o.read(cells, 0x20))
        if fn in (22, 25):
            n = len(v)
            got = (s8(raw[0]), s8(raw[1]), f_of(struct.unpack_from('<I', raw, 4)[0])) + \
                struct.unpack_from(f'<{n - 3}i', raw, 8)
            port = (s8(out[0]), s8(out[1]), f_of(out[2])) + tuple(s32(u32(out[k])) for k in range(3, n))
            if got[2] != port[2] and abs(got[2] - port[2]) <= 1e-5 * max(1.0, abs(got[2])):
                port = port[:2] + got[2:3] + port[3:]
                self.count('turn within tolerance')
            self.check(f'{what}: its out words', got, port)
            if fn == 22:
                self.count(f'updateMovePath gesture {port[3]} newMode {port[4]}')
        elif fn == 23:
            self.check(f'{what}: its out words', (s8(raw[0]), struct.unpack_from('<i', raw, 4)[0]),
                       (s8(out[0]), s32(u32(out[1]))))
        elif fn == 32:
            self.check(f'{what}: state, percent', struct.unpack_from('<ii', raw, 0),
                       (s32(u32(out[0])), s32(u32(out[1]))))

    def round(self, rng, r):
        a = rng.choice(self.walkers)
        what = f'round {r}: mech {a:#x}'
        fn = rng.choice(WEIGHTS)
        self.draw(rng, a, fn)
        self.compare_state(a, f'{what}: drawn')
        self.move_call(rng, a, what, fn)
        self.compare_state(a, f'{what}: {NAME[fn]}')
        self.compare_pilots(what)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 10000
    start = time.time()
    rng = random.Random(1271)
    t = MechMove(rng)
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
        t.set_network(0)
        p.probe_bm_world(f32(0.016), 0.0, 5.0, 10.0, 0.0, 0)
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
    for (bite, obj), n in t.samples.items():
        counts[f'sample {bite:#x} asked{" by a walker" if obj in t.walkers else ""}'] = n
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    missed = [n for n in COVER.values() if n not in t.reached]
    reached = ', '.join(f'{k}: {v}' for k, v in sorted(t.reached.items()))
    finish(not missed, f'{"PASS" if not missed else "FAIL: never reached " + str(missed)}: {done} of {rounds} rounds '
                       f'({fns}); reached {reached}; {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
