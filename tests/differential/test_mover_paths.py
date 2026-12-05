"""Mover's move goals, paths and path locks (MC1-88) against the original in Unicorn.

On test_mover.py's worlds (the teams, the commander, the pilots, the groups and 1 to 8 movers), each world adds
the real object map with the movers on it, the overlay weights, the pilots' paths (MovePaths in systemHeap, on
both sides), their goals and orders, and the groups' movers; then each step calls one of the functions on both
sides and compares the movers, the pilots, the heaps, the map's cells (the lock bits) and goalMap.

The arguments are kept where the original stays inside its memory: the cells it reads or locks on the map, a
mover's own cell and its neighbors on it, the walks of calcOffsetMoveGoal (to as far past start as goal is from
it) and calcMoveGoal's 13 by 13 tiles inside it; at most ten locked steps (pathLockList's room); a pilot whenever
the original reads one. The port's guards past those are tests/test_mover_bounds.cpp's. docs/movers.md.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32  # noqa: E402
from objtypes import GameEnded  # noqa: E402
from original import finish  # noqa: E402
from terrain import GAME_MAP, Fail, bits, f32  # noqa: E402
from test_gameobj import OBJECT_MAP, close  # noqa: E402
from test_move import (CFLTCVT_INIT, MPWU, OM_ADD, OM_DELETE, OM_DESTROY, OM_INIT, OM_NEW, OM_REMOVE,  # noqa: E402
                       PATH_DELETE, PATH_NEW, PATH_SIZE, SIGNATURES as MOVE_SIGNATURES, WEIGHT_INDEX, WEIGHT_TABLE,
                       WUPM)
from test_mover import Movers  # noqa: E402
from test_movemap import (CELL_DISTANCE, CLEAR_BRIDGE, DEBUG_TYPE, DOOR_STATE, FINDING_ESCAPE,  # noqa: E402
                          GET_PATH_COST, GOAL_IS_DOOR, GLOBAL_MOVE_MAP, JUMP_ON_BLOCKED, MAX_HPRIME, MM_DELETE,
                          MM_DESTROY, MM_INIT, MM_NEW, MM_SIZE, MOVING, NODE, OPEN_LIST, PQ_DESTROY, RAM,
                          SIGNATURES as MM_SIGNATURES, args)
from test_teams import COMPONENT_COUNT, COMPONENTS  # noqa: E402

I32, U32, U64, F, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_uint64, ctypes.c_float, ctypes.c_void_p, \
    ctypes.c_char_p
PI32 = ctypes.POINTER(I32)
SIGNATURES = {
    'probe_mo_pilot_target': ([P, P], None), 'probe_mo_pilot_home': ([P, I32], None),
    'probe_mo_pilot_path': ([P, P], None), 'probe_mo_pilot_clear': ([], None), 'probe_mo_path_hooks': ([], None),
    'probe_mo_path_find_map': ([P], None), 'probe_mo_sector_dim': ([I32], None),
    'probe_mo_goal_map': ([PI32], None), 'probe_mo_set_goal_map': ([PI32], None),
    'probe_mo_simple_range': ([I32], None), 'probe_mo_group_movers': ([P, I32, ctypes.POINTER(P)], None),
    'probe_mo_debug_take': ([S, S, I32], I32), 'probe_mc_list': ([], P),
}
GET_MOVE_PATH, ON_HOME_TEAM, PAUSE_PATH = 0x006a3700, 0x006a2b50, 0x006a3520
PATH_FIND_MAP, SIMPLE_RANGE = 0x007e36f0, 7  # (SimpleMovePathRange, 0x0079482c, as the exe holds it)
MM_GLOBALS = (CLEAR_BRIDGE, JUMP_ON_BLOCKED, FINDING_ESCAPE, DEBUG_TYPE, GOAL_IS_DOOR, MAX_HPRIME)
GOAL_MAP, GOAL_CELLS = 0x007de670, 39 * 39
# The slots (as test_mover's SPEC: arguments, answer).
PATH_SPEC = {
    0x20c: ('iiiii', 'i'), 0x210: ('iiiiii', None), 0x214: ('iiiii', 'i'), 0x218: ('i', None),
    0x21c: ('ir', 'i'), 0x220: ('ii', 'i'), 0x224: ('ir', 'i'), 0x22c: ('', None), 0x238: ('', 'i'),
    0x2c0: ('i', 'f'),
}
CLASSES = (4, 8, 9)  # (2's and 3's slots reach the mechs' and vehicles' own, not ported here)
MAX_LOCKS = 10


def u(v):
    return v & 0xffffffff


class MoverPaths(Movers):
    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for name, (a, res) in {**MOVE_SIGNATURES, **MM_SIGNATURES, **SIGNATURES}.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = a, res
        self.spec = {**self.spec, **PATH_SPEC}
        # The original's float formatting (updateObject's assert text) set up, as the CRT's startup does.
        self.call(CFLTCVT_INIT)
        # The pilots' functions the movers call: their paths, home team and pausePath (logged), by pilot.
        self.pilot_paths, self.home = {}, {}
        o.stub_function(GET_MOVE_PATH, lambda o: self.pilot_paths.get(o.ecx, 0), 0)
        o.stub_function(ON_HOME_TEAM, lambda o: self.home.get(o.ecx, 0), 0)
        o.stub_function(PAUSE_PATH, lambda o: self.log.append((40, o.ecx)), 0)
        # getPathCost (the long-range map's, an escape's goal cells): a table's answers, the areas logged.
        rng = random.Random(8801)
        self.costs, self.orig_cost_calls = [rng.choice((0, 0, -1, rng.randrange(1, 60))) for _ in range(64)], []
        o.stub_function(GET_PATH_COST, self.path_cost, 8)
        p.probe_mm_setup((I32 * 64)(*self.costs), 64)
        p.probe_mo_path_hooks()
        # The components' long ranges (weapon.range[3], +0x74), on both sides' lists (test_teams made them).
        rng = random.Random(8802)
        table, port = o.r32(COMPONENTS), p.probe_mc_list()
        for i in range(COMPONENT_COUNT):
            v = struct.pack('<f', f32(rng.choice((0.0, rng.uniform(30, 900), rng.uniform(30, 900)))))
            o.write(table + 0x84 * i + 0x74, v)
            ctypes.memmove(port + 0x84 * i + 0x74, v, 4)
        self.gm = self.height = self.width = 0  # (the map's, once loaded: main)
        self.objmap, self.fake_objmap, self.paths = 0, o.r32(OBJECT_MAP), []
        self.path_calls = {}
        self.mm = self.mm_port = self.gmm = 0
        self.answers = {}

    def path_cost(self, o):
        a, b = s32(o.arg(0)), s32(o.arg(1))
        self.orig_cost_calls += [a, b]
        return u(self.costs[(u(a) * 7 + u(b) * 13) % len(self.costs)])

    # PathFindMap and the long-range map (main makes them once, as Scenario::init does).
    def make_move_map(self, rng):
        o, p = self.o, self.probe
        H, W = self.height, self.width
        # GlobalMoveMap: its areas (an escape's goal cells) and its sectors' side (the long path's block).
        areas = bytes(rng.choice((0xff, rng.randrange(40), rng.randrange(40))) for _ in range(H * W))
        g, ga = o.alloc(0x40), o.alloc(len(areas) + 4)
        o.write(g, bytes(0x40))
        o.write(ga, areas)
        o.u32(g + 8, H)
        o.u32(g + 0xc, W)
        o.u32(g + 0x2c, ga)
        self.saved_gmm, self.gmm = o.r32(GLOBAL_MOVE_MAP), g
        o.u32(GLOBAL_MOVE_MAP, g)
        self.areas = ctypes.create_string_buffer(areas, len(areas))
        p.probe_mv_global(1, H, W, 1, ctypes.cast(self.areas, P))
        self.set_sector(12)
        # The MoveMap, as Scenario::init makes it: init(15, 15), its nodes' costs what earlier searches left.
        self.mm = self.call(MM_NEW, args=(MM_SIZE,)) & 0xffffffff
        self.mm_port = p.probe_mm_new()
        self.check('the MoveMap\'s block', self.mm, p.probe_mm_block(self.mm_port))
        ctor = [0] * 34
        ctor[16:18] = [u(-1)] * 2
        ctor[21:26] = [u(-1)] * 5
        ctor[26:29] = [0xc97423f0] * 3
        ctor[29], ctor[31] = 1, 8
        o.write(self.mm, struct.pack('<34I', *ctor))
        self.call(MM_INIT, ecx=self.mm, args=(15, 15))
        p.probe_mm(0, self.mm_port, None, args([15, 15]), (U64 * 8)(), None)
        self.seed_costs(rng)
        o.u32(PATH_FIND_MAP, self.mm)
        p.probe_mo_path_find_map(self.mm_port)
        self.compare_move_map('the MoveMap made')

    def seed_costs(self, rng):
        """The nodes' costs positive, as test_movemap's seed_costs (a block's cells off the map keep them; a
        negative one makes propogateCost recurse without end on both sides: docs/pathfinding.md)."""
        o = self.o
        nodes, n = o.r32(self.mm + 0x30), s32(o.r32(self.mm + 0x18)) * s32(o.r32(self.mm + 0x1c))
        raw = bytearray(o.read(nodes, n * NODE))
        for j in range(n):
            struct.pack_into('<i', raw, j * NODE, rng.choice((rng.randrange(1, 100), 10000, 20000,
                                                              rng.randrange(1, 15000))))
        self.write_both(nodes, self.probe.probe_mo_heap_at(self.sys_port, nodes), bytes(raw))

    def set_sector(self, dim):
        self.sector = dim
        self.o.u32(self.gmm + 0x10, dim)
        self.probe.probe_mo_sector_dim(dim)

    def drop_move_map(self):
        o, p = self.o, self.probe
        self.call(MM_DESTROY, ecx=self.mm)
        self.call(MM_DELETE, args=(self.mm,))
        p.probe_mm(16, self.mm_port, None, args([]), (U64 * 8)(), None)
        p.probe_mm_delete(self.mm_port)
        ol = o.r32(OPEN_LIST)
        if ol:
            self.call(PQ_DESTROY, ecx=ol)
            o.u32(OPEN_LIST, 0)
        p.probe_mm_drop_open_list()
        o.u32(PATH_FIND_MAP, 0)
        p.probe_mo_path_find_map(None)
        o.u32(GLOBAL_MOVE_MAP, self.saved_gmm)
        p.probe_mv_global(0, 0, 0, 0, None)
        self.mm = self.mm_port = 0
        self.compare_move_map('the MoveMap let go')

    def set_globals(self, m, flags):
        """MovingObject (the mover), no RamObject, and the module's six flags, on both sides."""
        o = self.o
        o.u32(MOVING, m)
        o.u32(RAM, 0)
        for addr, v in zip(MM_GLOBALS, flags):
            o.u32(addr, u(v))
        self.probe.probe_mm_set_globals(self.ports[m] if m else None, None, (I32 * 6)(*flags))

    # Places.
    def cell_size(self):
        return self.mpv() / 3

    def center(self, R, C):
        """A movement cell's middle (R, C counted from the map's top left)."""
        h, cs = self.half(), self.cell_size()
        return f32((C + 0.5) * cs - h), f32(h - (R + 0.5) * cs)

    def inside(self, R, C, margin):
        """Whether movement cell (R, C)'s tile is margin tiles or more inside the map."""
        r, c = R // 3, C // 3
        return margin <= r < self.height - margin and margin <= c < self.width - margin

    def cell_of(self, x, y):
        """The movement cell under (x, y) (as worldToMapPos, away from the cells' edges)."""
        h, cs = self.half(), self.cell_size()
        return int((h - y) // cs), int((x + h) // cs)

    def mover_cell(self, m):
        x, y = struct.unpack('<2f', self.o.read(m + 0x18, 8))
        return self.cell_of(x, y)

    def point_near(self, rng, R, C, reach):
        """A point in a movement cell within reach cells of (R, C) (anywhere in it, not only its middle)."""
        R2, C2 = R + rng.randrange(-reach, reach + 1), C + rng.randrange(-reach, reach + 1)
        x, y = self.center(R2, C2)
        cs = self.cell_size()
        return f32(x + rng.uniform(-0.45, 0.45) * cs), f32(y + rng.uniform(-0.45, 0.45) * cs), \
            f32(rng.uniform(0, 300))

    def tile_word1(self, row, col):
        return self.o.r32(self.o.r32(self.gm) + 8 * (row * self.width + col) + 4)

    def own_cell_locked(self, m):
        rec = self.o.r32(m + 0x3c)
        row, col, cr, cc = (s32(self.o.r32(rec + k)) for k in (4, 8, 0xc, 0x10))
        return (self.tile_word1(row, col) >> (15 + cr * 3 + cc)) & 1

    def record_inside(self, m, margin):
        """The mover's objPosition record names a tile margin tiles inside the map (0 when it has none)."""
        rec = self.o.r32(m + 0x3c)
        if not rec:
            return False
        row, col = s32(self.o.r32(rec + 4)), s32(self.o.r32(rec + 8))
        return margin <= row < self.height - margin and margin <= col < self.width - margin

    # The world.
    def world_made(self, rng, w):
        o, p = self.o, self.probe
        self.weights(rng)
        for m in self.mine:
            self.mover_fields(rng, m, place=True)
        for a in self.pilots:
            self.pilot_fields(rng, a)
        self.make_object_map(rng, w)
        self.make_paths(rng, w)
        # The groups' movers (each mover's group the last that lists it).
        for g in self.groups:
            n = rng.randrange(0, min(len(self.mine), 12) + 1)
            movers = rng.sample(self.mine, n)
            o.u32(g + 8, n)
            for i, m in enumerate(movers):
                o.u32(g + 0xc + 4 * i, m)
                self.mover_set(m, ptrs=[(0x188, g, self.o2p[g])])
            p.probe_mo_group_movers(self.o2p[g], n, (P * max(n, 1))(*[self.ports[m] for m in movers]))
        self.compare_everything(f'{w}: paths made')

    def weights(self, rng):
        o, p = self.o, self.probe
        index = [rng.randrange(0, 0x2a3 - 9) for _ in range(75)]
        table = [rng.choice((0, 0, rng.randrange(-5, 3000), 20000)) for _ in range(5 * 0x2a3)]
        o.write(WEIGHT_INDEX, struct.pack('<75i', *index))
        o.write(WEIGHT_TABLE, struct.pack(f'<{len(table)}i', *table))
        mpwu, wupm = (struct.unpack('<f', o.read(a, 4))[0] for a in (MPWU, WUPM))
        p.probe_mv_world(mpwu, wupm, (I32 * 75)(*index), (I32 * len(table))(*table))

    def mover_fields(self, rng, m, place=False):
        """The fields the path functions read: its class, speed, weight class, lock radii, ranges, long-range
        weapon, pilot (and, when placed, where it stands: mostly well inside the map)."""
        o = self.o
        total = sum(o.read(m + 0x118, 3)) if o.r32(m + 0x114) else 0
        weapon = rng.randrange(total) if total and rng.random() < 0.7 else 0xff
        fields = [
            (0x4, struct.pack('<i', rng.choice(CLASSES))),
            (0x13c, struct.pack('<f', f32(rng.choice((0.0, rng.uniform(0, 300)))))),
            (0x140, bytes([weapon])),
            (0x14c, struct.pack('<f', f32(rng.uniform(0, 600)))),
            (0x178, struct.pack('<f', f32(rng.choice((0.0, rng.uniform(5, 40), rng.uniform(5, 40)))))),
            (0x7d8, struct.pack('<ii', rng.choice((1, 3, 3, 5)), rng.randrange(0, MAX_LOCKS + 1))),
            (0x888, struct.pack('<i', rng.randrange(5))),
        ]
        if place:
            if rng.random() < 0.85:
                R = rng.randrange(14 * 3, (self.height - 14) * 3)
                C = rng.randrange(14 * 3, (self.width - 14) * 3)
            else:
                R, C = rng.randrange(3, (self.height - 1) * 3), rng.randrange(3, (self.width - 1) * 3)
            x, y = self.center(R, C)
            fields.append((0x18, struct.pack('<3f', x, y, f32(rng.uniform(0, 300)))))
        ptrs = []
        if rng.random() < 0.85:
            a = rng.choice(self.pilots)
            ptrs.append((0x124, a, self.o2p[a]))
        else:
            ptrs.append((0x124, 0, 0))
        self.mover_set(m, fields, ptrs)

    def pilot_fields(self, rng, a):
        """A pilot's order, attack range and ranges, its goal and the lock flag (+0x1dc4), on both sides."""
        x, y, z = self.point_near(rng, rng.randrange(self.height * 3), rng.randrange(self.width * 3), 0)
        for off, data in (
                (0x964, struct.pack('<i', rng.choice((0x10, 0x10, 10, 0x13, 0)))),
                (0xa4c, struct.pack('<i', rng.choice((0, 1, 2, 3, -5, rng.randrange(-10, 10))))),
                (0x1e14, struct.pack('<f', f32(rng.choice((-1.0, 0.0, -5.0, rng.uniform(10, 600),
                                                           rng.uniform(10, 600)))))),
                (0x1dc4, struct.pack('<f', f32(rng.choice((-1.0, -2.0, 0.0, 5.0))))),
                (0xe83, bytes([rng.choice((0, 1, 1))])),
                (0xe90, struct.pack('<3f', x, y, z))):
            self.write_both(a + off, self.o2p[a] + off, data)
        t = rng.choice(self.mine + [0, 0])
        self.last_target[a] = t
        self.probe.probe_mo_pilot_target(self.o2p[a], self.ports[t] if t else None)
        home = rng.choice((0, 1))
        self.home[a] = home
        self.probe.probe_mo_pilot_home(self.o2p[a], home)

    def make_object_map(self, rng, w):
        o, p = self.o, self.probe
        a = self.call(OM_NEW, args=(0x10,)) & 0xffffffff
        c = p.probe_mv_objmap(0, None, 0, 0) & 0xffffffff
        self.check(f'{w}: the object map\'s block', a, c)
        self.zero_slack(self.sys_orig, a, 0x10)  # (what an earlier world's group left there: the original's vtable)
        self.call(OM_INIT, ecx=a, args=(self.gm,))
        o.u32(OBJECT_MAP, a)
        self.objmap = a
        for m in self.mine:
            R, C = self.mover_cell(m)
            if not self.inside(R, C, 1):
                continue
            self.call(OM_ADD, ecx=a, args=(m,))
            p.probe_mv_objmap(1, self.ports[m], 0, 0)
            rec = o.r32(m + 0x3c)
            _, words = self.port_words(m)
            self.pair(rec, words[1])
            self.zero_slack(self.sys_orig, rec, 0x24)

    def make_paths(self, rng, w):
        o, p = self.o, self.probe
        self.paths, self.pilot_paths = [], {}
        for pilot in self.pilots:
            if rng.random() < 0.25:
                p.probe_mo_pilot_path(self.o2p[pilot], None)
                continue
            a = self.call(PATH_NEW, args=(PATH_SIZE,)) & 0xffffffff
            c = p.probe_mv_path_new()
            self.check(f'{w}: a path\'s block', a, p.probe_mv_address(c))
            self.zero_slack(self.sys_orig, a, PATH_SIZE)
            self.paths.append((a, c))
            self.write_path(rng, a, c)
            self.pilot_paths[pilot] = a
            p.probe_mo_pilot_path(self.o2p[pilot], c)

    def write_path(self, rng, a, c):
        """A path of steps cell to cell on the map (a walk from a random cell), its current step among them."""
        n = rng.choice((0, 1, 2, 5, rng.randrange(1, 40), rng.randrange(1, 200)))
        R, C = rng.randrange(self.height * 3), rng.randrange(self.width * 3)
        steps = []
        for _ in range(200):
            steps.append(struct.pack('<4hf3fb3B', R // 3, C // 3, R % 3, C % 3, f32(rng.uniform(0, 5000)),
                                     *(f32(rng.uniform(-9000, 9000)) for _ in range(3)), rng.randrange(8),
                                     *rng.randbytes(3)))
            R = min(max(R + rng.randrange(-1, 2), 0), self.height * 3 - 1)
            C = min(max(C + rng.randrange(-1, 2), 0), self.width * 3 - 1)
        nswnp = rng.choice((n, n, rng.randrange(n + 1)))
        cur = rng.choice((0, 0, rng.randrange(max(n, 1)), max(n - 1, 0)))
        head = struct.pack('<6f4i', *(f32(rng.uniform(-9000, 9000)) for _ in range(6)), n, nswnp, cur,
                           rng.randrange(-5, 900))
        data = head + b''.join(steps) + struct.pack('<2i', 0, -1)
        self.write_both(a, c, data)

    def world_ending(self, rng, w):
        o, p = self.o, self.probe
        # (the harness stands in for removeObject, as the fake map's: the real one here, for the real map)
        stand_in = o.stubs.pop(OM_REMOVE)
        try:
            for m in self.mine:
                rec = o.r32(m + 0x3c)
                if rec:
                    self.call(OM_REMOVE, ecx=self.objmap, args=(m,))
                    p.probe_mv_objmap(3, self.ports[m], 0, 0)
                    self.unpair(rec)
        finally:
            o.stubs[OM_REMOVE] = stand_in
        self.call(OM_DESTROY, ecx=self.objmap)
        self.call(OM_DELETE, args=(self.objmap,))
        p.probe_mv_objmap(6, None, 0, 0)
        o.u32(OBJECT_MAP, self.fake_objmap)
        self.objmap = 0
        for g in self.groups:
            o.u32(g + 8, 0)
            p.probe_mo_group_movers(self.o2p[g], 0, (P * 1)())
        for m in self.mine:
            self.mover_set(m, ptrs=[(0x188, 0, 0)])
        for a, c in self.paths:
            self.call(PATH_DELETE, args=(a,))
            p.probe_mv_path_delete(c)
        self.paths, self.pilot_paths, self.home = [], {}, {}
        for a in self.pilots:
            self.last_target.pop(a, None)
        p.probe_mo_pilot_clear()
        self.compare_everything(f'{w}: paths let go')

    def unpair(self, orig):
        port = self.o2p.pop(orig, None)
        if port is not None:
            self.p2o.pop(port, None)

    # Comparing.
    def compare_memory(self, what):
        o = self.o
        saved = self.system_masks
        masks = list(saved)
        for m in self.mine:
            rec = o.r32(m + 0x3c)
            if rec:
                masks.append((rec + 0x14, 8))  # (mapCellRow and Col: what the block held until updateObject)
        # The open list's entries past its items: no search reads or writes them (test_movemap's).
        ol = o.r32(OPEN_LIST)
        if ol and o.r32(ol):
            pq, size, count = o.r32(ol), s32(o.r32(ol + 4)), s32(o.r32(ol + 8))
            if 0 <= count < size:
                masks.append((pq + 16 * (count + 1), 16 * (size - count)))
        self.system_masks = masks
        try:
            super().compare_memory(what)
        finally:
            self.system_masks = saved

    def compare_everything(self, what):
        super().compare_everything(what)
        o, p = self.o, self.probe
        cells = self.height * self.width
        orig, port = o.read(o.r32(self.gm), cells * 8), ctypes.string_at(p.probe_smap_cells(), cells * 8)
        if orig != port:
            k = next(i for i in range(cells * 8) if orig[i] != port[i]) // 8
            raise Fail(f'{what}: cell {k} (row {k // self.width}, column {k % self.width}): original '
                       f'{orig[k * 8:k * 8 + 8].hex()}, port {port[k * 8:k * 8 + 8].hex()}')
        a = struct.unpack(f'<{GOAL_CELLS}i', o.read(GOAL_MAP, 4 * GOAL_CELLS))
        out = (I32 * GOAL_CELLS)()
        p.probe_mo_goal_map(out)
        if list(a) != list(out):
            k = next(i for i in range(GOAL_CELLS) if a[i] != out[i])
            raise Fail(f'{what}: goalMap[{k // 39}][{k % 39}]: original {a[k]}, port {out[k]}')
        self.compare_fatals(what)
        self.compare_move_map(what)

    def compare_move_map(self, what):
        """getPathCost's calls, the pathfinder's globals and tables (the MoveMap and its nodes are in systemHeap,
        compared with it)."""
        o, p = self.o, self.probe
        n = (ctypes.c_int64 * 4096)()
        k = p.probe_mm_cost_calls(n, 4096)
        self.check(f'{what}: getPathCost\'s calls', self.orig_cost_calls, list(n[:k]))
        self.orig_cost_calls = []
        out, dist, door = (I32 * 8)(), (U32 * 104)(), (ctypes.c_uint8 * 0x400)()
        p.probe_mm_globals(out, dist, door)
        ol = o.r32(OPEN_LIST)
        orig = [s32(o.r32(a)) for a in MM_GLOBALS] + ([s32(o.r32(ol + 8)), s32(o.r32(ol + 4))] if ol else [-1, -1])
        self.check(f'{what}: the pathfinder\'s globals and the open list\'s count and size', orig, list(out))
        self.check(f'{what}: cellShiftDistance', list(struct.unpack('<104I', o.read(CELL_DISTANCE, 416))), list(dist))
        self.check(f'{what}: doorCellState', o.read(DOOR_STATE, 0x400), bytes(door))

    # The calls.
    def call_words(self, m, slot, stack, words, what):
        """A slot called on both sides: the original with stack words, the port's probe with words; (eax, out)."""
        o = self.o
        func = o.r32(o.r32(m) + slot)
        try:
            eax = o.call(func, ecx=m, stack_args=tuple(u(x) for x in stack))
        except Exception as e:
            raise Fail(f'{what}: slot {slot:#x}: the original stopped: {e}') from e
        out = (U64 * 16)()
        if not self.slot_call(self.ports[m], slot, (U64 * 16)(*[x & 0xffffffffffffffff for x in words]), out):
            raise Fail(f'{what}: the probe has no slot {slot:#x}')
        self.check(f'{what}: slot {slot:#x}\'s answer', s32(eax), s32(out[0]))
        self.path_calls[slot] = self.path_calls.get(slot, 0) + 1
        if slot in (0x284, 0x288):
            self.answers.setdefault(slot, {}).setdefault(s32(eax), 0)
            self.answers[slot][s32(eax)] += 1
        return eax, out

    def fatal_call(self, m, slot, args, what):
        """A call whose bad radius is a Fatal (the original's call ends there; the port's reports it and answers
        0): the same report on both sides, before anything is touched."""
        o = self.o
        try:
            o.call(o.r32(o.r32(m) + slot), ecx=m, stack_args=tuple(u(x) for x in args))
        except GameEnded:
            pass
        else:
            raise Fail(f'{what}: slot {slot:#x}{tuple(args)}: the original went on past a bad radius')
        out = (U64 * 16)()
        self.slot_call(self.ports[m], slot, (U64 * 16)(*[x & 0xffffffffffffffff for x in args]), out)
        self.check(f'{what}: slot {slot:#x}\'s answer', 0, s32(out[0]))
        self.compare_fatals(what)

    def compare_vector(self, what, at, out, first):
        a = struct.unpack('<3f', self.o.read(at, 12))
        c = [struct.unpack('<f', struct.pack('<I', out[first + k] & 0xffffffff))[0] for k in range(3)]
        if not all(close(x, y, 1e-4) for x, y in zip(a, c)):
            raise Fail(f'{what}: original {a}, port {tuple(c)}')

    def offset_goal(self, m, start, goal, what):
        o = self.o
        res = o.alloc(12)
        init = tuple(f32(v) for v in (1.5, -2.5, 3.5))
        o.write(res, struct.pack('<3f', *init))
        words = [bits(v) for v in start + goal + init]
        _, out = self.call_words(m, 0x278, [bits(v) for v in start + goal] + [res], words, what)
        self.compare_vector(f'{what}: its result', res, out, 1)

    def move_goal(self, rng, m, target, goal, params, what):
        o = self.o
        res = o.alloc(12)
        init = tuple(f32(rng.uniform(-9000, 9000)) for _ in range(3))
        o.write(res, struct.pack('<3f', *init))
        ints = [rng.randrange(-5, 50) for _ in range(4)]
        stack = [target] + [bits(v) for v in goal] + ints + [res, params]
        words = [self.ports[target] if target else 0] + [bits(v) for v in goal] + ints + \
            [bits(v) for v in init] + [params]
        _, out = self.call_words(m, 0x27c, stack, words, what)
        self.compare_vector(f'{what}: its result', res, out, 1)

    def path_block(self, rng, short):
        """A start tile and the block setUp searches from it: the 15 by 15 tiles around it (from the map's top
        and left edges at most), or its sector of the long-range map. The block on the map: off its bottom or right
        the original reads the cells past the map's (the port's empty ones, FIX (A))."""
        H, W = self.height, self.width
        if short:
            row, col = rng.randrange(H - SIMPLE_RANGE), rng.randrange(W - SIMPLE_RANGE)
            side = 2 * SIMPLE_RANGE + 1
            return row, col, max(row - SIMPLE_RANGE, 0), max(col - SIMPLE_RANGE, 0), side
        d = self.sector
        row, col = rng.randrange(H // d * d), rng.randrange(W // d * d)
        return row, col, row // d * d, col // d * d, d

    def path_call(self, rng, m, escape, what):
        """calcMovePath (0x284) or calcEscapePath (0x288) into one of the paths, start and goal in the block."""
        o = self.o
        kind = 1 if escape else rng.choice((1, 1, 0, 2))
        if kind != 1 and rng.random() < 0.3:
            self.set_sector(rng.choice((10, 12)))
        row, col, ul_r, ul_c, side = self.path_block(rng, kind == 1)
        start = self.point_near(rng, row * 3 + rng.randrange(3), col * 3 + rng.randrange(3), 0)
        if rng.random() < 0.1:
            goal = start
        else:
            goal = self.point_near(rng, ul_r * 3 + rng.randrange(side * 3), ul_c * 3 + rng.randrange(side * 3), 0)
        a, c = rng.choice(self.paths)
        params = rng.choice((0, 0, 0x40, 0x80, 0xc0, rng.randrange(1 << 32)))
        self.set_globals(m, [rng.randrange(2), rng.choice((0, 0, 1)), 0, rng.randrange(-3, 40), 0,
                             rng.choice((1000, 500, rng.randrange(-5, 3000)))])
        cell = [rng.randrange(-5, 50), rng.randrange(-5, 50)]
        at = o.alloc(8)
        o.write(at, struct.pack('<2i', *cell))
        if not escape:
            stack = [a, kind] + [bits(v) for v in start + goal] + [at, params]
            words = [c, kind] + [bits(v) for v in start + goal] + cell + [params]
            _, out = self.call_words(m, 0x284, stack, words, what)
            first = 1
        else:
            esc = o.alloc(12)
            init = tuple(f32(rng.uniform(-9000, 9000)) for _ in range(3))
            o.write(esc, struct.pack('<3f', *init))
            stack = [a] + [bits(v) for v in start + goal] + [at, params, esc]
            words = [c] + [bits(v) for v in start + goal] + cell + [params] + [bits(v) for v in init]
            _, out = self.call_words(m, 0x288, stack, words, what)
            self.compare_vector(f'{what}: the escape\'s goal', esc, out, 1)
            first = 4
        self.check(f'{what}: the goal cell', list(struct.unpack('<2i', o.read(at, 8))),
                   [s32(out[first] & 0xffffffff), s32(out[first + 1] & 0xffffffff)])

    def step(self, rng, what):
        o = self.o
        m = rng.choice(self.mine)
        pilot = o.r32(m + 0x124)
        kind = rng.choice(('get_lock', 'get_lock', 'set_lock', 'set_lock', 'adjacent', 'update_lock',
                           'update_lock', 'range_lock', 'range_set', 'range_set', 'range_blocked', 'hustle',
                           'bounce', 'bounce', 'fire_range', 'offset_goal', 'move_goal', 'move_goal', 'move_goal',
                           'fields', 'pilot', 'path', 'move_path', 'move_path', 'move_path', 'escape_path'))
        w = f'{what} {kind} {m:#x}'
        H, W = self.height, self.width
        if kind in ('get_lock', 'set_lock'):
            # (radius 3 reaches a cell past the tile's: a tile in from the edge)
            row, col = rng.randrange(1, H - 1), rng.randrange(1, W - 1)
            radius = rng.choice((1, 1, 3, 3, 3, 5, 2) if rng.random() < 0.05 else (1, 3, 3, 5))
            cr, cc = (rng.randrange(3), rng.randrange(3)) if radius != 3 else \
                (rng.choice((0, 1, 2, 3)), rng.choice((0, 1, 2, -1)))
            args = [row, col, cr, cc, radius] if kind == 'get_lock' else \
                [row, col, cr, cc, rng.choice((0, 1, 1, 2)), radius]
            slot = 0x20c if kind == 'get_lock' else 0x210
            if radius in (1, 3, 5):
                self.vcall(m, slot, args, w)
            else:
                self.fatal_call(m, slot, args, w)
        elif kind == 'adjacent':
            row, col = rng.randrange(1, H - 1), rng.randrange(1, W - 1)
            self.vcall(m, 0x214, [row, col, rng.randrange(3), rng.randrange(3), rng.randrange(8)], w)
        elif kind == 'update_lock':
            # (its own cell's 3 by 3 on the map; setting reads its pilot's +0x1dc4)
            if o.r32(m + 0x3c) and not self.record_inside(m, 1):
                return
            s = rng.choice((0, 1, 1))
            if s and not pilot:
                return
            self.vcall(m, 0x218, [s], w)
        elif kind in ('range_lock', 'range_blocked'):
            self.vcall(m, 0x21c if kind == 'range_lock' else 0x224, [rng.randrange(-2, 20), rng.randrange(-1, 9)], w)
        elif kind == 'range_set':
            self.vcall(m, 0x220, [rng.choice((0, 1, 1)), rng.randrange(-1, MAX_LOCKS + 1)], w)
        elif kind == 'hustle':
            if o.r32(m + 0x3c):
                self.vcall(m, 0x22c, [], w)
        elif kind == 'bounce':
            # (its neighbors on the map; its pilot's path paused: a pilot)
            if not self.record_inside(m, 1) or not pilot:
                return
            self.vcall(m, 0x238, [], w)
        elif kind == 'fire_range':
            self.vcall(m, 0x2c0, [rng.randrange(-6, 4)], w)
        elif kind == 'offset_goal':
            # (the walk goes from goal to as far past start: both, and start's mirror of goal, on the map)
            R, C = rng.randrange(8 * 3, (H - 8) * 3), rng.randrange(8 * 3, (W - 8) * 3)
            start = self.point_near(rng, R, C, 0)
            goal = start if rng.random() < 0.1 else self.point_near(rng, R, C, rng.choice((1, 3, 12)))
            self.offset_goal(m, start, goal, w)
        elif kind == 'move_goal':
            # (the 13 by 13 tiles around goal on the map; the last walk from where it stands to the pick and as far
            # past: goal within 5 tiles of it, it 13 tiles in; the target, whose tile it clears, on the map)
            R, C = self.mover_cell(m)
            if not self.inside(R, C, 13):
                return
            goal = self.point_near(rng, R, C, rng.choice((0, 3, 15)))
            target = rng.choice(self.mine + [0])
            if target and not self.inside(*self.mover_cell(target), 1):
                target = 0
            params = rng.choice((0, 0, 8, 0x800, 0x808, 0x20, 0x400, 0x408))
            if target and not pilot and not params & 0x420:
                target = 0  # (scoring reads its pilot's order: a pilot)
            self.move_goal(rng, m, target, goal, params, w)
        elif kind in ('move_path', 'escape_path'):
            if not self.paths:
                return
            self.path_call(rng, m, kind == 'escape_path', w)
        elif kind == 'fields':
            self.mover_fields(rng, m)
        elif kind == 'pilot':
            self.pilot_fields(rng, rng.choice(self.pilots))
        elif kind == 'path':
            if self.paths:
                self.write_path(rng, *rng.choice(self.paths))
        self.compare_everything(w)


def main():
    worlds = int(sys.argv[1]) if len(sys.argv) > 1 else 200
    rng = random.Random(8803)
    t = MoverPaths()
    name = 'Achilles'
    try:
        if t.load(name) != 0:
            raise Fail(f'{name}: the map did not load')
        gm = t.o.r32(GAME_MAP)
        t.gm, t.height, t.width = gm, s32(t.o.r32(gm + 4)), s32(t.o.r32(gm + 8))
        t.anywhere, _ = t.points(rng, 40)
        t.make_move_map(rng)
        for _ in range(worlds):
            t.world(rng, 60)
        t.drop_move_map()
        t.unload(name)
        t.probe.probe_mo_unhook()
        t.probe.probe_tm_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    calls = ', '.join(f'{k:#x} {v}' for k, v in sorted(t.path_calls.items()))
    answers = '; '.join(f'{k:#x} ' + ', '.join(f'{a}: {n}' for a, n in sorted(v.items()))
                        for k, v in sorted(t.answers.items()))
    finish(True, f'ok: {worlds} worlds, {t.calls} steps ({calls} by hand; the paths\' answers {answers}), '
                 f'{t.fatals} Fatal reports, {t.compared_heaps} heap comparisons: as the original')


if __name__ == '__main__':
    main()
