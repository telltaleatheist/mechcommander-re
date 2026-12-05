"""The short-range search, MoveMap (docs/pathfinding.md, "The short-range search"), against the original x86, on
missions' maps and made-up ones. test_movemap_all.py does every map.

    .venv/bin/python tests/differential/test_movemap.py [rounds]

Each map is loaded on both sides and stood in for as test_move.py does (movers in the mech lists, their records on
the object map, pilots, the long-range map's areas, random overlay weights), with doors on the long-range map, a
path for each pilot (both its paths that one: the real getMovePath answers it, or clears it when it has no steps; every
mover has a pilot, as the original reads through it) and getPathCost's answers from a table. A MoveMap is made as Scenario::init makes
it (the constructor it inlines), init'd to 15 by 15 vertices or left for setUp to size. Then `rounds` of:

- a search as the game runs one: MovingObject (a mech or a vehicle that skips mines or seeks the vertices' middles),
  RamObject, ClearBridgeTiles, JumpOnBlocked, FindingEscapePath set; setUp to a goal cell or to a door (the block
  around the start, part of it off the map near an edge, of random size, weights, clear and jump costs, steps tried
  and move params), then calcPath or calcEscapePath into one of the paths, with and without the goal's outputs;
- now and then the others alone: clear, placeMovers, setTarget, setStart, both setGoals, markEscapeGoalCells,
  markGoalCells, adjacentCellOpen, propogateCost, writeDebug (its text), destroy (setUp then sizes it again).

After each: the answer and outputs, the asserts and Fatals (a bad goal's text), openlist.dbg, getPathCost's calls,
the globals (MaxHPrime, cellShiftDistance, doorCellState, the open list's count), OverlayWeightTable, the MoveMap's
block and every node, the paths' bytes and test_move.py's comparisons; systemHeap byte for byte every 50 calls.

Not compared (each a FIX (A) guard, checked on the port alone in mcgtests): a node, a goal or a door past the nodes'
allocation, a cell read as a vertex past the map's memory (adjacentCellOpen's quirk), MovingObject or the
long-range map not set, a door outside the list, more than 104 steps tried, init(FitIniFile) (never called).

Not asked for: propogateCost with a negative cost. The step's cost replaces the cell's, so the way back through it
is a profit and the original loops without end, lowering g until its Fatal (then the stack runs out where the
Fatal returns). The game passes a cell's step cost there, negative only for an uncleared cell (docs/pathfinding.md,
"Nothing resets a cell's cost"); the Fatal is in mcgtests.

Kept clear of, as the game never does them (docs/pathfinding.md, "The tests"):
- a block wider than the nodes' rows (the game's block is always 15 by 15 on its 15 by 15 allocation): its rows
  run into each other in memory, and the walk back from the goal can meet a node no search reached, whose parent
  of -1 the original reads cellShift by (the port's walk stops there, FIX (A));
- a negative direction in a path's step: test_move.py's random paths have them, calcPath writes 0 to 103. With a
  jump for the goal step, calcPath adds the distance of the step after the last by its direction, and a negative
  one reads the float before cellShiftDistance (the port's FIX (A) adds 0). Set to 0 to 7 before each search;
- the g and fPrime of a block setUp allocates (after destroy): setUp never writes them, so they hold the sides'
  free memory, which differs. No search reads them before it writes them; the port's are set to the original's,
  as seed_costs does for init's block;
- propogateCost far below what the search found. The game calls it only from calcPath, for a cheaper way just found
  to a closed cell; the test does the same, lowering a closed cell's g by 1 to 9. From a deep cut (an arbitrary
  cell's g set near 0) it spreads through every cell the search reached, and as each cheaper way replaces a cell's
  cost with the step's, the costs grow on each revisit: the calls ran into the millions without an end in sight.
"""
import ctypes
import random
import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32  # noqa: E402
from original import finish  # noqa: E402
from terrain import GAME_MAP, HEAP_FREE, HEAP_MALLOC, SMAP_DESTROY, Fail, bits, f32  # noqa: E402
from test_move import (CLAN_LIST, FILE_WRITE_STRING, GLOBAL_MOVE_MAP, I32, IS_LIST, OBJ_PILOT,  # noqa: E402
                       MAX_STEPS_PER_PATH, OM_ADD, P, PATH_SIZE, PI32, PILOT_PATHS, PU32, PU64, S, SMAP_EDITOR_INIT,
                       SMAP_TO_MAP, U32, U64, WEIGHT_TABLE, Moves, World, u)

# ai\Move.cpp's MoveMap.
MM_NEW, MM_DELETE, MM_INIT, MM_CLEAR, MM_PLACE, MM_TARGET, MM_START, MM_GOAL, MM_DOOR = 0x006c0c60, 0x006c0c80, \
    0x006c0ca0, 0x006c0d10, 0x006c0d60, 0x006c11b0, 0x006c11d0, 0x006c1270, 0x006c1310
MM_SETUP, MM_ESCAPE_CELLS, MM_SETUP_DOOR, MM_GOAL_CELLS, MM_CALC, MM_ADJ, MM_PROP, MM_CALC_ESCAPE, MM_DEBUG, \
    MM_DESTROY = 0x006c15a0, 0x006c1c00, 0x006c1db0, 0x006c22f0, 0x006c2b10, 0x006c39e0, 0x006c3b30, 0x006c3fb0, \
    0x006c4c90, 0x006c5190
