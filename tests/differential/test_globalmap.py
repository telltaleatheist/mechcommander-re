"""The long-range map, GlobalMap (docs/pathfinding.md, "The long-range map"), against the original x86, on missions'
maps and made-up ones. test_globalmap_all.py does every map.

    .venv/bin/python tests/differential/test_globalmap.py [rounds]

Each map is loaded on both sides with test_move.py's world (movers, MovingObject set: the build's searches read
it), PathFindMap a MoveMap made and init'd as Scenario::init does. Then:

- the mission's .gmm read (init(File*)) into a GlobalMap made as Scenario::init makes it, and `rounds` of: calcPath
  between areas (some -1, some past the count: setGoalDoor's Fatal) into a steps buffer, calcPath between
  world positions, getPathCost, exitDirection, getDoorTiles, getDoorWorldPos, calcHPrime (between setGoalDoor and
  resetGoalDoor), setStartDoor and resetStartDoor, propogateCost on a search's leftovers, numAreaDoors and
  getAreaDoors, calcArea, openDoor and closeDoor, now and then closeArea; then destroy and delete;
- a made-up square map (sides of 20 to 40, multiples of 10) with roads, bridges (lines of the four bridge overlays),
  walls and blocked cells: the build (init(ScenarioMap*): the areas, the bridges, the doors, their links by
  PathFindMap's searches), on planet 0 or 1, BlockWallTiles 0 or 1; searches on it; write (the cost table made, the
  file's bytes compared); read back into another map (init(File*)) and searched; both destroyed;
- the build's steps alone on a fresh map: init(rows, cols), the fills from random vertices, calcSectorAreas,
  calcAreas, setTempArea, addDoor (duplicates too), begin and endDoorProcessing.

After each: the answer and outputs, the asserts and Fatals, the maps' blocks, the statics (minTileR, maxTileR,
minTileC, maxTileC), the open list's count, and every 25 calls systemHeap byte for byte (the open list's node words
after the key and id left out: the original's are what its stack held; and its entries past its items, which hold
what the heap held before the list).

A build on a mission's map gets up to BUILD_CALLS instructions, not the harness's 2e9: m0503's, 180 by 180 vertices,
makes 3,370 link costs (441 areas, 483 doors), each a short-range search, and runs past 2e9.

Not compared (each a FIX (A) guard, checked on the port alone in mcgtests, tests/test_move_bounds.cpp): print (it
prints only with no large map, reading address 0), a map with no systemHeap, a route of over 80 steps or with no
steps buffer, getAreaDoors, getDoorTiles or getDoorWorldPos into or from none, getPathCost or closeArea with no cost
table, an area past the areas (the build's spare one is asked for), no GameMap, PathFindMap not set, no open list in
propogateCost, sectors of over 40 vertices or of 0; a non-square map's build (the original read past the cells'
rows).

Not asked for: reading a .gmm whose first word isn't the version (m0506.gmm, the one of 73, an older format with no
version word: no campaign mission loads it, as the campaign's mis0507 plays on m0506m). init(File*) Fatals there,
which ends the game; the harness's Fatal returns, and the original reads on into a doorLinks size of 0xfffefffe and
writes through the failed malloc's 0. The map is still loaded and its made-up map searched (docs/pathfinding.md).
Nor getDoorWorldPos on a made-up map's last three cell rows or columns: their height's triangle reaches the next
vertex row or column, past a made-up map's cells (the land is the mission's, bigger), where the original reads the
heap after them and the port an empty cell (ScenarioMap::cellAt's FIX (A)). In the game the map is the land's size
and the corner is held one vertex inside it.
"""
import ctypes
import random
import re
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import fastfiles  # noqa: E402
from fastfiles import archives, s32  # noqa: E402
from original import finish  # noqa: E402
from terrain import GAME_MAP, HEAP_FREE, HEAP_MALLOC, SMAP_DESTROY, Fail, bits, f32  # noqa: E402
from test_move import (FILE_CTOR, I32, MPWU, P, PU64, S, SMAP_EDITOR_INIT, U32, U64, WEIGHT_INDEX,  # noqa: E402
                       WEIGHT_TABLE, WUPM, World, u)
from test_movemap import (GET_PATH_COST, MM_DELETE, MM_DESTROY, MM_INIT, MM_NEW, MM_SIZE, NODE, OPEN_LIST,  # noqa
                          PQ_DESTROY, PU8, MoveMaps, args)
from terrain import FILE_OPEN  # noqa: E402
from packfiles import FILE_CLOSE  # noqa: E402
from winfiles import fst_entries  # noqa: E402

# ai\Move.cpp's GlobalMap, by the probe's numbers (probe_gm).
GM_NEW, GM_DELETE, GM_CALC_AREA = 0x006bd370, 0x006bd390, 0x00654ca0
GM = {0: 0x006bd3b0, 1: 0x006bd480, 2: 0x006bd860, 3: 0x006bf8b0, 4: 0x006bda60, 5: 0x006bdac0, 6: 0x006bdbf0,
      7: 0x006bdd20, 8: 0x006bde50, 9: 0x006be0a0, 10: 0x006be2b0, 11: 0x006be3c0, 12: 0x006be560, 13: 0x006be600,
      14: 0x006be630, 15: 0x006be820, 16: 0x006be880, 17: 0x006be8c0, 18: 0x006be910, 19: 0x006befe0,
      20: 0x006bf060, 21: 0x006bf3b0, 22: 0x006bf6d0, 23: 0x006bf6e0, 24: 0x006bf790, 25: 0x006bf7e0,
      26: 0x006bf830, 27: 0x006bf9f0, 28: 0x006bfb40, 29: 0x006bfbd0, 30: 0x006bfda0, 31: 0x006bfe30,
      32: 0x006bfef0, 33: 0x006c0540, 34: 0x006c0740, 35: 0x006c0820, 36: 0x006c0860, 37: 0x006c0890,
      38: 0x006c08c0, 40: 0x006c0b20, 41: GM_CALC_AREA}
