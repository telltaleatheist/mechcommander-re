"""Units and lances carrying out tactical orders (MC1-203, docs/movers.md), against the original x86 in Unicorn:
Mover::handleTacticalOrder (0x00686ca0), MoverGroup::handleTacticalOrder (0x00667f40), CalcJumpGoals (0x00667a60) with
MoverGroup::calcJumpGoals (0x00667f10) and MechWarrior::addQueuedTacOrder (0x006a25e0).

    .venv/bin/python tests/differential/test_tacorders.py [worlds]

test_mover_paths.py's world (the real map, the pilots, the object map, the path manager, the groups with their movers),
the mech lists holding some of its movers. Each step: an order of each kind (codes 2 to 7 and 0x10 with its attack
kinds, the no-op codes, origins 0 to 2, packed or not, a network game or not) given to a unit or to a lance (members
in and out of range, jumping and not), or the jump goals alone, or one of the group's order functions, which this world
compares with a path manager (test_mover.py's has none). Compared: the answer, the goals, then everything the world
compares (the pilots' orders, queues and radio, the movers' +0x18c, the heaps).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402
from objtypes import GameEnded  # noqa: E402
from original import finish  # noqa: E402
from terrain import GAME_MAP, Fail, bits, f32  # noqa: E402
from test_gameobj import CLAN_LIST, IS_LIST  # noqa: E402
from test_mover import GROUP_FUNCS  # noqa: E402,F401
from warrior import PILOT_RADIO  # noqa: E402
from test_mover_paths import MoverPaths, OBJECT_CODES, ORDERS, PILOT_VEHICLE, UNSET_ORDER_BYTES  # noqa: E402

I32, U32, P, F = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_float
HANDLE_UNIT, HANDLE_GROUP, GROUP_JUMP_GOALS = 0x00686ca0, 0x00667f40, 0x00667f10
SIGNATURES = {'probe_mo_tac_order': ([P, P, I32, ctypes.POINTER(U32), P, I32, I32, ctypes.POINTER(F)], I32)}
CODES = (2, 2, 3, 3, 4, 4, 4, 5, 5, 6, 7, 0x10, 0x10, 0x10, 1, 8, 0x11, 0x12, 0x13, 0x15, 0x16, 0x17, 0x18, 0x19)
BAD_CODES = (0, 0x1a, 0x1b, 0x1f, 0x20, 0x50, -1)  # (the original's Fatal, the switch's default)

# Each function's basic blocks (the branch targets and what follows a branch), by address: all must run in the original.
BLOCKS = {
    'Mover::handleTacticalOrder': (
        0x686ca0, 0x686cb8, 0x686cc4, 0x686ccd, 0x686cd7, 0x686d16, 0x686d33, 0x686d42, 0x686d50, 0x686d62, 0x686d74,
        0x686d86, 0x686d93, 0x686dab, 0x686db3, 0x686db8, 0x686dbd, 0x686dc2, 0x686dd4, 0x686ddb, 0x686e0f, 0x686e16,
        0x686e1c, 0x686e88, 0x686e8b, 0x686e92, 0x686e9e, 0x686eac, 0x686eba, 0x686ec4, 0x686ecc, 0x686eee, 0x686f16,
        0x686f20, 0x686f2a, 0x686f33, 0x686f3c, 0x686f47, 0x686f53, 0x686f56, 0x686f5d, 0x686f8f, 0x6870b3, 0x6870c1,
        0x6871ef, 0x687209, 0x68721c),
    'MoverGroup::handleTacticalOrder': (
        0x667f40, 0x667f58, 0x667f6b, 0x667f73, 0x667f7d, 0x667fb0, 0x667fbd, 0x667fdb, 0x668005, 0x66800a, 0x668010,
        0x66805c, 0x668068, 0x668077, 0x66808f, 0x6680aa, 0x6680b0, 0x6680b6, 0x6680c4, 0x6680c8, 0x6680cd, 0x6680d9,
        0x6680eb, 0x6680f0, 0x6680f7, 0x6680f9, 0x6680fa, 0x668117, 0x66811a, 0x66812b, 0x668130, 0x66813b, 0x66814e,
        0x668196, 0x66819c, 0x6681ae, 0x6681b6, 0x6681c0, 0x6681cc, 0x6681df, 0x6681e5, 0x6681ea, 0x6681fb, 0x668202,
        0x66820b, 0x668225, 0x668227, 0x668254, 0x66825b, 0x668266, 0x668277, 0x668283, 0x66828d, 0x668296, 0x6682a8,
        0x6682bd, 0x6682c7, 0x6682d9, 0x6682e8, 0x6682f3, 0x6682fa, 0x668312, 0x668319, 0x66832e, 0x668338, 0x66834d,
        0x668356, 0x668370, 0x66837c, 0x66837f, 0x668386, 0x6683b4, 0x6684da, 0x6684e8, 0x66861f, 0x668643, 0x66864d,
        0x66866c, 0x66867f),
    'CalcJumpGoals': (
        0x667a60, 0x667b05, 0x667b1d, 0x667b23, 0x667b2c, 0x667b3b, 0x667b44, 0x667b4d, 0x667b52, 0x667b57, 0x667b5e,
        0x667b60, 0x667b95, 0x667b97, 0x667bb1, 0x667bba, 0x667bc5, 0x667bce, 0x667bd6, 0x667bea, 0x667bf6, 0x667c05,
        0x667c44, 0x667c80, 0x667cd1, 0x667ce2, 0x667cf4, 0x667cf6, 0x667cf9, 0x667cfc, 0x667d12, 0x667d31, 0x667d41,
        0x667d47, 0x667d4b, 0x667d59, 0x667d75, 0x667d7a, 0x667d7e, 0x667d83, 0x667d8f, 0x667d93, 0x667d9d, 0x667da0,
        0x667da4, 0x667db1, 0x667db7, 0x667dbb, 0x667dc9, 0x667de5, 0x667dea, 0x667dee, 0x667df3, 0x667dff, 0x667e03,
        0x667e0d, 0x667e10, 0x667e14, 0x667e26, 0x667e29, 0x667e3b, 0x667e4c, 0x667e54, 0x667e6c, 0x667e71, 0x667e75,
        0x667e7a, 0x667e82, 0x667e84, 0x667eb3, 0x667ec0, 0x667ed5, 0x667ee7, 0x667eef),
    'MechWarrior::addQueuedTacOrder': (
        0x6a25e0, 0x6a25f5, 0x6a260b, 0x6a2616, 0x6a262c, 0x6a26a6, 0x6a26b0, 0x6a26b5, 0x6a26bf, 0x6a26c9, 0x6a26d3,
        0x6a26da),
}
# Blocks no round reaches, and why.
_CAN_MOVE = ('a unit that is disabled and cannot move: canMove is 0 only for a mech with a lost leg or a vehicle that '
             'cannot move (BattleMech::canMove, GroundVehicle::canMove), and these units are plain movers: Mover::canMove is 1')
NOT_REACHED = {
    0x686d86: _CAN_MOVE, 0x686eba: _CAN_MOVE,
    0x6680f7: 'more awake members than the sort list has places: the original writes past it, tests/test_mover_bounds.cpp',
    0x667b5e: 'a tile outside the map: the check before the assert has sent that tile to the cells -2 already',
    0x667d93: 'the list walk\'s wrap to the first mech: its pointer is never 0 where the loop tests it',
    0x667e03: 'the list walk\'s wrap to the first mech: its pointer is never 0 where the loop tests it',
    0x667ee7: 'the switch\'s jump table (data)', 0x667eef: 'the switch\'s index table (data)',
}


class TacOrders(MoverPaths):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.counts = {}
        self.mover_count = (5, 13)  # (lances of six or more: the followers' places are four at most)
        self.jumped = [0, 0]
        self.reached = set()
        for blocks in BLOCKS.values():
            for at in blocks:
                self.o.uc.hook_add(UC_HOOK_CODE, lambda uc, a, n, _: self.reached.add(a), None, begin=at, end=at)

    def count(self, key):
        self.counts[key] = self.counts.get(key, 0) + 1

    def group_ops(self):
        return list(range(19))

    def world_made(self, rng, w):
        super().world_made(rng, w)
        # Some movers on the mech lists (+0x10 the next one): the cells they take are not free to jump to.
        o, p = self.o, self.probe
        chosen = rng.sample(self.mine, rng.randrange(min(len(self.mine), 2), min(len(self.mine), 5) + 1))
        halves = (chosen[:(len(chosen) + 1) // 2], chosen[(len(chosen) + 1) // 2:])
        if rng.random() < 0.5:
            halves = halves[::-1]
        self.by_list = halves
        for m in chosen:  # (+0x14 and +0x18 the cell it stands in: nothing else here sets them)
            rec = o.r32(m + 0x3c)
            if rec:
                cells = struct.pack('<2i', *self.mover_cell(m))
                o.write(rec + 0x14, cells)
                host = self.port_words(m)[1][1]  # (the port's record: its own memory, paired with the original's)
                ctypes.memmove(host + 0x18, cells, 8)  # (the port's record has an 8-byte object pointer first: +0x18, +0x1c)
        for lst, members in zip((CLAN_LIST, IS_LIST), halves):
            for k, a in enumerate(members):
                nxt = members[k + 1] if k + 1 < len(members) else 0
                self.mover_set(a, ptrs=[(0x10, nxt, self.ports[nxt] if nxt else 0)])
            o.u32(o.r32(lst) + 0xc, members[0] if members else 0)
        p.probe_go_mech_lists(*[self.ports[m[0]] if m else None for m in halves])
        self.listed = chosen
        for m in self.mine:  # (a class 4 unit's order status reads past the plain mover: the rounds make some one for a call)
            self.mover_set(m, fields=[(4, struct.pack('<i', rng.choice((2, 2, 3))))])
        p.probe_mw_object_list(1)  # (the original's world has one: a list with no objects; unpack looks targets up in it)

    def world_ending(self, rng, w):
        o, p = self.o, self.probe
        for lst in (CLAN_LIST, IS_LIST):
            o.u32(o.r32(lst) + 0xc, 0)
        p.probe_go_mech_lists(None, None)
        for a in self.listed:
            self.mover_set(a, ptrs=[(0x10, 0, 0)])
        super().world_ending(rng, w)

    def order_words(self, rng, members, focus=None):
        """An order's 0x138 bytes, the target a mover (or none: only where the original reads none)."""
        code = rng.choice(BAD_CODES) if rng.random() < 0.05 else rng.choice(CODES)
        w = lambda: rng.choice((0, 0, 1, 1, 2, 3))
        b = bytearray(0x138)
        struct.pack_into('<ffff', b, 4, f32(rng.uniform(0, 20)), f32(rng.uniform(0, 20)), 0.0, 0.0)
        struct.pack_into('<iii', b, 0x10, rng.choice((0, 1, 1)), rng.choice((0, 0, 1, 2)), code)  # (code may be -1)
        near = [self.mover_cell(m) for m in members + self.mine + 3 * self.listed if self.record_inside(m, 1)]
        for i in range(rng.choice((1, 1, 1, 3, 15))):
            if rng.random() < 0.08:  # (a tile of the nine off the map: CalcJumpGoals fills it with -2)
                R = rng.choice((0, 1, 2, 3 * self.height - 3, 3 * self.height - 2, 3 * self.height - 1, rng.randrange(3 * self.height)))
                C = rng.choice((0, 1, 2, 3 * self.width - 3, 3 * self.width - 1, rng.randrange(3 * self.width)))
                v = self.point_near(rng, R, C, 0)
                struct.pack_into('<3f', b, 0x24 + 12 * i, *(f32(x) for x in v))
                continue
            rec = self.o.r32((focus or rng.choice(self.listed)) + 0x3c) if (focus or self.listed) and (focus or rng.random() < 0.8) else 0
            if rec and self.inside(s32(self.o.r32(rec + 0x14)), s32(self.o.r32(rec + 0x18)), 8):
                R0, C0 = s32(self.o.r32(rec + 0x14)), s32(self.o.r32(rec + 0x18))
                if rng.random() < 0.5 and self.inside(R0 + 6, C0 + 6, 8) and self.inside(R0 - 6, C0 - 6, 8):  # (the window's edge cells)
                    v = (*self.center(R0 + rng.randrange(-5, 6), C0 + rng.randrange(-5, 6)), 0.0)
                else:
                    v = self.point_near(rng, R0, C0, rng.choice((0, 0, 1, 1, 2, 4, 5, 6, 7, 8)))
            elif near and rng.random() < 0.6:
                R, C = rng.choice(near)
                if self.inside(R, C, 8):
                    v = self.point_near(rng, R, C, rng.choice((0, 1, 3, 15)))
                else:
                    v = rng.choice(self.on)
            else:
                v = rng.choice(self.on)
            struct.pack_into('<3f', b, 0x24 + 12 * i, *(f32(x) for x in v))
        b[0xd8] = w()
        struct.pack_into('<7i', b, 0xe8, w(), w(), w(), w(), w(), rng.choice((0, 1, 2)), rng.randrange(-4, 4))
        struct.pack_into('<3i', b, 0x104, rng.randrange(-2, 14), w(), w())
        struct.pack_into('<3f', b, 0x110, *(f32(rng.uniform(-3000, 3000)) for _ in range(3)))
        if code in OBJECT_CODES or code in (4, 5) or rng.random() < 0.5:
            target = rng.choice(self.mine)
        else:
            target = 0
        struct.pack_into('<I', b, 0x11c, target)
        struct.pack_into('<i', b, 0x124, rng.choice((-1, 0, 1, 2)))
        b[0x129] = rng.randrange(16)
        struct.pack_into('<i', b, 0x12c, rng.getrandbits(12))
        return struct.unpack('<78I', bytes(b)), target

    def drive(self, rng):
        """Every pilot drives some mover (as test_mover_paths.py's steps do), the orders reading it."""
        o = self.o
        m = rng.choice(self.mine)
        for a in self.pilots:
            if not o.r32(a + PILOT_VEHICLE):
                self.pilot_write_pointer(a, PILOT_VEHICLE, m, self.ports[m])

    def mover_state(self, rng, m):
        """What the orders read of a mover: its class (2 a mech, 3 a vehicle), its place in the lance's delays."""
        self.mover_set(m, fields=[(0x18c, struct.pack('<i', rng.choice((-1, -1, -1, 0, 1, 2, -2))))])

    def goals_buffer(self, rng):
        o = self.o
        vals = [f32(rng.uniform(-5, 5)) for _ in range(36)]
        at = o.alloc(144)
        o.write(at, struct.pack('<36f', *vals))
        return at, (F * 36)(*vals)

    def bridges(self, rng, wp):
        """Some of the nine tiles about the goal made bridges (put back by restore): CalcJumpGoals reads their sides."""
        o, p = self.o, self.probe
        R, C = self.cell_of(wp[0], wp[1])
        tiles = []
        if rng.random() < 0.5 and 1 <= R // 3 < self.height - 1 and 1 <= C // 3 < self.width - 1:
            for dr in (-1, 0, 1):
                for dc in (-1, 0, 1):
                    if rng.random() < 0.4:
                        r, c = R // 3 + dr, C // 3 + dc
                        at = o.r32(self.gm) + 8 * (r * self.width + c) + 4
                        was = o.r32(at)
                        word = (was & ~0x7f) | rng.choice((37, 38, 39, 40, 55, 56, 57, 58, 1))
                        o.u32(at, word)
                        p.probe_sh_set_cell(r * self.width + c, word)
                        tiles.append((r * self.width + c, at, was))
        return tiles

    def restore(self, tiles):
        for index, at, word in reversed(tiles):
            self.o.u32(at, word)
            self.probe.probe_sh_set_cell(index, word)

    def queue_state(self, rng, pilots):
        """What addQueuedTacOrder reads of a pilot: its queue's count (full now and then), the player's order under way."""
        for a in pilots:
            if rng.random() < 0.5:
                self.pilot_write(a, 0xd80, bytes([rng.choice((0, 0, 0, 1, 15, 16, rng.randrange(17)))]))
            if rng.random() < 0.5:
                self.pilot_write(a, 0xd74, struct.pack('<i', rng.choice((0, 1, 1, 2))))
            if rng.random() < 0.5:
                self.pilot_write(a, 0x960, struct.pack('<i', rng.choice((0, 0, 1))))

    def outcome(self, w, eax, got):
        """The answers and the reports (Assert and Fatal alike: the original's said and gone on from, or its Fatal)."""
        o = self.o
        if eax is None:
            self.check(f'{w}: answer after a Fatal', 1, got)
        else:
            self.check(f'{w}: answer', s32(eax & 0xffffffff), got)
        text = ctypes.create_string_buffer(512)
        n = self.probe.probe_ar_fatals(text)
        said = len(self.asserts) + len(self.orig_fatals)
        self.check(f'{w}: reports ({self.asserts}, {text.value!r})', said, n)
        if said:
            self.count('Assert' if self.asserts else 'Fatal')
        self.asserts.clear()
        self.orig_fatals.clear()

    def original(self, addr, ecx, args):
        try:
            return self.call(addr, ecx=ecx, args=args)
        except GameEnded:
            return None

    def classes(self, rng, movers):
        """Some of the movers made another class for a call (4, 8 or the like: the orders and the mech lists read it)."""
        was = []
        for m in movers:
            if rng.random() < 0.3:
                was.append((m, self.o.read(m + 4, 4)))
                self.mover_set(m, fields=[(4, struct.pack('<i', rng.choice((4, 4, 8, 3, 2, 9, 0x10))))])
        return was

    def classes_back(self, was):
        for m, data in reversed(was):  # (a mover named twice: the first's class last)
            self.mover_set(m, fields=[(4, data)])

    def unit_round(self, rng, w):
        o, p = self.o, self.probe
        m = rng.choice([x for x in self.mine if o.r32(x + 0x124)] or [0])
        if not m:
            return
        self.drive(rng)
        self.mover_state(rng, m)
        words, target = self.order_words(rng, [m])
        priority, pack = rng.choice((0, 1, 5, -3)), rng.choice((0, 0, 1))
        code = s32(words[6])
        self.count(f'unit code {code:#x}')

        self.queue_state(rng, [o.r32(m + 0x124)])
        if not o.r32(o.r32(m + 0x124) + PILOT_RADIO) and rng.random() < 0.6:
            self.give_radio(o.r32(m + 0x124))  # (the messages it is told are kept: compared with the pilot)
        if rng.random() < 0.4:  # (a jump's range is 0 for these units: only a goal where it stands is in reach)
            words = list(words)
            words[9:12] = struct.unpack('<3I', o.read(m + 0x18, 12))
        tiles = self.bridges(rng, struct.unpack('<3f', struct.pack('<3I', *words[9:12])))
        swapped = self.classes(rng, [target] if target else [])

        def both():
            eax = self.original(HANDLE_UNIT, m, (*(x & 0xffffffff for x in words), priority & 0xffffffff, pack))
            got = p.probe_mo_tac_order(self.ports[m], None, 0, (U32 * 78)(*(x & 0xffffffff for x in words)),
                                       self.ports[target] if target else None, priority, pack, None)
            return eax, got
        eax, got = self.with_network(rng, both)
        self.restore(tiles)
        self.classes_back(swapped)
        self.outcome(w, eax, got)

    def group_round_tac(self, rng, w):
        o, p = self.o, self.probe
        g = rng.choice(self.groups)
        n = s32(o.r32(g + 8))
        members = [o.r32(g + 0xc + 4 * i) for i in range(max(0, min(n, 12)))]
        if any(not o.r32(x + 0x124) for x in members) or n > 12 or n < 0:
            return
        self.drive(rng)
        for m in members:
            self.mover_state(rng, m)
        words, target = self.order_words(rng, members)
        priority, pack = rng.choice((0, 1, 5)), rng.choice((0, 0, 1))
        code = s32(words[6])
        jump = code in (4, 5) or code == 0x10 and words[0xfc // 4] == 1
        buf = self.goals_buffer(rng) if rng.random() < 0.5 else (0, None)
        self.count(f'lance code {code:#x}{" goals" if buf[0] else ""}')
        self.info = f'code {code:#x} origin {words[5]} pack {pack} unit {words[4]} n {n} attack {words[0xfc // 4]}'
        self.queue_state(rng, [o.r32(x + 0x124) for x in members])
        tiles = self.bridges(rng, struct.unpack('<3f', struct.pack('<3I', *words[9:12]))) if jump else []
        swapped = self.classes(rng, self.listed + ([target] if target else []))

        def both():
            eax = self.original(HANDLE_GROUP, g, (*(x & 0xffffffff for x in words), priority & 0xffffffff, buf[0], pack))
            got = p.probe_mo_tac_order(None, self.o2p[g], 1, (U32 * 78)(*(x & 0xffffffff for x in words)),
                                       self.ports[target] if target else None, priority, pack, buf[1])
            return eax, got
        eax, got = self.with_network(rng, both)
        self.restore(tiles)
        self.classes_back(swapped)
        self.outcome(w, eax, got)
        if buf[0] and eax is not None:
            self.check(f'{w}: goals', struct.unpack('<36f', o.read(buf[0], 144)), tuple(buf[1]))
        self.jumped[jump] += 1

    def jump_round(self, rng, w):
        o, p = self.o, self.probe
        g = rng.choice(self.groups)
        words, target = self.order_words(rng, [], rng.choice([m for h in self.by_list for m in h[:1]] or [None]) if rng.random() < 0.5 else None)
        at, host = self.goals_buffer(rng)
        ignore = target if rng.random() < 0.5 else 0
        tiles = self.bridges(rng, struct.unpack('<3f', struct.pack('<3I', *words[9:12])))
        swapped = self.classes(rng, self.listed)
        eax = self.call(GROUP_JUMP_GOALS, ecx=g, args=(words[9], words[10], words[11], at, ignore))
        got = p.probe_mo_tac_order(None, self.o2p[g], 2, (U32 * 78)(*words), self.ports[ignore] if ignore else None,
                                   0, 0, host)
        self.restore(tiles)
        self.classes_back(swapped)
        self.check(f'{w}: jumpers', s32(eax & 0xffffffff), got)
        self.check(f'{w}: goals', struct.unpack('<36f', o.read(at, 144)), tuple(host))
        self.count('jump goals')

    def step(self, rng, what):
        kind = rng.choice(('unit', 'unit', 'lance', 'lance', 'lance', 'jump', 'group_op', 'group_op'))
        w = f'{what} {kind}'
        if kind == 'unit':
            self.unit_round(rng, w)
        elif kind == 'lance':
            self.group_round_tac(rng, w)
        elif kind == 'jump':
            self.jump_round(rng, w)
        else:
            self.drive(rng)
            self.group_round(rng, rng.choice(self.mine), w)
            self.count('group op')
        for a in self.pilots_made:
            self.carry_unset_order_bytes(a)
            # (a queued order that ran: the player's order kept the bytes the original's stack held, as test_mover_paths's)
            self.carry_order_bytes(a, ORDERS[1], UNSET_ORDER_BYTES[:3])
        self.compare_everything(f'{w} {getattr(self, "info", "")}')
        self.info = ''


def main():
    worlds = int(sys.argv[1]) if len(sys.argv) > 1 else 100
    rng = random.Random(20301)
    t = TacOrders()
    t.own_world = True
    name = 'Achilles'
    try:
        if t.load(name) != 0:
            raise Fail(f'{name}: the map did not load')
        gm = t.o.r32(GAME_MAP)
        t.gm, t.height, t.width = gm, s32(t.o.r32(gm + 4)), s32(t.o.r32(gm + 8))
        t.anywhere, _ = t.points(rng, 40)
        t.map_name = name
        t.make_move_map(rng)
        for _ in range(worlds):
            t.world(rng, 60)
        t.drop_move_map()
        t.unload(name)
        t.probe.probe_mo_unhook()
        t.probe.probe_tm_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    counts = ', '.join(f'{k} {n}' for k, n in sorted(t.counts.items()))
    missed = [f'{n} {a:#x}' for n, blocks in BLOCKS.items() for a in blocks
              if a not in t.reached and a not in NOT_REACHED]
    if missed:
        finish(False, f'NOT REACHED {missed}')
    finish(True, f'ok: {worlds} worlds ({counts}; lances jumping {t.jumped[1]}, not {t.jumped[0]}), '
                 f'{t.fatals} Fatal reports, {t.compared_heaps} heap comparisons: as the original')


if __name__ == '__main__':
    main()