GET_PATH_COST, PQ_DESTROY = 0x006c0820, 0x006c5480
# Its globals.
CLEAR_BRIDGE, MOVING, RAM, OPEN_LIST, JUMP_ON_BLOCKED, FINDING_ESCAPE, DEBUG_TYPE, GOAL_IS_DOOR, MAX_HPRIME = \
    0x00807fc0, 0x00807fc4, 0x00807fc8, 0x00807fcc, 0x00807fd0, 0x00807fd4, 0x00807fec, 0x00808004, 0x00794df8
CELL_DISTANCE, DOOR_STATE, METERS_PER_CELL = 0x00803418, 0x0080bf00, 0x00808014
DOOR_SIZE, MM_SIZE, NODE = 0x3b, 0x88, 0x18
# A vehicle's fields setUp reads: skips mines, seeks the middles, its pilot (whose +0xa3c is 1).
VEH_SKIPS, VEH_MIDDLES, VEH_PILOT, VEH_PILOT_FLAG = 0x8d0, 0x8d8, 0x124, 0xa3c

PU8, PI64 = ctypes.POINTER(ctypes.c_uint8), ctypes.POINTER(ctypes.c_int64)
SIGNATURES = {
    'probe_mm_setup': ([PI32, I32], None), 'probe_mm_vehicle': ([P, I32, I32, I32], None),
    'probe_mm_pilot_path': ([P, P], None), 'probe_mm_doors': ([I32, ctypes.c_char_p], None),
    'probe_mm_cost_calls': ([PI64, I32], I32), 'probe_mm_set_globals': ([P, P, PI32], None),
    'probe_mm_globals': ([PI32, PU32, PU8], None), 'probe_mm_new': ([], P), 'probe_mm_delete': ([P], None),
    'probe_mm_block': ([P], U32), 'probe_mm_nodes': ([P], P),
    'probe_mm': ([I32, P, P, PU64, PU64, S], I32), 'probe_mm_weights': ([], P), 'probe_mm_drop_open_list': ([], None),
}


def args(values):
    a = (U64 * 24)()
    for k, v in enumerate(values):
        a[k] = (v or 0) & 0xffffffffffffffff
    return a


