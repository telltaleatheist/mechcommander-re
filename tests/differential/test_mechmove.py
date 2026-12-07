"""The BattleMechs, parts 2 and 3 (docs/mechs.md "Movement" and "Jumps, mines and collisions", MC1-127 and MC1-128):
a mech walks its path, pivots, turns its torso and keeps to its speeds; it jumps, avoids crashes, sets off mines and
runs into what stands in its way, against the original x86. BattleMech::pivotTo, updateMoveStateGoal,
updateMovePath, setNextMovePath, updateTorso, setControlSettings, updateMovement, getSpeedState, getBodyState,
calcMaxSpeed, calcSlowSpeed, calcModerateSpeed, calcSpriteSpeed, updateJump, getJumpPosition, startJump, isJumping,
getJumpRange, createJumpFX, endJumpFX, crashAvoidanceSystem, mineCheck and handleStaticCollision. On test_mechs.py's
world (the real map and object map, real pilots, mechs made from OBJECT2.PAK's BattleMechType packets with the
disc's profiles and their real MechActors).

    .venv/bin/python tests/differential/test_mechmove.py [rounds]

Each walker is given an AI control with its orders, a place on the map's object map, a group of a commander of the
test's, and two paths for its pilot (written on both sides, steps near the mech and far, some of them jumps). Each
round draws one walker's state: its heading, status, the disable / shut down / start up / +0x1a8 asks, its legs,
jumping, jump jets and the jump goal (now and then within 2 degrees of its facing), its jets' effects, the torso's
turn, the pivot side, the hustle time, the network chunks' run and jump cell, its orders' bytes, its actor's
gesture, goal, state, jumping, jumpReady, inTransition, goalSet, airborne, jump frame and jump heights, its pilot's
move mode and goal, running, waits, target, tactical order (move, jump, attack point, group) and paths; the group's
point; the frame's length, the clock, MoveMarginOfError, a mech's FireArc, a network game (client or server) now and
then and the random seed. For mineCheck the mines' globals and the cells about the walker (mines of either side,
their counts); for crashAvoidanceSystem the cells about it (path locks and blocks) and its paths' next steps (now and then clear
of both, closed gates on some); for handleStaticCollision 0 to 3
other walkers on its block's TBlk list, standing as the classes it looks at, most at its place.
Then one function on both sides, compared: the answer, the out words, the whole mech (pointers by what they name,
floats within a tolerance) with its actor and pilot, its orders, its paths, the logs, the cells, the craters, the
seed and the Fatal reports. updateMovement advances the world a frame, so later rounds start from where it left it.

Stood in for on both sides, logged and compared in order (unported, but calcHitLocation): BattleMech::pilotingCheck
(0x00678660, 72), calcHitLocation (0x0067e450, answer drawn; test_mechfire.py runs it real) and handleWeaponHit
(0x0067f940, 75 to 77), Jet::setOwner (0x00672f60, 74), a Jet made by createObject(0x1c6) and deleted (73),
BattleMechType::handleCollision (0x00675380, 79 and 80, answering 0) and MultiPlayer::addMineChunk (78). MineExplosion is -1 (no explosion made). The original's
playDigitalSample is test_buildings.py's stand-in (it answers -1, as with sound off; its calls counted by sample);
the port's sound system has useSound 0, so its playDigitalSample answers at once.
BattleMech::relFacingTo (0x0067e2b0) is real on both sides.
A fight's order drawn with no fighters counted (numWarriorsInCombat 0): when getLastTarget clears it, both sides
assert "numWarriorsInCombat >= 0" and go on (the port's says so on stderr, the original's __assert is silent).
crashAvoidanceSystem's frames are short (a long one looks ahead off the map, where the original reads past
tileColToWorldCoord); getJumpPosition's jump frame is drawn only for it (a frame past a gesture's runs other
gestures' speeds off).

Never asked (tests/test_mechmove_bounds.cpp): no pilot, path, control, orders, actor, type or sound system; a
gesture past the speed and body tables; a path step past the list; no jump data, a jump point outside the type
heap, no crater manager, no map or position record, no TBlk list, a mine count at the map's edge.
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
from test_elementals import Elementals, u32  # noqa: E402
from test_marines import RAND_SEED  # noqa: E402
from test_mechs import MECH, PACKET_KIND, PROFILES, TAIL_FLOATS, Mechs  # noqa: E402
from test_move import OBJECT_MAP, OM_ADD, PATH_NEW, PATH_SIZE  # noqa: E402
from test_artlry import QUEUE_ADD_NODE  # noqa: E402
from test_effects import CRATER_INIT, CRATER_MANAGER  # noqa: E402
from test_teams import SCENARIO_TIME  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402
from warrior import PILOT_PATHS  # noqa: E402

SIGNATURES = {
    'probe_bm_jump_hooks': ([ctypes.POINTER(ctypes.c_uint32), I32, I32], None), 'probe_bm_jump_unhook': ([], None),
    'probe_bm_hit_stand_in': ([P], None),
    'probe_bm_hit_answer': ([I32], None), 'probe_bm_heights': ([P, ctypes.POINTER(ctypes.c_float), I32, ctypes.c_uint32], None),
    'probe_gn_mines': ([I32, ctypes.c_float, ctypes.c_float, ctypes.c_float], None),
    'probe_fx_crater_init': ([I32, ctypes.c_uint32, ctypes.c_char_p], I32),
    'probe_bm_block': ([P, ctypes.POINTER(ctypes.c_int32)], None), 'probe_bm_list_clear': ([P], None),
    'probe_bm_find_list': ([ctypes.c_char_p], P), 'probe_art_list_add': ([P, P], None),
    'probe_bm_world': ([ctypes.c_float] * 5 + [I32], None),
    'probe_bm_orders': ([P, I32, ctypes.c_char_p], I32), 'probe_bm_actor': ([P, I32, ctypes.POINTER(I32)], I32),
    'probe_mv_path_new': ([], P), 'probe_mv_address': ([ctypes.c_void_p], ctypes.c_uint32),
    'probe_mo_group_set': ([P, I32, P], None), 'probe_snd_set_global': ([ctypes.c_uint32, ctypes.c_uint32], None),
}
# The original's functions, probe_bm_call's numbers.
ORIG = {20: 0x00678e70, 21: 0x006794f0, 22: 0x006796f0, 23: 0x00679e10, 24: 0x00679e60, 25: 0x00679f90,
        26: 0x0067a190, 27: 0x006794d0, 28: 0x0067e360, 29: 0x00682770, 30: 0x006827c0, 31: 0x006827f0,
        32: 0x00682820, 33: 0x00678c60, 34: 0x0067b200, 35: 0x0067e5c0, 36: 0x0067e5f0, 37: 0x0067e620,
        38: 0x0067b140, 39: 0x0067b1b0, 40: 0x0067b3e0, 41: 0x00678870, 42: 0x006769e0}
NAME = {20: 'pivotTo', 21: 'updateMoveStateGoal', 22: 'updateMovePath', 23: 'setNextMovePath', 24: 'updateTorso',
        25: 'setControlSettings', 26: 'updateMovement', 27: 'getSpeedState', 28: 'getBodyState', 29: 'calcMaxSpeed',
        30: 'calcSlowSpeed', 31: 'calcModerateSpeed', 32: 'calcSpriteSpeed', 33: 'updateJump', 34: 'getJumpPosition',
        35: 'startJump', 36: 'isJumping', 37: 'getJumpRange', 38: 'createJumpFX', 39: 'endJumpFX',
        40: 'crashAvoidanceSystem', 41: 'mineCheck', 42: 'handleStaticCollision'}
WEIGHTS = [20] * 10 + [21] * 3 + [22] * 12 + [23] * 2 + [24] * 4 + [25] * 5 + [26] * 12 + [27, 28] + [29, 30, 31] + \
    [32] * 3 + [33] * 8 + [34] * 4 + [35, 36, 37] + [38] * 2 + [39] * 2 + [40] * 6 + [41] * 6 + [42] * 6
JUMP_FNS = range(33, 43)
# The original's functions the movement's new part calls that the port has no BattleMech of: stood in for on both
# sides (battleMechHooks in the port), logged.
PILOTING_CHECK, HIT_LOCATION, WEAPON_HIT = 0x00678660, 0x0067e450, 0x0067f940
MECH_TYPE_COLLISION = 0x00675380  # BattleMechType::handleCollision (unported: a hook in the port)
JET_CREATE, JET_DELETE, JET_SET_OWNER, JET_VT = 0x00672860, 0x00672930, 0x00672f60, 0x0077e728
MINE_CHUNK = 0x00605d10
MINE_EXPLOSION, MINE_SPLASH_DAMAGE, MINE_SPLASH_RANGE, MINE_DAMAGE = 0x00808c98, 0x00808c8c, 0x00808bc0, 0x00808fd8
FRAMES_IN_GESTURE = 0x0063ceb0
OBJECT_LIST = 0x007e3718
JET_POOL = 4096
# The classes the other walkers stand as on the mech's TBlk list (handleStaticCollision looks at 0x10, 0x15, 0x16 and
# 0x1b through their own block and vertex; 0x18 reads a MiscTerrainObject's kind, which no mover is).
LIST_CLASSES = (0x10, 0x15, 0x16, 0x1b, 2, 5)
MARGINS = 0x00790e34
FIRE_ARC = 0x007dfea4  # FireArc[0], a mech's
MAP_CELL_TO_WORLD = 0x006b9440
UNIT_X = 0x007d8f30  # UnitX, UnitY (+0x10), UnitZ (+0x20)
ACTOR_FIELDS = (0xcc, 0xd0, 0xd4, 0xec, 0x10c, 0x138, 0x148, 0x120, 0x50)  # gesture, goal, state, jumping,
#                                         jumpReady, inTransition, goalSet, airborne, frames[0]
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
# The jumps', mines' and collisions' basic blocks (a jump's target and the instruction after a conditional one).
BLOCKS = {
    'updateJump': (0x678c79, 0x678c80, 0x678c9f, 0x678ca9, 0x678d0b, 0x678d19, 0x678d49, 0x678d56, 0x678d69, 0x678d6b,
                   0x678d89, 0x678d90, 0x678da2, 0x678da7, 0x678dc7, 0x678dd0, 0x678dda, 0x678df8, 0x678e16, 0x678e2f,
                   0x678e53, 0x678e60),
    'getJumpPosition': (0x67b212, 0x67b217, 0x67b219, 0x67b29f, 0x67b2a1, 0x67b2d0, 0x67b2df, 0x67b2ef, 0x67b2fe,
                        0x67b314, 0x67b36f, 0x67b3b8),
    'isJumping': (0x67e5fa, 0x67e614),
    'getJumpRange': (0x67e62a, 0x67e634, 0x67e63b, 0x67e647, 0x67e649, 0x67e650, 0x67e66a),
    'createJumpFX': (0x67b14d, 0x67b157, 0x67b1a0),
    'endJumpFX': (0x67b1bd, 0x67b1c7, 0x67b1cb, 0x67b1d2, 0x67b1e6, 0x67b1ed, 0x67b1f7),
    'crashAvoidanceSystem': (0x67b3f7, 0x67b401, 0x67b40a, 0x67b420, 0x67b429, 0x67b43c, 0x67b445, 0x67b5de, 0x67b5e3,
                             0x67b5e8, 0x67b5ed, 0x67b641, 0x67b64c, 0x67b653, 0x67b6ad, 0x67b6b1, 0x67b6b8, 0x67b6bf,
                             0x67b6c3, 0x67b6dd, 0x67b6f0, 0x67b6f4, 0x67b6fb, 0x67b702, 0x67b706, 0x67b70f, 0x67b716,
                             0x67b71d, 0x67b750),
    'mineCheck': (0x678887, 0x678895, 0x6788a9, 0x6788b7, 0x6788cb, 0x6788df, 0x6788f1, 0x6788fc, 0x678923, 0x678938,
                  0x67894b, 0x678958, 0x678977, 0x67897d, 0x67899c, 0x6789a3, 0x6789a8, 0x6789b0, 0x6789bd, 0x6789bf,
                  0x6789c3, 0x6789cd, 0x6789e0, 0x6789e8, 0x6789ef, 0x6789f2, 0x678a00, 0x678a0b, 0x678a0d, 0x678a10,
                  0x678a25, 0x678a2a, 0x678a2f, 0x678a34, 0x678a39, 0x678a40, 0x678a42, 0x678a6d, 0x678a72, 0x678a77,
                  0x678a7c, 0x678a81, 0x678a88, 0x678a8a, 0x678ab3, 0x678abc, 0x678ac1, 0x678ad6, 0x678af2, 0x678b0c,
                  0x678b20, 0x678b28, 0x678b31, 0x678b52, 0x678b64, 0x678b74, 0x678b81, 0x678ba6, 0x678c2d, 0x678c42,
                  0x678c4c),
    'handleStaticCollision': (0x6769f9, 0x676a03, 0x676a0d, 0x676a14, 0x676a16, 0x676a1d, 0x676a54, 0x676a5c, 0x676a9a,
                              0x676aa9, 0x676ab0, 0x676abb, 0x676abc, 0x676ac7, 0x676add, 0x676aec, 0x676b01, 0x676b08,
                              0x676b1a, 0x676b24, 0x676b28, 0x676b35, 0x676b38, 0x676b3c, 0x676b3d),
}
# Blocks the rounds don't reach, each with why.
NOT_REACHED = {
    0x6789bd: 'mineCheck\'s 3 by 3 count at the map\'s top edge (no walker stands in the first row)',
    0x6789c3: 'mineCheck\'s 3 by 3 count at the map\'s left edge (nor in the first column)',
    0x6789e0: 'mineCheck\'s 3 by 3 count at the map\'s far edge (the bounds test runs it on the port)',
    0x6789ef: 'mineCheck\'s 3 by 3 count at the map\'s far edge',
    0x678a40: 'the "Map Tile out of bounds" assert\'s failing side (the far edge)',
    0x678a88: 'the "Map Tile out of bounds" assert\'s failing side (the far edge)',
    0x676aec: 'handleStaticCollision\'s class 0x18 object (a MiscTerrainObject: no walker stands as one)',
    0x676b01: 'a class 0x18 object of kind 7 or more',
}
for _name, _blocks in BLOCKS.items():
    for _a in _blocks:
        if _a not in NOT_REACHED:
            COVER[_a] = f'{_name} {_a:#x}'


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
        self.hit = -1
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
        return super().mfloats() | set(JUMP_GOAL) | {0x8f8}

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
            p.probe_bm_hit_stand_in(self.o2p[a])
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
        self.jump_world(rng)

    def jump_world(self, rng):
        """The jumps' and mines' stand-ins on both sides, the crater manager, the jets' pool, each walker's jump frames
        and a table for its jump heights."""
        o, p = self.o, self.probe
        def log(*entries):
            self.mlog.extend(entries)
        o.stub_function(PILOTING_CHECK, lambda o: log((72, o.ecx, o.arg(0), o.arg(1))) or 0, 8)
        o.stub_function(MECH_TYPE_COLLISION, lambda o: log((79, o.arg(0), 0, 0), (80, o.arg(1), 0, 0)) or 0, 8)
        o.stub_function(JET_SET_OWNER, lambda o: log((74, o.arg(0), o.ecx, 0)) or 0, 4)
        o.stub_function(JET_DELETE, lambda o: log((73, o.ecx, 0, 0)) or o.ecx, 4)
        o.stub_function(HIT_LOCATION, lambda o: log((75, o.ecx, o.arg(1), o.arg(2))) or u32(self.hit), 0x10)

        def weapon_hit(o):
            shot = o.arg(0)
            log((76, o.ecx, o.r32(shot + 8), o.r32(shot + 0xc)), (77, o.ecx, o.r32(shot + 4), o.arg(1)))
            return 0
        o.stub_function(WEAPON_HIT, weapon_hit, 8)
        o.stub_function(MINE_CHUNK, lambda o: log((78, o.arg(0), o.arg(1), o.arg(2) * 256 + o.arg(3) * 16 + o.arg(4))) or 0, 20)
        # The jets: fake Jets (Jet's vtable: its delete stood in for), the pool's in turn on both sides.
        base = o.alloc(0x40 * JET_POOL)
        o.write(base, bytes(0x40 * JET_POOL))
        self.jet_pool = [base + 0x40 * k for k in range(JET_POOL)]
        for j in self.jet_pool:
            o.u32(j, JET_VT)
        self.jet_next = 0

        def jet_create(o):
            j = self.jet_pool[self.jet_next] if self.jet_next < JET_POOL else 0xbad1bad1
            self.jet_next += 1
            return j
        o.stub_function(JET_CREATE, jet_create, 0)
        p.probe_bm_jump_hooks((ctypes.c_uint32 * JET_POOL)(*self.jet_pool), JET_POOL, -1)
        # The crater manager (createJumpFX's crater), the game's crater file on both sides.
        self.crater = o.alloc(0x2c)
        o.write(self.crater, bytes(0x2c))
        o.u32(CRATER_MANAGER, self.crater)
        x = s32(self.call(CRATER_INIT, ecx=self.crater, args=(10, 0x10000, self.cstr('crater'))))
        self.check('CraterManager::init(crater)', hex(x & 0xffffffff),
                   hex(p.probe_fx_crater_init(10, 0x10000, b'crater') & 0xffffffff))
        self.compare_craters('CraterManager::init(crater)')
        self.jump_frames, self.heights = {}, {}
        for a in self.walkers:
            self.call(FRAMES_IN_GESTURE, ecx=o.r32(a + 0x1c4), args=(0x14,))
            self.jump_frames[a] = max(1, int(o.st0()))
            self.heights[a] = o.alloc(4 * 256)
            if self.jump_frames[a] > 256:
                raise Fail(f'walker {a:#x}: a jump of {self.jump_frames[a]} frames (test bug)')

    def compare_craters(self, what):
        # (the craters' heaps hold no mover's parts: the plain heap compare, as test_elemmove.py's)
        self.in_craters = True
        try:
            super().compare_craters(what)
        finally:
            self.in_craters = False

    def heap_memory(self, what, oh, ph, masks=()):
        if getattr(self, 'in_craters', False):
            return super(Elementals, self).heap_memory(what, oh, ph, masks)
        return super().heap_memory(what, oh, ph, masks)

    def fake_jet(self):
        j = self.o.alloc(0x40)
        self.o.write(j, bytes(0x40))
        self.o.u32(j, JET_VT)
        return j

    def compare_craters(self, what):
        # (the craters' heaps hold no mover's parts: the plain heap compare, as test_elemmove.py's)
        self.in_craters = True
        try:
            super().compare_craters(what)
        finally:
            self.in_craters = False

    def heap_memory(self, what, oh, ph, masks=()):
        if getattr(self, 'in_craters', False):
            return super(Elementals, self).heap_memory(what, oh, ph, masks)
        return super().heap_memory(what, oh, ph, masks)

    def fake_jet(self):
        j = self.o.alloc(0x40)
        self.o.write(j, bytes(0x40))
        self.o.u32(j, JET_VT)
        return j

    def list_objects(self):
        """The objects on the original's TBlk lists, with their classes."""
        o, out = self.o, []
        queue = o.r32(OBJECT_LIST)
        node = o.r32(queue) if queue else 0
        while node:
            if bytes(o.read(node, 4)) == b'TBlk':
                obj = o.r32(node + 0xc)
                while obj and len(out) < 4000:
                    out.append((obj, o.r32(obj + 4)))
                    obj = o.r32(obj + 0x10)
            node = o.r32(node + 8)
        return out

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
        if fn == 40:  # (the point ahead on the map: off it the original reads past tileColToWorldCoord)
            length = f32(rng.choice((0.016, 0.05, 0.1, 0.25)))
        margins = rng.choice(((5.0, 10.0), (5.0, 10.0), (12.0, 30.0), (1.0, 2.0)))
        o.write(SCENARIO_TIME, struct.pack('<f', clock))
        o.write(FRAME_LENGTH, struct.pack('<f', length))
        o.write(MARGINS, struct.pack('<2f', *margins))
        arc = f32(rng.choice((0.0, 45.0, 90.0, rng.uniform(0, 180))))
        o.write(FIRE_ARC, struct.pack('<f', arc))
        p.probe_bm_world(length, clock, margins[0], margins[1], arc, 1)
        self.hit = rng.choice((-1, 0, 2, 5, 7))
        p.probe_bm_hit_answer(self.hit)
        ch = []
        ang = rng.choice((0.0, 0.5, 1.0, 1.57, 3.14, -2.0, rng.uniform(-3.2, 3.2)))
        if fn == 34:  # (getJumpPosition's facing of exactly 45 or -45: the frame turned -50 or 50 degrees)
            ang = rng.choice((ang, -0.87, 0.87))
        if r() < 0.6 or fn in (33, 34):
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
        jumpy = fn in JUMP_FNS or fn == 26
        ch.append((0x8b4, struct.pack('<i', rng.choice((0, 1, 1) if jumpy else (0, 0, 0, 1)))))
        ch.append((0x8af, bytes([rng.choice((0, 0, 1, 2, 4, 6, 7, 9))])))
        jets = rng.choice(((0, 0), (0, 0), (1, 1), (1, 0), (0, 1))) if fn in JUMP_FNS else (0, 0)
        ch.append((0x92c, struct.pack('<2I', *[self.fake_jet() if j else 0 for j in jets])))
        ch.append((0x948, struct.pack('<i', rng.choice((0, 1)))))
        if fn == 42:
            ch.append((0x24, struct.pack('<i', rng.choice((0, 1, 1)))))
            v = rng.choice((0.0, 0.0, 2.5, -4.0))
            ch.append((0x94, struct.pack('<3f', f32(v), f32(rng.choice((0.0, v))), 0.0)))
        x, y, z = self.position(a)
        if fn == 33 and r() < 0.4:  # (the goal within 2 degrees of its facing: the frame's j turned 45, backward)
            ahead = ang - math.pi / 4 + math.radians(rng.uniform(-1.9, 1.9))
            reach = rng.uniform(20, 300)
            ch.append((0x8b8, struct.pack('<3f', f32(x + reach * math.cos(ahead)), f32(y + reach * math.sin(ahead)), z)))
        else:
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
        n = self.jump_frames[a]
        w += [rng.choice((0, 1) if jumpy else (0, 0, 0, 1)), rng.choice((0, rng.randrange(n), n - 1)) if fn == 34 else 0]
        if jumpy and r() < 0.5:
            w[3:5] = [0, 0]  # (the actor done with the jump)
        for off, v in zip(ACTOR_FIELDS, w):
            o.u32(app + off, u32(v))
        p.probe_bm_actor(self.o2p[a], 1, (I32 * 9)(*w))
        # its jump heights, or none
        if fn == 34 and r() < 0.6:
            hs = [f32(rng.uniform(-2, 9)) for _ in range(256)]
            o.write(self.heights[a], struct.pack('<256f', *hs))
            o.u32(app + 0xe8, self.heights[a])
            p.probe_bm_heights(self.o2p[a], (ctypes.c_float * 256)(*hs), 256, self.heights[a])
        else:
            o.u32(app + 0xe8, 0)
            p.probe_bm_heights(self.o2p[a], None, 0, 0)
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
                 (0x1dcc, struct.pack('<f', f32(rng.choice((-1.0, -1.0, -2.0, 0.0, clock - 1.0, clock + 4.0)
                                                            + ((999995.0, 1.0e7) if fn == 40 else ()))))),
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
        if fn == 41:
            self.draw_mines(rng, a)
        if fn == 40:
            self.stir_cells(rng, a)
            self.place_gates(rng, a)
        if fn == 42:
            self.fill_block_list(rng, a)
        # a network game now and then
        on = kind != 'escort' and r() < (0.3 if fn in JUMP_FNS else 0.15)
        self.set_network(1 if on else 0, rng.choice((0, 1)) if on else 0)
        seed = rng.randrange(1 << 32)
        o.u32(RAND_SEED, seed)
        p.probe_mr_seed(1, seed)

    def draw_mines(self, rng, a):
        """The mines' globals and the cells about the walker: mines of either side, counts and gone-off marks."""
        o, p = self.o, self.probe
        splash, reach, damage = (f32(rng.choice(v)) for v in ((0.0, 12.0, 30.0), (0.0, 5.0, 20.0), (0.0, 25.0, 60.0)))
        o.u32(MINE_EXPLOSION, 0xffffffff)
        o.write(MINE_SPLASH_DAMAGE, struct.pack('<f', splash))
        o.write(MINE_SPLASH_RANGE, struct.pack('<f', reach))
        o.write(MINE_DAMAGE, struct.pack('<f', damage))
        p.probe_gn_mines(-1, splash, reach, damage)
        rec = o.r32(a + 0x3c)
        row, col = s32(o.r32(rec + 4)), s32(o.r32(rec + 8))
        for rr in range(row - 2, row + 3):
            for cc in range(col - 2, col + 3):
                if not (0 <= rr < self.height and 0 <= cc < self.width) or rng.random() < 0.3:
                    continue
                k = rr * self.width + cc
                w0, w1 = self.cell(k)
                w1 = (w1 & ~0x1e7f800) | (rng.choice((0, 1, 2, 3, 3)) << 11) | (rng.choice((0, 1, 2, 3, 3)) << 13) \
                    | (rng.choice((0, 0, 1, 2, 3)) << 25) | (rng.choice((0, 0, 1, 2, 3)) << 27)
                self.set_cell(k, w0, w1 & 0xffffffff)

    def stir_cells(self, rng, a):
        """The cells about the walker with random path-lock and blocked bits (crash avoidance's look ahead)."""
        rec = self.o.r32(a + 0x3c)
        row, col = s32(self.o.r32(rec + 4)), s32(self.o.r32(rec + 8))
        for rr in range(row - 2, row + 3):
            for cc in range(col - 2, col + 3):
                if not (0 <= rr < self.height and 0 <= cc < self.width) or rng.random() < 0.3:
                    continue
                k = rr * self.width + cc
                w0, w1 = self.cell(k)
                self.set_cell(k, w0, (rng.getrandbits(32) & rng.getrandbits(32) | (w1 & 0x7fff)) & 0xffffffff)

    def place_gates(self, rng, a):
        """The tiles of the pilot's paths' next three steps: now and then cleared (every cell passable, none locked:
        the closed gate is all that stands in the way) and closed gates (overlays 66, 68, 70, 72) on some."""
        o = self.o
        pilot = self.pilot_of[a]
        clear = rng.random() < 0.5
        for k in range(2):
            pa = o.r32(pilot + PILOT_PATHS + 4 * k)
            if not pa:
                continue
            cur = s32(o.r32(pa + 0x20))
            for i in range(cur, cur + 3):
                if not 0 <= i < 200:
                    continue
                tr, tc = struct.unpack('<2h', o.read(pa + 0x28 + 0x1c * i, 4))
                if not (0 <= tr < self.height and 0 <= tc < self.width):
                    continue
                w0, w1 = self.cell(tr * self.width + tc)
                if clear:
                    w0, w1 = w0 | 0x55554000, w1 & ~0xff8000
                if rng.random() < 0.4:
                    w1 = (w1 & ~0x7f) | rng.choice((66, 68, 70, 72))
                    self.count('gate placed' if i != 1 else 'gate on step 1')
                self.set_cell(tr * self.width + tc, w0 & 0xffffffff, w1 & 0xffffffff)

    def fill_block_list(self, rng, a):
        """The mech's TBlk list with 0 to 3 other walkers, standing as classes it looks at, most at its place."""
        o, p = self.o, self.probe
        out = (ctypes.c_int32 * 2)()
        p.probe_bm_block(self.o2p[a], out)
        name = f'TBlk{out[0]}'.encode()
        node = o.r32(o.r32(OBJECT_LIST))
        while node and bytes(o.read(node, 8)).rstrip(b'\0') != name:
            node = o.r32(node + 8)
        pn = p.probe_bm_find_list(name)
        if not node or not pn:
            raise Fail(f'no list {name} on one side (test bug)')
        x, y, z = self.position(a)
        listed = []
        for b in rng.sample([m for m in self.walkers if m != a], rng.randrange(0, 4)):
            listed.append((b, bytes(o.read(b + 4, 4)), bytes(o.read(b + 0x24, 4))))
            fields = [(4, struct.pack('<i', rng.choice(LIST_CLASSES))), (0x24, struct.pack('<i', rng.choice((0, 1, 1))))]
            if rng.random() < 0.75:
                fields.append((0x18, struct.pack('<3f', f32(x + rng.uniform(-6, 6)), f32(y + rng.uniform(-6, 6)), z)))
            self.write_fields(b, fields)
            self.call(QUEUE_ADD_NODE, ecx=node, args=(b,))
            p.probe_art_list_add(pn, self.o2p[b])
        self.listed = (node, pn, listed)
        self.count(f'{len(listed)} on the list')

    def empty_block_list(self):
        o = self.o
        node, pn, listed = self.listed
        obj = o.r32(node + 0xc)
        while obj:
            nxt = o.r32(obj + 0x10)
            o.u32(obj + 0x10, 0)
            obj = nxt
        o.u32(node + 0xc, 0)
        o.u32(node + 0x10, 0)
        self.probe.probe_bm_list_clear(pn)
        for b, cls, f24 in listed:
            self.write_fields(b, [(4, cls), (0x24, f24)])
        self.listed = None

    def compare_state(self, a, what):
        o, p = self.o, self.probe
        self.compare_mech(a, what)
        orders = o.r32(o.r32(a + 0x1c8) + 8)
        img = ctypes.create_string_buffer(0x24)
        p.probe_bm_orders(self.o2p[a], 0, img)
        self.check(f'{what}: its orders', bytes(o.read(orders + 4, 0x24)).hex(), img.raw[:0x24].hex())
        w = (I32 * 9)()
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
        elif fn == 34:
            v = [rng.choice((0, 0, 1, 1, -1, 2))]
            args = (cells + 0x10, u32(v[0]))
        elif fn == 35:
            x, y, z = self.position(a)
            v = [bits(f32(x + rng.uniform(-200, 200))), bits(f32(y + rng.uniform(-200, 200))), bits(z)]
            args = tuple(v)
        elif fn == 36:
            v = [rng.choice((0, 1))]
            o.write(cells, struct.pack('<3f', -7.0, -7.0, -7.0))
            args = (cells if v[0] else 0,)
        elif fn == 37:
            v = [rng.choice((0, 1)), rng.choice((0, 1))]
            o.write(cells, struct.pack('<2i', -7, -7))
            args = (cells if v[0] else 0, cells + 4 if v[1] else 0)
        words = (U64 * 12)(*[u32(x) for x in v])
        pilot = self.pilot_of[a]
        before = (s32(o.r32(pilot + 0x1db8)), s32(o.r32(pilot + 0x1dbc)))
        ans = self.call(ORIG[fn], ecx=a, args=args)
        c = p.probe_bm_call(self.o2p[a], fn, words, out)
        if fn in (29, 30, 31):
            x, y = float(o.st0()), f_of(out[0])
            if not (x == y or abs(x - y) <= 1e-5 * max(1.0, abs(x)) or (math.isnan(x) and math.isnan(y))):
                raise Fail(f'{what}: original {x!r}, port {y!r}')
        elif fn == 37:
            x, y = float(o.st0()), f_of(out[0])
            if not (x == y or abs(x - y) <= 1e-5 * max(1.0, abs(x))):
                raise Fail(f'{what}: original {x!r}, port {y!r}')
            got = struct.unpack('<2i', o.read(cells, 8))
            self.check(f'{what}: its offsets and cost', got, (s32(u32(out[1])), s32(u32(out[2]))))
        elif fn == 34:
            got = struct.unpack('<3f', o.read(cells + 0x10, 12))
            port = tuple(f_of(out[k]) for k in range(3))
            if any(not (x == y or abs(x - y) <= 1e-4 * max(1.0, abs(x))) for x, y in zip(got, port)):
                raise Fail(f'{what}: jet {v[0]}: original {got}, port {port}')
        elif fn in (20, 22, 27, 28, 32, 33, 35, 36, 40):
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
        elif fn == 36 and v[0]:
            got = struct.unpack('<3f', o.read(cells, 12))
            self.check(f'{what}: its goal', [bits(x) for x in got], [u32(out[k]) for k in range(3)])
        if fn in JUMP_FNS:
            self.count(f'{NAME[fn]} answers {c}' if fn in (33, 40) else NAME[fn])
        if fn == 41:
            self.compare_cells(what)
        if fn == 38:
            self.compare_craters(what)

    def round(self, rng, r):
        a = rng.choice(self.walkers)
        what = f'round {r}: mech {a:#x}'
        fn = rng.choice(WEIGHTS)
        self.draw(rng, a, fn)
        self.compare_state(a, f'{what}: drawn')
        self.move_call(rng, a, what, fn)
        self.compare_state(a, f'{what}: {NAME[fn]}')
        if fn == 42:
            for b, _, _ in self.listed[2]:
                self.compare_mech(b, f'{what}: walker {b:#x} on its list')
            self.empty_block_list()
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
    for (bite, obj), n in t.samples.items():
        counts[f'sample {bite:#x} asked{" by a walker" if obj in t.walkers else ""}'] = n
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    missed = [n for n in COVER.values() if n not in t.reached]
    reached = ', '.join(f'{k}: {v}' for k, v in sorted(t.reached.items()))
    finish(not missed, f'{"PASS" if not missed else "FAIL: never reached " + str(missed)}: {done} of {rounds} rounds '
                       f'({fns}); reached {reached}; {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