FILE_CREATE = 0x00645940
PATH_FIND_MAP, SIMPLE_RANGE, CUR_PLANET, BLOCK_WALL = 0x007e36f0, 0x0079482c, 0x00807fe8, 0x00794828
MIN_TILE = 0x00807fa8  # minTileR, maxTileR, minTileC, maxTileC
GM_SIZE, DOOR, AREA, STEP, STEPS = 0x58, 0x3b, 0x29, 0x30, 0x50
BUF = 0x1000
REOPEN = 0x006c01c6  # calcPath: a closed door reached again, and cheaper
BUILD_CALLS = 40_000_000_000  # init(ScenarioMap*)'s cap (docstring)
HEAP_EVERY = 25  # calls between systemHeap's compares

SIGNATURES = {
    'probe_gm_new': ([], P), 'probe_gm_delete': ([P], None), 'probe_gm_block': ([P], U32),
    'probe_gm_path_find': ([P], None), 'probe_gm_statics': ([ctypes.POINTER(I32), ctypes.POINTER(I32)], None),
    'probe_gm': ([I32, P, PU64, PU8, PU64, S], I32),
}


class GlobalMaps(MoveMaps):
    def dump_text(self, text):
        """openlist.dbg without its items' row and column: GlobalMap's items carry what the original's stack held
        there (left out of the heap comparison too)."""
        return text and re.sub(r'(?m)^(     (?:row|col): )-?\d+$', r'\1?', text)

    def __init__(self):
        super().__init__()
        for name, (a, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = a, res
        # getPathCost runs as itself (MoveMap's tests stand in for it).
        self.o.stubs.pop(GET_PATH_COST, None)
        self.orig_buf = self.o.alloc(BUF)
        self.port_buf = (ctypes.c_uint8 * BUF)()
        # calcPath's reopen (0x6c01c6, inlined): a closed door reached again more cheaply. Mission maps never take it
        # (their guesses never overestimate); reopen_searches does.
        from unicorn import UC_HOOK_CODE

        def reopened(*_):
            self.seen['reopened'] = self.seen.get('reopened', 0) + 1
        self.o.uc.hook_add(UC_HOOK_CODE, reopened, begin=REOPEN, end=REOPEN)

    def compare_system_heap(self, name):
        """As Moves', less the open list's node words after the key and id (the original's, its stack's), and its
        entries past its items, as MoveMap's test does (test_movemap.py)."""
        o = self.o
        saved = self.extra_masks
        ol = o.r32(OPEN_LIST)
        if ol and o.r32(ol):
            pq, size, count = o.r32(ol), s32(o.r32(ol + 4)), s32(o.r32(ol + 8))
            self.extra_masks = list(saved) + [(pq + 16 * k + 8, 8) for k in range(size + 1)]
            if 0 <= count < size:
                self.extra_masks.append((pq + 16 * (count + 1), 16 * (size - count)))
        try:
            super().compare_system_heap(name)
        finally:
            self.extra_masks = saved

    def same_free_bytes(self, rng):
        """Every free block's bytes the same random ones on both sides. The build leaves some of its blocks' bytes as
        the heap held them (an area's +0x15, the start and goal records before a search, the links' spare room) and
        write puts them in the file; the sides' free bytes otherwise differ (the original's hold its old objects'
        fields, the port's objects live beside their blocks)."""
        for a, n in self.free_blocks(self.sys_orig):
            data = rng.randbytes(n)
            self.o.write(a, data)
            self.port_write(a, data)

    def statics(self, values=None):
        out = (I32 * 6)()
        self.probe.probe_gm_statics(out, (I32 * 6)(*values) if values else None)
        return list(out)

    def orig_statics(self):
        o = self.o
        return [s32(o.r32(MIN_TILE + 4 * k)) for k in range(4)] + [s32(o.r32(BLOCK_WALL)), s32(o.r32(CUR_PLANET))]


class Maps:
    """GlobalMaps on both sides over a World, and PathFindMap."""

    def __init__(self, b, w, rng):
        self.b, self.w, self.rng, self.name = b, w, rng, w.name
        o, p = b.o, b.probe
        self.maps = []  # (original, port)
        self.spare = {}  # original -> whether its areas block has the build's spare record
        # Originals whose doors a calcPath has set since they were last made, read or built: until then their search
        # fields are what the file or the heap held, which calcPath never leaves (MC1-72's mp0707 hang).
        self.searched = set()
        # PathFindMap, as Scenario::init makes it: the MoveMap's constructor, init'd to the simple paths' range.
        self.mm = b.call(MM_NEW, args=(MM_SIZE,))
        self.mm_port = p.probe_mm_new()
        b.check(f'{self.name}: PathFindMap\'s block', hex(self.mm), hex(p.probe_mm_block(self.mm_port)))
        ctor = [0] * 34
        ctor[16:18] = [u(-1)] * 2
        ctor[21:26] = [u(-1)] * 5
        ctor[26:29] = [0xc97423f0] * 3
        ctor[29], ctor[31] = 1, 8
        o.write(self.mm, struct.pack('<34I', *ctor))
        side = s32(o.r32(SIMPLE_RANGE)) * 2 + 1
        b.call(MM_INIT, ecx=self.mm, args=(side, side))
        p.probe_mm(0, self.mm_port, None, args([side, side]), (U64 * 8)(), None)
        o.u32(PATH_FIND_MAP, self.mm)
        p.probe_gm_path_find(self.mm_port)
        # The overlay weights from 0 up (the World's go down to -5: a negative cost makes MoveMap's propogateCost
        # recurse without end on both sides, docs/pathfinding.md).
        index = list(struct.unpack('<75i', o.read(WEIGHT_INDEX, 75 * 4)))
        table = [rng.choice((rng.randrange(0, 40), rng.randrange(0, 3000))) for _ in range(5 * 0x2a3)]
        o.write(WEIGHT_TABLE, struct.pack(f'<{len(table)}i', *table))
        mpwu, wupm = struct.unpack('<2f', o.read(MPWU, 4) + o.read(WUPM, 4))
        p.probe_mv_world(mpwu, wupm, (I32 * 75)(*index), (I32 * len(table))(*table))
        # MovingObject set (setUp calls its getAlignment), the search's flags clear.
        self.set_globals(rng.randrange(len(w.objects)))
        b.live = self.live
        self.calls = 0

    def set_globals(self, moving):
        from test_movemap import CLEAR_BRIDGE, DEBUG_TYPE, FINDING_ESCAPE, GOAL_IS_DOOR, JUMP_ON_BLOCKED, \
            MAX_HPRIME, MOVING, RAM
        b, o, p = self.b, self.b.o, self.b.probe
        o.u32(MOVING, self.w.objects[moving][0])
        o.u32(RAM, 0)
        flags = [0, 0, 0, 0, 0, s32(o.r32(MAX_HPRIME))]
        for addr, v in zip((CLEAR_BRIDGE, JUMP_ON_BLOCKED, FINDING_ESCAPE, DEBUG_TYPE, GOAL_IS_DOOR, MAX_HPRIME),
                           flags):
            o.u32(addr, u(v))
        p.probe_mm_set_globals(self.w.objects[moving][1], None, (I32 * 6)(*flags))

    def live(self):
        r32 = self.b.o.r32
        out = self.w.live_objects() + [(self.mm, MM_SIZE)] + [(g, GM_SIZE) for g, _ in self.maps]
        nodes = r32(self.mm + 0x30)
        if nodes:
            out.append((nodes, r32(self.mm + 0x18) * r32(self.mm + 0x1c) * NODE))
        ol = r32(OPEN_LIST)
        if ol and r32(ol):
            out.append((r32(ol), (s32(r32(ol + 4)) + 1) * 16))
        return out

    # A map made as Scenario::init makes it (the constructor it inlines; +0x48 and +0x4c, which it leaves, 0 as the
    # port's FIX (A)).
    def new(self):
        b, o, p = self.b, self.b.o, self.b.probe
        g = b.call(GM_NEW, args=(GM_SIZE,))
        c = p.probe_gm_new()
        b.check(f'{self.name}: a GlobalMap\'s block', hex(g), hex(p.probe_gm_block(c)))
        words = [0] * 22
        words[4] = 12
        o.write(g, struct.pack('<22I', *words))
        self.maps.append((g, c))
        self.spare[g] = False
        self.compare('made', len(self.maps) - 1)
        return len(self.maps) - 1

    def delete(self, k):
        b, p = self.b, self.b.probe
        g, c = self.maps[k]
        b.call(GM_DELETE, args=(g,))
        p.probe_gm_delete(c)
        self.searched.discard(g)
        del self.maps[k]

    def field(self, k, off):
        return s32(self.b.o.r32(self.maps[k][0] + off))

    # One function on both sides: the original's at its address with orig_args (ecx the map), the port's by number.
    def op(self, k, n, orig_args, port_args, what, file=None, orig_ecx=None):
        b, o, p = self.b, self.b.o, self.b.probe
        g, c = self.maps[k]
        out = (U64 * 8)()
        if n in (0, 3, 13, 15, 40):
            self.searched.discard(g)
        if n == 32 and -1 not in (s32(orig_args[0]), s32(orig_args[1])):
            self.searched.add(g)
        saved, fastfiles.CALLS = fastfiles.CALLS, BUILD_CALLS if n == 3 else fastfiles.CALLS
        try:
            a = b.call(GM[n], ecx=g if orig_ecx is None else orig_ecx, args=orig_args)
        finally:
            fastfiles.CALLS = saved
        r = p.probe_gm(n, c, args(port_args), self.b.port_buf, out, file.encode() if file else None)
        self.calls += 1
        return a, r, out

    def check(self, what, k, a, r):
        self.b.check(f'{self.name}: {what}: the answer', a, r)
        self.compare(what, k)

    def same_buf(self, what, n):
        b = self.b
        orig, port = b.o.read(b.orig_buf, n), bytes(b.port_buf[:n])
        if orig != port:
            j = next(x for x in range(n) if orig[x] != port[x])
            raise Fail(f'{self.name}: {what}: the buffer differs from +{j:#x}: original {orig[j:j + 16].hex()}, '
                       f'port {port[j:j + 16].hex()}')

    def fill_buf(self, n):
        data = self.rng.randbytes(n)
        self.b.o.write(self.b.orig_buf, data)
        ctypes.memmove(self.b.port_buf, data, n)

    def compare(self, what, k):
        b, o, p = self.b, self.b.o, self.b.probe
        what = f'{self.name}: {what}'
        b.take(what)
        b.check(f'{what}: the statics', b.orig_statics(), b.statics())
        ol = o.r32(OPEN_LIST)
        out, dist, door = (I32 * 8)(), (U32 * 104)(), (ctypes.c_uint8 * 0x400)()
        p.probe_mm_globals(out, dist, door)
        b.check(f'{what}: the open list\'s count and size', [s32(o.r32(ol + 8)), s32(o.r32(ol + 4))] if ol else
                [-1, -1], [out[6], out[7]])
        if k is not None and k < len(self.maps):
            g = self.maps[k][0]
            a, c = o.read(g, GM_SIZE), b.port_read(g, GM_SIZE)
            if a != c:
                j = next(x for x in range(0, GM_SIZE, 4) if a[x:x + 4] != c[x:x + 4])
                raise Fail(f'{what}: the GlobalMap\'s +{j:#x}: original {a[j:j + 4].hex()}, port {c[j:j + 4].hex()}')
        if self.calls >= HEAP_EVERY:
            self.calls = 0
            b.compare_system_heap(what)

    # The files.
    def read(self, k, name):
        """init(File*) from a file, as Scenario::init reads the mission's .gmm."""
        b, o = self.b, self.b.o
        b.dump_files(False)
        f = o.alloc(0x60)
        b.call(FILE_CTOR, ecx=f)
        a = s32(b.call(FILE_OPEN, ecx=f, args=(b.cstr(name), 1, 50)))
        self.searched.discard(self.maps[k][0])
        if a == 0:
            a = b.call(GM[1], ecx=self.maps[k][0], args=(f,))
            b.call(FILE_CLOSE, ecx=f)
        else:
            a = -1000
        r = b.probe.probe_gm(1, self.maps[k][1], args([]), b.port_buf, (U64 * 8)(), name.encode())
        b.dump_files(True)
        self.check(f'init({name})', k, a, r)
        self.spare[self.maps[k][0]] = False
        return a

    def write(self, k):
        """write(File*) into a new file on each side, the bytes compared."""
        b, o = self.b, self.b.o
        b.dump_files(False)
        f = o.alloc(0x60)
        b.call(FILE_CTOR, ecx=f)
        a = s32(b.call(FILE_CREATE, ecx=f, args=(b.cstr('o.gmm'),)))
        if a == 0:
            a = b.call(GM[2], ecx=self.maps[k][0], args=(f,))
            b.call(FILE_CLOSE, ecx=f)
        else:
            a = -1000
        r = b.probe.probe_gm(2, self.maps[k][1], args([]), b.port_buf, (U64 * 8)(), b'p.gmm')
        b.dump_files(True)
        self.check('write', k, a, r)
        orig, port = Path('o.gmm').read_bytes(), Path('p.gmm').read_bytes()
        if orig != port:
            j = next((x for x in range(min(len(orig), len(port))) if orig[x] != port[x]), min(len(orig), len(port)))
            raise Fail(f'{self.name}: write: the files differ from {j:#x} (sizes {len(orig)}, {len(port)}): '
                       f'original {orig[j:j + 16].hex()}, port {port[j:j + 16].hex()}')
        self.b.seen['written'] = self.b.seen.get('written', 0) + 1
        return 'o.gmm'

    # The searches and the lookups.
    def num_areas(self, k):
        return self.field(k, 0x1c)

    def num_doors(self, k):
        return self.field(k, 0x20)

    def area(self, k, bad=True):
        n = self.num_areas(k)
        # n is the spare record a build makes (a .gmm's maps have none); past the block the original follows
        # whatever the heap holds after it, which can point out of the heap (the port's FIX (A), in mcgtests).
        if bad and not self.rng.randrange(25):
            return self.rng.choice((-1, n)) if self.spare.get(self.maps[k][0]) else -1
        return self.rng.randrange(max(n, 1))

    def search(self, k):
        rng, b = self.rng, self.b
        s, g = self.area(k), self.area(k)
        # Always a steps buffer, as every caller gives (the original writes the steps through it unchecked).
        self.fill_buf(STEPS * STEP)
        a, r, _ = self.op(k, 32, (s, g, b.orig_buf), [s, g, 1], 'calcPath')
        self.check(f'calcPath({s}, {g})', k, a, r)
        self.same_buf(f'calcPath({s}, {g})\'s steps', STEPS * STEP)
        b.seen['search found' if a > 0 else 'search none'] = b.seen.get('search found' if a > 0 else
                                                                         'search none', 0) + 1
        return a

    # calcPath's propogateCost call (globalmap.cpp): from a closed door m, a link on the side it wasn't entered from
    # to an open door d2 with a cost under 10000 and an hPrime; the side m's own when d2's parent is m, else d2's.
    def propogate_args(self, k, nd):
        o, rng = self.b.o, self.rng
        doors = o.r32(self.maps[k][0] + 0x38)

        def at(d, off, fmt='<i'):
            return struct.unpack(fmt, o.read(doors + d * 0x3b + off, struct.calcsize(fmt)))[0]
        calls = []
        for m in range(nd + 2):
            frm = at(m, 0x27)
            if at(m, 0x2b, '<I') & 3 != 2 or frm not in (0, 1):
                continue
            side = 1 - frm
            links = at(m, 0x17 + side * 4, '<I')
            for j in range(at(m, 0x16 - frm, '<b')):
                d2, _, c2 = struct.unpack('<hbi', o.read(links + j * 7, 7))
                if not 0 <= d2 < nd + 2 or at(d2, 0x7) == 0 or c2 >= 10000 or at(d2, 0x33) == -1:
                    continue
                own = at(d2, 0x23) == m
                from2 = int(at(d2, 0xb + 2, '<h') == at(m, 0xb + side * 2, '<h'))
                calls.append((d2, c2, side if own else from2, at(m, 0x2f)))
        if not calls:
            return None
        d2, c2, side, g = rng.choice(calls)
        return d2, c2, side, max(0, g - rng.choice((0, 0, rng.randrange(max(g // 2, 1)))))

    def point(self):
        w = self.w
        return w.point(margin=self.rng.choice((0.0, 0.0, 50.0)))

    def other(self, k):
        rng, b, o = self.rng, self.b, self.b.o
        nd = self.num_doors(k)
        what = rng.randrange(14)
        if what == 0:
            p1, p2 = self.point(), self.point()
            self.fill_buf(STEPS * STEP)
            a, r, _ = self.op(k, 34, tuple(bits(v) for v in p1 + p2) + (b.orig_buf,),
                              [bits(v) for v in p1 + p2] + [1], 'calcPath(vectors)')
            self.check(f'calcPath({p1}, {p2})', k, a, r)
            self.same_buf('calcPath(vectors)\'s steps', STEPS * STEP)
            return 'search (positions)'
        # The cost table: a .gmm's, or write's; a fresh build has none, and the original reads (and closeArea
        # writes) it through address 0 (the port's FIX (A), in mcgtests).
        has_table = self.field(k, 0x48) != 0
        if what == 1 and has_table:
            s, g = self.area(k), self.area(k)
            a, r, _ = self.op(k, 35, (s, g), [s, g], 'getPathCost')
            self.check(f'getPathCost({s}, {g})', k, a, r)
            return 'cost'
        if what == 2 and nd:
            d, ar = rng.randrange(nd + 2), self.area(k, False)
            a, r, _ = self.op(k, 24, (d, ar), [d, ar], 'exitDirection')
            self.check(f'exitDirection({d}, {ar})', k, a, r)
            return 'exit'
        if what == 3:
            ar = self.area(k, False)
            n = s32(o.r32(o.r32(self.maps[k][0] + 0x34) + ar * AREA + 0xc)) & 0xff
            n = n - 256 if n > 127 else n
            if n > 0:
                door = rng.randrange(n)
                self.fill_buf(DOOR)
                a, r, _ = self.op(k, 25, (ar, door, b.orig_buf), [ar, door, 1], 'getDoorTiles')
                self.check(f'getDoorTiles({ar}, {door})', k, 0, 0)
                self.same_buf('getDoorTiles', DOOR)
                return 'door tiles'
        if what == 4:
            # A made-up map is smaller than the land: its last vertex row or column would put the height's
            # triangle past its cells (docstring).
            end = -3 if 'made-up' in self.w.name else 3
            cell = (rng.randrange(-3, self.w.height * 3 + end), rng.randrange(-3, self.w.width * 3 + end))
            ret = o.alloc(12)
            c = o.alloc(8)
            o.write(c, struct.pack('<2i', *cell))
            a, r, out = self.op(k, 26, (ret, 0, 0, c), [0, 0, 1, cell[0], cell[1]], 'getDoorWorldPos')
            port = struct.unpack('<3f', struct.pack('<3I', *(v & 0xffffffff for v in out[:3])))
            got = struct.unpack('<3f', o.read(ret, 12))
            for axis, a_, c_ in zip('xy', got, port):
                b.close(f'{self.name}: getDoorWorldPos({cell}).{axis}', a_, c_, rel=1e-6)
            # z is getTerrainElevation's, held as in test_move.py to 1e-5 of the corners' heights: a made-up map's
            # random levels make steep triangles whose sums lose digits at that scale.
            elev = struct.unpack('<f', o.read(0x00809f28, 4))[0]  # Terrain::metersPerElevLevel
            scale = max(1.0, abs(got[2]), (0x3f + s32(o.r32(o.r32(GAME_MAP) + 0xc))) * elev)
            if abs(got[2] - port[2]) > 1e-5 * scale:
                raise Fail(f'{self.name}: getDoorWorldPos({cell}).z: original {got[2]}, port {port[2]}')
            self.compare('getDoorWorldPos', k)
            return 'door position'
        if what == 5 and nd:
            g = self.area(k, False)
            a, r, _ = self.op(k, 29, (g,), [g], 'setGoalDoor')
            self.check(f'setGoalDoor({g})', k, 0, 0)
            for _ in range(3):
                d = rng.randrange(nd + 2)
                a, r, _ = self.op(k, 31, (d,), [d], 'calcHPrime')
                self.check(f'calcHPrime({d})', k, a, r)
            a, r, _ = self.op(k, 30, (g,), [g], 'resetGoalDoor')
            self.check(f'resetGoalDoor({g})', k, 0, 0)
            return 'hprime'
        if what == 6 and nd:
            s = self.area(k, False)
            for n in (27, 28):
                a, r, _ = self.op(k, n, (s,), [s], 'set/resetStartDoor')
                self.check(f'{"set" if n == 27 else "reset"}StartDoor({s})', k, 0, 0)
            return 'start door'
        if what == 7 and nd and o.r32(OPEN_LIST):
            # As calcPath calls it on what the last search left: a closed door reached for g (its own, or less, as if
            # found cheaper), and a link out of it. Made-up doors, sides and g's can recurse without end on some
            # maps' door graphs (MouseTrp's, MCXS0404's: MC1-15), which calcPath never passes. Only after a calcPath on
            # this map: a freshly read or built map's search fields are garbage, and a garbage hPrime under the open
            # list's key minimum sends the original's upHeap round for ever (the port's FIX (bug)).
            if self.maps[k][0] not in self.searched:
                return 'propogate (no search yet)'
            call = self.propogate_args(k, nd)
            if call is None:
                return 'propogate (no closed door)'
            d, cost, side, g = call
            a, r, _ = self.op(k, 33, (d, cost, side, g), [d, cost, side, g], 'propogateCost')
            self.check(f'propogateCost({d}, {cost}, {side}, {g})', k, 0, 0)
            return 'propogate'
        if what == 8:
            ar = self.area(k, False)
            a, r, _ = self.op(k, 16, (ar,), [ar], 'numAreaDoors')
            self.check(f'numAreaDoors({ar})', k, a, r)
            if 0 < a < BUF // 3:
                self.fill_buf(a * 3)
                a2, r2, _ = self.op(k, 17, (ar, b.orig_buf), [ar, 0], 'getAreaDoors')
                self.check(f'getAreaDoors({ar})', k, 0, 0)
                self.same_buf('getAreaDoors', a * 3)
            return 'area doors'
        if what == 9:
            row, col = rng.randrange(self.w.height), rng.randrange(self.w.width)
            a, r, _ = self.op(k, 41, (row, col), [row, col], 'calcArea')
            self.check(f'calcArea({row}, {col})', k, a, r)
            return 'area'
        if what in (10, 11) and nd:
            d = rng.randrange(nd)
            n = 37 if rng.randrange(3) else 36
            a, r, _ = self.op(k, n, (d,), [d], 'open/closeDoor')
            self.check(f'{"close" if n == 37 else "open"}Door({d})', k, 0, 0)
            return 'doors'
        if what == 12 and has_table and not rng.randrange(8):
            ar = self.area(k, False)
            a, r, _ = self.op(k, 38, (ar,), [ar], 'closeArea')
            self.check(f'closeArea({ar})', k, 0, 0)
            return 'close area'
        return None

    def run(self, k, rounds):
        for _ in range(rounds):
            what = 'search' if self.rng.randrange(3) == 0 else self.other(k)
            if what == 'search':
                self.search(k)
            elif what:
                self.b.seen[what] = self.b.seen.get(what, 0) + 1

    def destroy(self, k):
        a, r, _ = self.op(k, 40, (), [], 'destroy')
        self.spare[self.maps[k][0]] = False
        self.check('destroy', k, 0, 0)
        self.delete(k)
        self.compare('deleted', None)

    def teardown(self):
        b, o, p = self.b, self.b.o, self.b.probe
        while self.maps:
            self.destroy(len(self.maps) - 1)
        b.call(MM_DESTROY, ecx=self.mm)
        b.call(MM_DELETE, args=(self.mm,))
        p.probe_mm(16, self.mm_port, None, args([]), (U64 * 8)(), None)
        p.probe_mm_delete(self.mm_port)
        o.u32(PATH_FIND_MAP, 0)
        p.probe_gm_path_find(None)
        ol = o.r32(OPEN_LIST)
        if ol:
            b.call(PQ_DESTROY, ecx=ol)
            o.u32(OPEN_LIST, 0)
        p.probe_mm_drop_open_list()
        b.live = self.w.live_objects
        self.w.compare('maps deleted')


def set_flags(b, planet, block_walls):
    o = b.o
    o.u32(CUR_PLANET, planet)
    o.u32(BLOCK_WALL, block_walls)
    b.statics(b.statics()[:4] + [block_walls, planet])


GMM_VERSION = 0x22569


def gmm_version(b, name):
    """The first word of data\\terrain\\<name>.gmm, unpacked by the port's LZDecomp; None when there is none."""
    fst = archives()['TERRAIN.FST']
    for off, packed, size, entry in fst_entries(fst):
        if entry.lower() == f'data\\terrain\\{name}.gmm'.lower():
            raw = Path(fst).read_bytes()[off:off + packed]
            if packed != size:
                out = ctypes.create_string_buffer(size + 1024)
                b.probe.probe_lzdecomp(out, raw, packed)
                raw = out.raw
            return struct.unpack_from('<i', raw)[0]
    return None


def mission(b, rng, name, rounds, reopen=0):
    """The mission's .gmm, searched."""
    w = World(b, rng, name)
    m = Maps(b, w, rng)
    set_flags(b, 0, 1)
    k = m.new()
    # init(File*)'s Fatal on a bad version ends the game; the harness's returns and the original reads on (docstring).
    if gmm_version(b, name) not in (None, GMM_VERSION):
        b.seen['.gmm without the version'] = b.seen.get('.gmm without the version', 0) + 1
    elif m.read(k, f'data\\terrain\\{name}.gmm') == 0:
        b.seen['areas'] = b.seen.get('areas', 0) + m.num_areas(k)
        b.seen['doors'] = b.seen.get('doors', 0) + m.num_doors(k)
        m.run(k, rounds)
        if reopen:
            reopen_searches(b, m, k, random.Random(f'{name} reopen'), reopen)
    m.teardown()
    w.teardown()


def reopen_searches(b, m, k, rng, searches):
    """calcPath's reopen (a closed door reached again more cheaply, the cost spread on through propogateCost), which
    a mission's .gmm never reaches: its link costs are cell searches' (tens to thousands), its guess a few sectors, so
    the guess never overestimates and A* never closes a door before its cheapest way. Here every link under 10000
    costs 1 to 3 on both sides, so a guess of sectors overestimates: a door closes through a link that looks
    cheap by the guess, and a cheaper way to it turns up later."""
    o = b.o
    doors = o.r32(m.maps[k][0] + 0x38)
    for d in range(m.num_doors(k)):
        rec = doors + d * DOOR
        for side in (0, 1):
            links, n = o.r32(rec + 0x17 + 4 * side), struct.unpack('<b', o.read(rec + 0x15 + side, 1))[0]
            for j in range(n):
                at = links + j * 7 + 3
                if s32(o.r32(at)) < 10000:
                    data = struct.pack('<i', rng.randrange(1, 4))
                    o.write(at, data)
                    b.port_write(at, data)
    m.compare('cheap links', k)
    saved, m.rng = m.rng, rng
    try:
        for _ in range(searches):
            # The open list's entries past its items, the start door on both sides. A reopen spreads its saving to a
            # door on the open list, whose key is changed at the door's number (quirk): past the items, that entry
            # rises into the list and comes off it. There the original's held what the heap held before the list,
            # and earlier searches' doors (garbage to this search: a door not reached has no side), so it read wild.
            # The start comes off harmlessly: its links are followed again.
            ol = o.r32(OPEN_LIST)
            if ol and o.r32(ol):
                pq, size = o.r32(ol), s32(o.r32(ol + 4))  # maxItems, the block's nodes
                stale = (struct.pack('<2i', 1000000, m.num_doors(k)) + bytes(8)) * (size - 1)
                o.write(pq + 16, stale)
                b.port_write(pq + 16, stale)
            m.search(k)
    finally:
        m.rng = saved
    b.compare_system_heap(f'{m.name}: the reopen searches')


def steps(b, rng, m, name):
    """The build's steps alone, on a fresh map over GameMap."""
    k = m.new()
    b.same_free_bytes(rng)
    rows = m.w.height - m.w.height % 10
    a, r, _ = m.op(k, 0, (rows, rows), [rows, rows], 'init(rows, cols)')
    m.check(f'init({rows}, {rows})', k, 0, 0)
    dim = 10
    for _ in range(12):
        sr, sc = rng.randrange(rows // dim), rng.randrange(rows // dim)
        box = [sr * dim, sr * dim + dim, sc * dim, sc * dim + dim]
        b.o.write(MIN_TILE, struct.pack('<4i', box[0], box[1], box[2], box[3]))
        b.statics(box + b.statics()[4:])
        n = rng.randrange(5, 10)
        row, col = rng.randrange(box[0] - 1, box[1] + 1), rng.randrange(box[2] - 1, box[3] + 1)
        area = rng.randrange(0, 50)
        a, r, _ = m.op(k, n, (m.w.gm, row, col, area), [row, col, area], 'a fill')
        m.check(f'fill {n}({row}, {col}, {area})', k, a, r)
    # The areas on a map of their own (the fills' numbers aren't its: calcAreas would set sectors past its areas).
    m.destroy(k)
    k = m.new()
    a, r, _ = m.op(k, 0, (rows, rows), [rows, rows], 'init(rows, cols)')
    m.check(f'init({rows}, {rows})', k, 0, 0)
    for sr in range(min(2, rows // dim)):
        a, r, _ = m.op(k, 10, (m.w.gm, sr, sr), [sr, sr], 'calcSectorAreas')
        m.check(f'calcSectorAreas({sr}, {sr})', k, 0, 0)
    a, r, _ = m.op(k, 11, (m.w.gm,), [], 'calcAreas')
    m.spare[m.maps[k][0]] = True
    m.check('calcAreas', k, 0, 0)
    row, col = rng.randrange(rows), rng.randrange(rows)
    a, r, _ = m.op(k, 4, (row, col, 0), [row, col, 0], 'setTempArea')
    m.check(f'setTempArea({row}, {col})', k, a, r)
    a, r, _ = m.op(k, 13, (), [], 'beginDoorProcessing')
    m.check('beginDoorProcessing', k, 0, 0)
    doors = []
    for _ in range(20):
        d = doors[rng.randrange(len(doors))] if doors and rng.randrange(3) == 0 else \
            [rng.randrange(m.num_areas(k) or 1), rng.randrange(m.num_areas(k) or 1), rng.randrange(rows),
             rng.randrange(rows), rng.randrange(3), rng.randrange(3), rng.randrange(1, 30), rng.choice((1, 2))]
        doors.append(d)
        a, r, _ = m.op(k, 14, tuple(d), d, 'addDoor')
        m.check(f'addDoor{tuple(d)}', k, 0, 0)
    a, r, _ = m.op(k, 15, (), [], 'endDoorProcessing')
    m.check('endDoorProcessing', k, 0, 0)
    a, r, _ = m.op(k, 22, (m.w.gm, 0, 0), [0, 0], 'calcSectorPaths')
    m.check('calcSectorPaths', k, 0, 0)
    # The doors' links none, as calcDoorLinks starts them (the build always runs it next): destroy frees them.
    doors = b.o.r32(m.maps[k][0] + 0x38)
    for i in range(m.num_doors(k) + 2):
        b.o.write(doors + i * DOOR + 0x17, bytes(8))
        b.port_write(doors + i * DOOR + 0x17, bytes(8))
    m.destroy(k)
    b.seen['steps'] = b.seen.get('steps', 0) + 1


def build(b, rng, m, rounds, label):
    """The build over GameMap, written straight away (as the map tool wrote the .gmm files), read back, and both
    searched. Not written after a search: a search leaves its start and goal records' link counts at its areas'
    (setStartDoor's), not the build's, so write saves fewer links than numDoorLinks says and the file reads back
    misaligned (the original then writes past the links' block); and a second write leaves the first one's cost
    table in the heap. The game never writes a map (docs/pathfinding.md)."""
    set_flags(b, rng.choice((0, 0, 1)), rng.choice((0, 1, 1)))
    k = m.new()
    b.same_free_bytes(rng)
    a, r, _ = m.op(k, 3, (b.gamemap, 0, 0, u(-1), u(-1)), [0, 0, -1, -1], 'init(map)')
    m.spare[m.maps[k][0]] = True
    m.check(f'{label}: init(GameMap, 0, 0, -1, -1)', k, a, r)
    b.seen['built areas'] = b.seen.get('built areas', 0) + m.num_areas(k)
    b.seen['built doors'] = b.seen.get('built doors', 0) + m.num_doors(k)
    k2 = None
    if m.num_areas(k) <= 120:
        name = m.write(k)
        k2 = m.new()
        m.read(k2, name)
    m.run(k, rounds)
    if k2 is not None:
        m.run(k2, rounds // 2)
        m.destroy(k2)
    m.destroy(k)


def made_up_map(b, rng, name, rounds):
    """A made-up square map in GameMap's place (the editor's init), its cells random with bridges, the build on it."""
    from test_movemap import made_up_map as _  # noqa: F401 (the same steps as MoveMap's)
    o, p = b.o, b.probe
    side = rng.randrange(2, 5) * 10  # 20 to 40: a bigger random map has thousands of links
    real = b.gamemap
    block = b.call(HEAP_MALLOC, ecx=b.sys_orig, args=(0x978,))
    b.call(SMAP_EDITOR_INIT, ecx=block, args=(side, side))
    c = p.probe_mv_editor_map(side, side)
    b.check(f'{name}: the made-up map\'s block', hex(block), hex(c))
    o.u32(GAME_MAP, block)
    b.extra_masks = [(real, 0x978)]
    b.gamemap = block
    cells = [[rng.choice((0xffffc000, 0xffffc000, 0xffffc000, 0xffffc000, rng.randrange(1 << 32),
                          0x55554000 | rng.randrange(1 << 14))) & ~0x2000,
              rng.choice((0, 0, 0, 0, rng.randrange(1 << 32) & ~0x7f | rng.choice((0x3c, 0x3e, rng.randrange(75)))))]
             for _ in range(side * side)]
    for c_ in cells:
        if rng.randrange(20) == 0:
            c_[0] = c_[0] & ~0x7f | rng.choice((0x29, 0x2a))
    # Bridges: lines of one bridge overlay, north-south or east-west.
    for _ in range(rng.randrange(1, 6)):
        ov = rng.choice((0x25, 0x27, 0x37, 0x39))
        ns = ov in (0x25, 0x37) if rng.randrange(6) else ov not in (0x25, 0x37)
        r0, c0, n = rng.randrange(side), rng.randrange(side), rng.randrange(2, 9)
        for j in range(n):
            r_, c2 = (r0 + j, c0) if ns else (r0, c0 + j)
            if r_ < side and c2 < side:
                cells[r_ * side + c2] = [0xffffc000, ov]
    raw = b''.join(struct.pack('<2I', w0, w1) for w0, w1 in cells)
    o.write(o.r32(block), raw)
    ctypes.memmove(p.probe_smap_cells(), raw, len(raw))
    w = World(b, rng, f'{name} made-up {side}x{side}')
    m = Maps(b, w, rng)
    steps(b, rng, m, name)
    build(b, rng, m, rounds, f'{side}x{side}')
    m.teardown()
    w.teardown()
    b.call(SMAP_DESTROY, ecx=block)
    b.call(HEAP_FREE, ecx=b.sys_orig, args=(block,))
    p.probe_mv_editor_map(0, 0)
    o.u32(GAME_MAP, real)
    b.gamemap = real
    b.extra_masks = []
    b.gamemap = real
    b.extra_masks = []
    b.compare_system_heap(f'{name}: after the made-up map')


def run(names, rounds, seed, build_real=False, reopen=0):
    """Each map its own random stream, from the seed and its name, so a run of some of the maps does just what the
    whole sweep does on them; a line a map as it finishes (its phases and their seconds), so a stall shows its map."""
    b = GlobalMaps()
    done = 0
    try:
        for name in names:
            rng = random.Random(f'{seed} {name}')
            took, t = [], time.monotonic()

            def lap(phase):
                nonlocal t
                took.append(f'{phase} {time.monotonic() - t:.1f} s')
                t = time.monotonic()

            r = b.load(name)
            if r == 0:
                b.dump_files(True)
                mission(b, rng, name, rounds, reopen)
                lap('mission')
                if build_real:
                    w = World(b, rng, name)
                    m = Maps(b, w, rng)
                    if w.height == w.width and w.height % 10 == 0:
                        build(b, rng, m, rounds // 4, 'the mission\'s map')
                    m.teardown()
                    w.teardown()
                    lap('build')
                made_up_map(b, rng, name, rounds // 2)
                b.dump_files(False)
                lap('made-up map')
            b.unload(name, r == 0)
            done += 1
            print(f'{name}: ' + (', '.join(took) if took else f'not loaded ({r})'), flush=True)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    return b, done


MAPS = ('Achilles', 'Bakwoods', 'm0506')
REOPEN_SEARCHES = 60  # a mission's searches after its links are made cheap (reopen_searches)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    b, done = run(MAPS, rounds, 7401, reopen=REOPEN_SEARCHES)
    if not b.seen.get('reopened'):
        finish(False, 'FAIL: the reopen case (reopen_searches): the original never reached calcPath\'s reopen '
                      f'({REOPEN:#x})')
    seen = ', '.join(f'{k} {v}' for k, v in sorted(b.seen.items()))
    finish(True, f'{done} maps and their made-up ones, {rounds} rounds each ({seen}), {b.calls} calls into the '
                 f'original: the port matched the original')


if __name__ == '__main__':
    main()