class MoveMaps(Moves):
    def __init__(self):
        super().__init__()
        for name, (a, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = a, res
        o = self.o
        self.costs = []
        self.orig_cost_calls = []
        o.stub_function(GET_PATH_COST, self.path_cost, 8)
        self.debug_text = None

    def compare_system_heap(self, name):
        """As Moves', less the open list's entries past its items: no search reads or writes them, and they hold
        what the heap held before the list (the sides' freed blocks differ: the port's map keeps its fields apart)."""
        o = self.o
        saved = self.extra_masks
        ol = o.r32(OPEN_LIST)
        if ol and o.r32(ol):
            pq, size, count = o.r32(ol), s32(o.r32(ol + 4)), s32(o.r32(ol + 8))
            if 0 <= count < size:
                self.extra_masks = list(saved) + [(pq + 16 * (count + 1), 16 * (size - count))]
        try:
            super().compare_system_heap(name)
        finally:
            self.extra_masks = saved

    def path_cost(self, o):
        a, b = s32(o.arg(0)), s32(o.arg(1))
        self.orig_cost_calls += [a, b]
        return u(self.costs[(u(a) * 7 + u(b) * 13) % len(self.costs)]) if self.costs else 0

    def port_read(self, address, n):
        out = (U32 * 4)()
        self.probe.probe_heapmanager_fields(self.sys_port, out)
        base = self.probe.probe_heapmanager_memory(self.sys_port)
        return ctypes.string_at(base + address - out[0], n)

    def port_write(self, address, data):
        out = (U32 * 4)()
        self.probe.probe_heapmanager_fields(self.sys_port, out)
        base = self.probe.probe_heapmanager_memory(self.sys_port)
        ctypes.memmove(base + address - out[0], data, len(data))


class Searches:
    """A MoveMap on both sides over a World (test_move.py's), and the searches run on it."""

    def __init__(self, b, w, rng):
        self.b, self.w, self.rng = b, w, rng
        o, p = b.o, b.probe
        self.name = w.name
        # getPathCost's answers.
        b.costs = [rng.choice((0, 0, -1, rng.randrange(1, 60))) for _ in range(64)]
        p.probe_mm_setup((I32 * 64)(*b.costs), 64)
        # Every object on the map on the object map (placeMovers and markGoalCells read their records), statuses,
        # vehicles' fields.
        for k, (a_, c_) in enumerate(w.objects):
            x, y, z = struct.unpack('<3f', o.read(a_ + 0x18, 12))
            r = o.alloc(16)
            b.call(SMAP_TO_MAP, ecx=w.gm, args=(bits(x), bits(y), bits(z), r, r + 4, r + 8, r + 12))
            if 0 <= s32(o.r32(r)) < w.height and 0 <= s32(o.r32(r + 4)) < w.width:
                b.call(OM_ADD, ecx=w.objmap, args=(a_,))
                p.probe_mv_objmap(1, c_, 0, 0)
                b.fresh.add(o.r32(a_ + 0x3c))
            self.set_vehicle(k)
        # Each pilot's paths: one of the world's four.
        for a_, c_ in w.pilots:
            k = rng.randrange(len(w.paths))
            o.write(a_ + PILOT_PATHS, struct.pack('<2I', w.paths[k][0], w.paths[k][0]))
            p.probe_mm_pilot_path(c_, w.paths[k][1])
        for k in range(len(w.paths)):
            w.write_path(k)
        # The doors.
        self.doors = []
        g = o.r32(GLOBAL_MOVE_MAP)
        self.door_list = o.alloc(40 * DOOR_SIZE)
        for _ in range(40):
            self.doors.append(self.random_door())
        self.write_doors()
        o.u32(g + 0x20, len(self.doors))
        o.u32(g + 0x38, self.door_list)
        # The MoveMap, as Scenario::init makes it.
        self.orig = b.call(MM_NEW, args=(MM_SIZE,))
        self.port = p.probe_mm_new()
        b.check(f'{self.name}: the MoveMap\'s block', hex(self.orig), hex(p.probe_mm_block(self.port)))
        ctor = [0] * 34
        ctor[16:18] = [u(-1)] * 2
        ctor[21:26] = [u(-1)] * 5
        ctor[26:29] = [0xc97423f0] * 3
        ctor[29], ctor[31] = 1, 8
        o.write(self.orig, struct.pack('<34I', *ctor))
        self.compare('made')
        if rng.randrange(3):
            self.op(0, MM_INIT, [15, 15], [15, 15], 'init(15, 15)')
            self.seed_costs()
        b.live = self.live
        # MovingObject always set: adjacentCellOpen and setUp call its getAlignment unchecked (FIX (A) for none).
        self.set_globals(rng.randrange(len(w.objects)), None, [0, 0, 0, 0, 0, 1000])

    def seed_costs(self):
        """A new block's costs, as earlier searches leave them. Nothing sets a cell's cost but setUp, and only on
        the map: the cells of a block hanging off it keep the block's old costs, and the search crosses them. A
        negative one (a reused block's garbage here; the heap's 0xff fill in the game, docs/pathfinding.md) makes
        propogateCost recurse without end on both sides."""
        b, rng = self.b, self.rng
        n = self.num_nodes()
        costs = [rng.choice((self.rng.randrange(1, 100), 10000, 20000, rng.randrange(1, 15000))) for _ in range(n)]
        raw = bytearray(b.o.read(self.field(0x30), n * NODE))
        for j, c in enumerate(costs):
            struct.pack_into('<i', raw, j * NODE, c)
        b.o.write(self.field(0x30), bytes(raw))
        b.port_write(self.field(0x30), bytes(raw))

    def sync_fresh_nodes(self):
        """A block setUp has just allocated: the port's g and fPrime set to the original's (setUp writes neither, so
        they hold each side's free memory; docstring)."""
        b, o = self.b, self.b.o
        nodes, n = self.field(0x30), self.num_nodes()
        orig, port = o.read(nodes, n * NODE), bytearray(b.port_read(nodes, n * NODE))
        for j in range(0, n * NODE, NODE):
            port[j + 0xc:j + 0x10] = orig[j + 0xc:j + 0x10]
            port[j + 0x14:j + 0x18] = orig[j + 0x14:j + 0x18]
        b.port_write(nodes, bytes(port))

    def clean_directions(self, k):
        """Path k's negative step directions (test_move.py's random paths) set to 0 to 7 on both sides (docstring)."""
        o, rng = self.b.o, self.rng
        a, c = self.w.paths[k]
        data = bytearray(o.read(a, PATH_SIZE))
        for j in range(MAX_STEPS_PER_PATH):
            at = 0x28 + 0x1c * j + 0x18
            if data[at] >= 0x80:
                data[at] = rng.randrange(8)
        o.write(a, bytes(data))
        ctypes.memmove(c, bytes(data), PATH_SIZE)

    # The stand-ins.
    def set_vehicle(self, k):
        b, o, rng = self.b, self.b.o, self.rng
        a_, c_ = self.w.objects[k]
        skips, middles, status = rng.randrange(2), rng.randrange(2), rng.choice((0, 0, 0, 0, 1, 2, 3))
        flag = rng.choice((0, 1, 1, 2))
        vp = o.alloc(VEH_PILOT_FLAG + 4)
        o.write(vp, bytes(VEH_PILOT_FLAG + 4))
        o.u32(vp + VEH_PILOT_FLAG, flag)
        o.u32(a_ + 0x30, status)
        o.u32(a_ + VEH_SKIPS, skips * rng.choice((1, 0x100)))
        o.u32(a_ + VEH_MIDDLES, middles * rng.choice((1, 0x3f800000)))
        o.u32(a_ + VEH_PILOT, vp)
        b.probe.probe_mm_vehicle(c_, skips, int(middles and flag == 1), status)

    def random_door(self, r0=None, c0=None, length=None, direction=None):
        rng = self.rng
        rec = bytearray(rng.randbytes(DOOR_SIZE))
        if r0 is None:
            r0, c0 = rng.randrange(self.w.height * 3), rng.randrange(self.w.width * 3)
        if length is None:
            length = rng.randrange(1, 13)
        if direction is None:
            direction = rng.choice((1, 2))
        area = self.area_at(r0 // 3, c0 // 3) if rng.randrange(3) else rng.randrange(-1, 40)
        struct.pack_into('<hhBBb', rec, 0, r0 // 3, c0 // 3, r0 % 3, c0 % 3, length)
        struct.pack_into('<h', rec, 0xd, area)
        struct.pack_into('<b', rec, 0x13, direction)
        return bytes(rec)

    def write_doors(self):
        data = b''.join(self.doors)
        self.b.o.write(self.door_list, data)
        self.b.probe.probe_mm_doors(len(self.doors), data)

    def area_at(self, row, col):
        w = self.w
        if not (0 <= row < w.height and 0 <= col < w.width):
            return -1  # a door of a block off the map's edge
        i = row * w.width + col
        raw = bytes(w.areas)
        if len(raw) == w.height * w.width:
            v = raw[i]
            return -1 if v == 0xff else v
        v = struct.unpack_from('<h', raw, 2 * i)[0]
        return -1 if v < 0 else v

    def live(self):
        r32 = self.b.o.r32
        out = self.w.live_objects() + [(self.orig, MM_SIZE)]
        nodes = r32(self.orig + 0x30)
        if nodes:
            out.append((nodes, r32(self.orig + 0x18) * r32(self.orig + 0x1c) * NODE))
        ol = r32(OPEN_LIST)
        if ol and r32(ol):
            out.append((r32(ol), (s32(r32(ol + 4)) + 1) * 16))
        return out

    # The MoveMap's sizes, as the original's block holds them.
    def field(self, off):
        return s32(self.b.o.r32(self.orig + off))

    def num_nodes(self):
        return self.field(0x18) * self.field(0x1c) if self.field(0x30) else 0

    # Comparing.
    def compare(self, what):
        b, o, p = self.b, self.b.o, self.b.probe
        what = f'{self.name}: {what}'
        n = (ctypes.c_int64 * 4096)()
        k = p.probe_mm_cost_calls(n, 4096)
        b.check(f'{what}: getPathCost\'s calls', b.orig_cost_calls, list(n[:k]))
        b.orig_cost_calls = []
        out, dist, door = (I32 * 8)(), (U32 * 104)(), (ctypes.c_uint8 * 0x400)()
        p.probe_mm_globals(out, dist, door)
        ol = o.r32(OPEN_LIST)
        orig = [s32(o.r32(a)) for a in (CLEAR_BRIDGE, JUMP_ON_BLOCKED, FINDING_ESCAPE, DEBUG_TYPE, GOAL_IS_DOOR,
                                        MAX_HPRIME)] + ([s32(o.r32(ol + 8)), s32(o.r32(ol + 4))] if ol else [-1, -1])
        b.check(f'{what}: the globals and the open list\'s count and size', orig, list(out))
        b.check(f'{what}: cellShiftDistance', list(struct.unpack('<104I', o.read(CELL_DISTANCE, 416))), list(dist))
        b.check(f'{what}: doorCellState', o.read(DOOR_STATE, 0x400), bytes(door))
        a = o.read(WEIGHT_TABLE, 5 * 0x2a3 * 4)
        b.check(f'{what}: OverlayWeightTable', a, ctypes.string_at(p.probe_mm_weights(), len(a)))
        a, c = o.read(self.orig, MM_SIZE), b.port_read(self.orig, MM_SIZE)
        if a != c:
            j = next(x for x in range(0, MM_SIZE, 4) if a[x:x + 4] != c[x:x + 4])
            raise Fail(f'{what}: the MoveMap\'s +{j:#x}: original {a[j:j + 4].hex()}, port {c[j:j + 4].hex()}')
        nodes, count = o.r32(self.orig + 0x30), self.num_nodes()
        if nodes:
            port_nodes = b.probe.probe_mv_address(p.probe_mm_nodes(self.port))
            b.check(f'{what}: the nodes\' block', hex(nodes), hex(port_nodes))
            a, c = o.read(nodes, count * NODE), b.port_read(nodes, count * NODE)
            if a != c:
                j = next(x for x in range(0, count * NODE, NODE) if a[x:x + NODE] != c[x:x + NODE]) // NODE
                stride = max(self.field(0x18), 1)
                node = struct.Struct('<iiIiii')
                raise Fail(f'{what}: node {j} (row {j // stride}, column {j % stride}): original '
                           f'{node.unpack_from(a, j * NODE)}, port {node.unpack_from(c, j * NODE)}')
        self.w.compare(what)

    # Calling both.
    def op(self, n, addr, orig_args, port_args, what, path=None, out=None, file=None):
        b, p = self.b, self.b.probe
        res = (U64 * 8)()
        port_path = self.w.paths[path][1] if path is not None else None
        a = s32(b.call(addr, ecx=self.orig, args=[u(v) for v in orig_args]))
        c = p.probe_mm(n, self.port, port_path, args(port_args), res, file)
        if n in (7, 8, 9, 10, 11, 12, 14):  # the others are void
            b.check(f'{self.name}: {what}: the answer', a, c)
        if out is not None:
            out.extend(res[:5])
        return a

    def set_globals(self, moving, ram, flags):
        """MovingObject and RamObject (object indexes, None none), then the six flags."""
        b, o, p = self.b, self.b.o, self.b.probe
        objs = self.w.objects
        o.u32(MOVING, objs[moving][0] if moving is not None else 0)
        o.u32(RAM, objs[ram][0] if ram is not None else 0)
        for addr, v in zip((CLEAR_BRIDGE, JUMP_ON_BLOCKED, FINDING_ESCAPE, DEBUG_TYPE, GOAL_IS_DOOR, MAX_HPRIME),
                           flags):
            o.u32(addr, u(v))
        p.probe_mm_set_globals(objs[moving][1] if moving is not None else None,
                               objs[ram][1] if ram is not None else None, (I32 * 6)(*flags))
        self.flags = list(flags)

    # Where the search may go: blocks whose nodes, and the vertices adjacentCellOpen reads at the cells' numbers,
    # stay in memory.
    def block_fits(self, rows, cols):
        w = self.w
        ch, cw = rows * 3, cols * 3
        if (ch - 1) * w.width + cw - 1 >= w.height * w.width:
            return False
        if self.field(0x30) == 0:
            return True  # setUp's init sizes it (rows, cols swapped)
        stride, nodes = self.field(0x18), self.num_nodes()
        return cw <= stride and (ch - 1) * stride + cw - 1 < nodes and ch * stride <= nodes

    def cell_point(self, R, C):
        """A movement cell's middle (absolute cell numbers), a little off it now and then."""
        b, rng = self.b, self.rng
        mpc = struct.unpack('<f', b.o.read(METERS_PER_CELL, 4))[0]
        h = b.half()
        dx, dy = (rng.uniform(-0.4, 0.4) * mpc, rng.uniform(-0.4, 0.4) * mpc) if rng.randrange(3) == 0 else (0, 0)
        return f32((C + 0.5) * mpc - h + dx), f32(h - R * mpc - mpc * 0.5 + dy), f32(rng.uniform(0, 300))

    def node_in(self, r, c):
        stride = self.field(0x18) if self.field(0x30) else 0
        return 0 <= r * stride + c < self.num_nodes()

    def vertex_of(self, a, other):
        """The map vertex object a stands on, or other when it is off the map."""
        o, w = self.b.o, self.w
        x, y, z = struct.unpack('<3f', o.read(a + 0x18, 12))
        r = o.alloc(16)
        self.b.call(SMAP_TO_MAP, ecx=w.gm, args=(bits(x), bits(y), bits(z), r, r + 4, r + 8, r + 12))
        row, col = s32(o.r32(r)), s32(o.r32(r + 4))
        return (row, col) if 0 <= row < w.height and 0 <= col < w.width else other

    def search(self):
        """setUp and a search, as the game runs them."""
        b, o, w, rng = self.b, self.b.o, self.w, self.rng
        rows = cols = rng.choice((15, 15, 15, rng.randrange(1, 16)))
        if rng.randrange(4) == 0:
            rows, cols = rng.randrange(1, 16), rng.randrange(1, 16)
        if not self.block_fits(rows, cols) or (self.field(0x30) == 0 and rows != cols):
            rows = cols = min(rows, cols)
            while rows > 1 and not self.block_fits(rows, cols):
                rows = cols = rows - 1
            if not self.block_fits(rows, cols):
                return 'no room'
        # The start: a vertex on the map, the block around it.
        sr, sc = rng.randrange(w.height), rng.randrange(w.width)
        if rng.randrange(2):
            # Often by a mech in the lists, so the search weighs it (its pilot's path asked for).
            sr, sc = self.vertex_of(rng.choice(w.objects[:6])[0], (sr, sc))
        ul_r, ul_c = sr - rng.randrange(rows), sc - rng.randrange(cols)
        if self.field(0x30) == 0:
            # The block's first setUp allocates it: on the map, every cell gets a cost (seed_costs).
            ul_r, ul_c = min(max(ul_r, 0), w.height - rows), min(max(ul_c, 0), w.width - cols)
        cell_r, cell_c = ul_r * 3, ul_c * 3
        start_cell = ((sr - ul_r) * 3 + rng.randrange(3), (sc - ul_c) * 3 + rng.randrange(3))
        start = self.cell_point(start_cell[0] + cell_r, start_cell[1] + cell_c)
        moving = rng.randrange(len(w.objects))
        ram = rng.choice((None, None, None, rng.randrange(len(w.objects))))
        escape = rng.randrange(5) == 0
        flags = [rng.randrange(2), rng.choice((0, 0, 1)), int(escape), rng.randrange(-3, 40), rng.randrange(2),
                 rng.choice((1000, 500, rng.randrange(-5, 3000)))]
        self.set_globals(moving, ram, flags)
        weights = rng.choice((-1, -1, -1, 0, 0x2a3, 2 * 0x2a3, 3 * 0x2a3, 4 * 0x2a3))
        clear = rng.choice((1, 1, 2, 10, 20, rng.randrange(1, 60)))
        jump = rng.choice((0, 10, 50, rng.randrange(0, 400)))
        # Steps tried: 8 (Mover::calcMovePath's default), more for a mech that jumps (its +0x340). Past 32 only on
        # small blocks: propogateCost's recursion grows fast with them.
        offsets = rng.choice((8, 8, 8, 8, 16, 24, 32, rng.randrange(0, 33)))
        if rows * cols <= 16 and rng.randrange(3) == 0:
            offsets = rng.randrange(33, 105)
        params = rng.choice((0, 0x40, 0x80, 0xc0, rng.randrange(1 << 32)))
        given = rng.randrange(4) != 0
        # (No position and no cell: the original reads through address 0, the port's FIX (A).)
        start_rc = (-1, -1) if given and rng.randrange(2) else start_cell
        sp = o.alloc(16)
        o.write(sp, struct.pack('<3f', *start))
        door = rng.randrange(4) == 0 and min(rows, cols) >= 2
        # The block must hold every node setUp marks: its goal inside (a node past it only rarely, inside the
        # allocation).
        fresh = self.field(0x30) == 0
        if fresh:
            stride, nodes = rows * 3, rows * 3 * cols * 3  # init(rows, cols): its row is rows * 3
        else:
            stride, nodes = self.field(0x18), self.num_nodes()
        if not door:
            gr, gc = rng.randrange(rows * 3), rng.randrange(cols * 3)
            if rng.randrange(30) == 0:
                gr, gc = rng.randrange(-2, rows * 3 + 2), rng.randrange(-2, cols * 3 + 2)
                if not 0 <= gr * stride + gc < nodes:
                    gr, gc = 0, 0
            if escape:
                # markEscapeGoalCells reads the area under the goal unchecked: off the map, past the areas (FIX (A)).
                gr = min(max(gr, -cell_r), w.height * 3 - 1 - cell_r)
                gc = min(max(gc, -cell_c), w.width * 3 - 1 - cell_c)
            goal = self.cell_point(gr + cell_r, gc + cell_c)
            # Found from the point only on the map (off it worldToMapPos's tables hold nothing, and the cell is wild).
            on_map = 0 <= (gr + cell_r) // 3 < w.height and 0 <= (gc + cell_c) // 3 < w.width
            goal_rc = (-1, -1) if on_map and rng.randrange(2) else (gr, gc)
            weights_addr = 0 if weights < 0 else WEIGHT_TABLE + 4 * weights
            a = [w.gm, ul_r, ul_c, rows, cols, sp if given else 0, *start_rc, *map(bits, goal), *goal_rc,
                 weights_addr, clear, jump, offsets, params]
            c = [ul_r, ul_c, rows, cols, *map(bits, start), int(given), *start_rc, *map(bits, goal), *goal_rc,
                 weights, clear, jump, offsets, params]
            r = self.op(7, MM_SETUP, a, c, 'setUp')
            what = 'setUp'
        else:
            # A door inside the block (its cells and the row or column either side).
            # (Past 3 or under 0 setGoal reads past its table of ways, on the original's stack, and keeps what it
            # finds: the port's -1, FIX (A), in test_move_bounds.)
            direction = rng.choice((1, 2, 2, 1, rng.randrange(0, 4)))
            span = rows * 3 if direction == 1 else cols * 3
            length = rng.randrange(1, max(2, min(span - 1, 13)))
            if direction == 1:
                r0 = cell_r + rng.randrange(0, rows * 3 - length + 1)
                c0 = cell_c + rng.randrange(0, cols * 3 - 1)
            else:
                r0 = cell_r + rng.randrange(0, rows * 3 - 1)
                c0 = cell_c + rng.randrange(0, cols * 3 - length + 1)
            if rng.randrange(20) == 0:
                length = rng.choice((0, -3))
            k = rng.randrange(len(self.doors))
            self.doors[k] = self.random_door(r0, c0, length, direction)
            self.write_doors()
            area = struct.unpack_from('<h', self.doors[k], 0xd)[0] if rng.randrange(2) else rng.randrange(-1, 40)
            # Where the unit is headed: just across the door now and then.
            # On the map: off it worldToMapPos reads wild (as the goal's point above).
            gr, gc = (r0 + rng.randrange(-1, 3), c0 + rng.randrange(-1, 3)) if rng.randrange(2) else \
                (rng.randrange(rows * 3) + cell_r, rng.randrange(cols * 3) + cell_c)
            gpos = self.cell_point(min(max(gr, 0), w.height * 3 - 1), min(max(gc, 0), w.width * 3 - 1))
            weights_addr = 0 if weights < 0 else WEIGHT_TABLE + 4 * weights
            a = [w.gm, ul_r, ul_c, rows, cols, sp if given else 0, *start_rc, area, k, *map(bits, gpos),
                 weights_addr, clear, jump, offsets, params]
            c = [ul_r, ul_c, rows, cols, *map(bits, start), int(given), *start_rc, area, k, *map(bits, gpos),
                 weights, clear, jump, offsets, params]
            r = self.op(8, MM_SETUP_DOOR, a, c, 'setUp (door)')
            what = 'setUp (door)'
        if fresh and self.field(0x30):
            self.sync_fresh_nodes()
        self.compare(f'{what} ({rows}x{cols} at {ul_r}, {ul_c}; params {params:#x})')
        # A start outside the nodes: the search would write past them (FIX (A)).
        if not self.node_in(self.field(0x40), self.field(0x44)):
            return 'start off the nodes'
        if r != 0:
            # No free door cell: Mover::calcMovePath stops there (0x0068b2e1).
            b.seen['no door cell'] = b.seen.get('no door cell', 0) + 1
            return what
        self.calc(escape)
        return what

    def calc(self, escape):
        b, o, w, rng = self.b, self.b.o, self.w, self.rng
        k = rng.randrange(len(w.paths))
        # The goal cell always wanted: the original writes it unchecked (0x006c34cc; the port's FIX (A)).
        want_goal, want_cell = rng.randrange(3) != 0, True
        init = [f32(rng.uniform(-9, 9)) for _ in range(3)], [rng.randrange(-5, 99), rng.randrange(-5, 99)]
        gp, cp = o.alloc(16), o.alloc(8)
        o.write(gp, struct.pack('<3f', *init[0]))
        o.write(cp, struct.pack('<2i', *init[1]))
        out = []
        self.clean_directions(k)
        n = self.op(14 if escape else 11, MM_CALC_ESCAPE if escape else MM_CALC,
                    [w.paths[k][0], gp if want_goal else 0, cp if want_cell else 0],
                    [int(want_goal), *map(bits, init[0]), int(want_cell), *init[1]],
                    'calcEscapePath' if escape else 'calcPath', path=k, out=out)
        b.check(f'{self.name}: the goal out', list(struct.unpack('<3I', o.read(gp, 12))), [u(v) for v in out[:3]])
        b.check(f'{self.name}: the cell out', list(struct.unpack('<2i', o.read(cp, 8))), [s32(v) for v in out[3:5]])
        key = ('escape' if escape else 'search') + (' found' if n else ' none')
        b.seen[key] = b.seen.get(key, 0) + 1
        b.seen['steps'] = b.seen.get('steps', 0) + n
        self.compare(f'{"calcEscapePath" if escape else "calcPath"} into path {k}: {n} steps')

    def other(self):
        """One of MoveMap's functions alone, on what the last search left."""
        b, o, w, rng = self.b, self.b.o, self.w, self.rng
        has = self.field(0x30) != 0
        ch, cw = self.field(0x2c), self.field(0x28)
        kind = rng.choice(('clear', 'place', 'target', 'start', 'goal', 'door goal', 'escape cells', 'goal cells',
                           'adjacent', 'adjacent', 'propogate', 'propogate', 'debug', 'destroy'))
        if not has and kind not in ('target', 'start', 'goal', 'door goal'):
            return None
        if kind == 'clear':
            if ch * self.field(0x18) > self.num_nodes():
                return None
            self.op(1, MM_CLEAR, [], [], kind)
        elif kind == 'place':
            if not self.movers_fit():
                return None
            self.set_globals(rng.randrange(len(w.objects)), rng.choice((None, rng.randrange(len(w.objects)))),
                             self.flags)
            self.op(2, MM_PLACE, [1], [1], kind)
        elif kind == 'target':
            v = w.point()
            self.op(3, MM_TARGET, list(map(bits, v)), list(map(bits, v)), kind)
        elif kind == 'start':
            v, given = w.point(), rng.randrange(4) != 0
            rc = (-1, -1) if rng.randrange(2) else (rng.randrange(-3, 50), rng.randrange(-3, 50))
            sp = o.alloc(16)
            o.write(sp, struct.pack('<3f', *v))
            if not given and rc[0] == -1:
                rc = (0, 0)  # FIX (A): no position to find the cell from
            self.op(4, MM_START, [sp if given else 0, *rc], [*map(bits, v), int(given), *rc], kind)
        elif kind == 'goal':
            v = w.point()
            rc = (-1, -1) if rng.randrange(2) else (rng.randrange(-3, 50), rng.randrange(-3, 50))
            self.op(5, MM_GOAL, [*map(bits, v), *rc], [*map(bits, v), *rc], kind)
        elif kind == 'door goal':
            k = rng.randrange(len(self.doors))
            area = struct.unpack_from('<h', self.doors[k], 0xd)[0] if rng.randrange(2) else rng.randrange(-1, 40)
            self.op(6, MM_DOOR, [area, k], [area, k], kind)
        elif kind == 'escape cells':
            if not self.block_nodes_fit():
                return None
            v = w.point()
            self.op(9, MM_ESCAPE_CELLS, list(map(bits, v)), list(map(bits, v)), kind)
        elif kind == 'goal cells':
            if not self.door_goal_fits():
                return None
            v = w.point()
            self.op(10, MM_GOAL_CELLS, list(map(bits, v)), list(map(bits, v)), kind)
        elif kind == 'adjacent':
            r, c, d = rng.randrange(ch or 1), rng.randrange(cw or 1), rng.choice((0, 2, 4, 6, rng.randrange(104)))
            if not self.vertex_reads_fit():
                return None
            self.op(12, MM_ADJ, [r, c, d], [r, c, d], f'adjacentCellOpen({r}, {c}, {d})')
        elif kind == 'propogate':
            if self.field(0x7c) > 104 or not self.vertex_reads_fit() or not ch or not cw:
                return None
            ol = o.r32(OPEN_LIST)
            if not ol:
                return None  # an open node's find reads the list (made by the first search)
            # As calcPath calls it: a closed cell the search reached, a cheaper way to it by a little (docstring).
            stride, n = self.field(0x18), self.num_nodes()
            raw = o.read(self.field(0x30), n * NODE)
            closed = []
            for r_ in range(ch):
                for c_ in range(cw):
                    j = r_ * stride + c_
                    if j < n:
                        cost_, _, flags, g_, h, _ = struct.unpack_from('<iiIiii', raw, j * NODE)
                        if flags & 2 and h != -1 and 0 < cost_ < 10000 and g_ > 0:
                            closed.append((r_, c_, cost_, g_))
            if not closed:
                return None
            r, c, step, g0 = rng.choice(closed)
            cost = rng.choice((step, step, rng.randrange(1, 40), 0))  # 0: the bad-cost assert; no less (docstring)
            # (A negative g: the Fatal, after which the original goes on lowering g without end; mcgtests.)
            g = g0 - max(cost, 1) - rng.randrange(1, 10)
            if g < 0:
                return None
            self.op(13, MM_PROP, [r, c, cost, g], [r, c, cost, g], f'propogateCost({r}, {c}, {cost}, {g})')
        elif kind == 'debug':
            if cw > 160:
                return None
            self.debug()
        else:
            self.op(16, MM_DESTROY, [], [], kind)
        self.compare(kind)
        return kind

    def movers_fit(self):
        return self.block_nodes_fit()

    def block_nodes_fit(self):
        """The block's cells (cellHeight by cellWidth, at the row's stride) inside the nodes."""
        ch, cw = self.field(0x2c), self.field(0x28)
        return ch > 0 and cw > 0 and (ch - 1) * self.field(0x18) + cw - 1 < self.num_nodes()

    def vertex_reads_fit(self):
        w = self.w
        ch, cw = self.field(0x2c), self.field(0x28)
        return self.block_nodes_fit() and (ch - 1) * w.width + cw - 1 < w.height * w.width

    def door_goal_fits(self):
        """markGoalCells' door: in the list, and its cells (and the one across) inside the nodes."""
        k, dd = self.field(0x5c), self.field(0x64)
        if not 0 <= k < len(self.doors) or dd not in (0, 1, 2, 3):
            return False
        length = struct.unpack_from('<b', self.doors[k], 6)[0]
        gr, gc, half = self.field(0x54), self.field(0x58), length // 2
        cells = [(gr, gc - half + i) for i in range(length)] if dd in (0, 2) else \
            [(gr - half + i, gc) for i in range(length)]
        return all(self.node_in(r, c) for r, c in cells)

    def debug(self):
        b, o = self.b, self.b.o
        text = []
        b.o.stubs[FILE_WRITE_STRING] = (lambda o: text.append(b.text(o.arg(0))), 4)
        f = o.alloc(0x60)
        with tempfile.TemporaryDirectory(prefix='mcg-movemap-') as d:
            path = Path(d) / 'movemap.dbg'
            b.call(MM_DEBUG, ecx=self.orig, args=(f,))
            r = b.probe.probe_mm(15, self.port, None, args([]), (U64 * 8)(), str(path).encode())
            b.check(f'{self.name}: writeDebug: the file made', 0, r)
            port = path.read_bytes().decode('latin1')
        b.o.stubs[FILE_WRITE_STRING] = b.file_stubs[FILE_WRITE_STRING]
        b.check(f'{self.name}: writeDebug\'s text', ''.join(text), port)
        b.seen['debug lines'] = b.seen.get('debug lines', 0) + port.count('\n')

    def finish_path(self, k):
        """Path k done (numStepsWhenNotPaused 0, its steps left): a pilot's getMovePath clears it when the search asks."""
        a, c = self.w.paths[k]
        self.b.o.u32(a + 0x1c, 0)
        ctypes.memmove(c + 0x1c, bytes(4), 4)

    def run(self, rounds):
        rng = self.rng
        for _ in range(rounds):
            if rng.randrange(4) == 0:
                self.finish_path(rng.randrange(len(self.w.paths)))
            if rng.randrange(3):
                what = self.search()
            else:
                what = self.other()
            if what:
                self.b.seen[what] = self.b.seen.get(what, 0) + 1

    def teardown(self):
        b, o, p = self.b, self.b.o, self.b.probe
        b.call(MM_DESTROY, ecx=self.orig)
        b.call(MM_DELETE, args=(self.orig,))
        p.probe_mm(16, self.port, None, args([]), (U64 * 8)(), None)
        p.probe_mm_delete(self.port)
        g = o.r32(GLOBAL_MOVE_MAP)
        o.u32(g + 0x20, 0)
        o.u32(g + 0x38, 0)
        p.probe_mm_doors(0, None)
        self.set_globals(None, None, [0, 0, 0, 0, 0, s32(o.r32(MAX_HPRIME))])
        for a_, c_ in self.w.pilots:
            o.write(a_ + PILOT_PATHS, bytes(8))
            p.probe_mm_pilot_path(c_, None)
        # The open list let go on both sides, so systemHeap is as before the map (the game keeps it).
        ol = o.r32(OPEN_LIST)
        if ol:
            b.call(PQ_DESTROY, ecx=ol)
            o.u32(OPEN_LIST, 0)
        p.probe_mm_drop_open_list()
        b.live = self.w.live_objects
        self.w.compare('MoveMap deleted')


def session(b, rng, name, rounds):
    w = World(b, rng, name, piloted=True)
    s = Searches(b, w, rng)
    s.run(rounds)
    s.teardown()
    w.teardown()


def made_up_map(b, rng, name, rounds):
    """A made-up map in GameMap's place (the editor's init), its cells random: big enough for the search's blocks."""
    o, p = b.o, b.probe
    cols, rows = rng.randrange(16, 61), rng.randrange(46, 61)
    real = b.gamemap
    block = b.call(HEAP_MALLOC, ecx=b.sys_orig, args=(0x978,))
    b.call(SMAP_EDITOR_INIT, ecx=block, args=(cols, rows))
    c = p.probe_mv_editor_map(cols, rows)
    b.check(f'{name}: the made-up map\'s block', hex(block), hex(c))
    o.u32(GAME_MAP, block)
    b.extra_masks = [(real, 0x978)]
    b.gamemap = block
    # Its cells: mostly crossable, some walls, overlays (roads, bridges, gates), locks, danger and mines. Overlays
    # under 75 (past OverlayWeightIndex the original reads wild weights: the port's FIX (A)).
    n = cols * rows
    cells = b''.join(struct.pack('<2I', rng.choice((0xffffc000, 0xffffc000, 0xffffc000, rng.randrange(1 << 32),
                                                    0x55554000 | rng.randrange(1 << 14))) & ~0x2000,
                                 rng.choice((0, 0, rng.randrange(1 << 32))) & ~0x7f |
                                 rng.choice((0, 0, 0, rng.randrange(75), rng.randrange(67, 75),
                                             rng.choice((0x2a, 0x2b, 0x2c, 0x2d)))))
                     for _ in range(n))
    o.write(o.r32(block), cells)
    ctypes.memmove(p.probe_smap_cells(), cells, len(cells))
    session(b, rng, f'{name} made-up {cols}x{rows}', rounds)
    b.call(SMAP_DESTROY, ecx=block)
    b.call(HEAP_FREE, ecx=b.sys_orig, args=(block,))
    p.probe_mv_editor_map(0, 0)
    o.u32(GAME_MAP, real)
    b.gamemap = real
    b.extra_masks = []
    b.compare_system_heap(f'{name}: after the made-up map')


def run(names, rounds, seed):
    b = MoveMaps()
    rng = random.Random(seed)
    done = 0
    try:
        for name in names:
            r = b.load(name)
            if r == 0:
                b.dump_files(True)
                session(b, rng, name, rounds)
                made_up_map(b, rng, name, rounds // 2)
                b.dump_files(False)
            b.unload(name, r == 0)
            done += 1
    except Fail as e:
        finish(False, f'FAIL: {e}')
    return b, done


MAPS = ('Achilles', 'Bakwoods', 'm0506')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 600
    b, done = run(MAPS, rounds, 7201)
    seen = ', '.join(f'{k} {v}' for k, v in sorted(b.seen.items()))
    finish(True, f'{done} maps and their made-up ones, {rounds} rounds each ({seen}), {b.calls} calls into the '
                 f'original: the port matched the original')


if __name__ == '__main__':
    main()
