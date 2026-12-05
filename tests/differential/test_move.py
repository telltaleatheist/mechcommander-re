"""The map units move on (docs/pathfinding.md), against the original x86: the scenario map's cells, the object map,
the move chunks, the paths and the path manager, on missions' maps and small made-up ones. test_move_all.py does
every map.

    .venv/bin/python tests/differential/test_move.py [rounds]

Each map is loaded on both sides as test_terrain.py loads it; then, on it and on a made-up map (the editor's init, of
a random size, its cells random), `rounds` random calls on a world stood in for on both sides: movers (BigGameObjects
with a pilot, a type, a weight class, a jump, a name), real pilots with no vehicle (MechWarriors: the port's class,
the original's layout), the mech lists, the long-range map's areas, an object map, a path manager, four paths and
three chunks:

- the lookups (worldCoordToMapCoord and Tile, mapTileCellToWorldPos, mapCellToWorldPos, relativePositionToPoint,
  calcTileTypeFromIndex and calcOverlayTypeFromIndex over every index, cellFacing);
- the cells (spreadState, placeObject, placeObjects, updateMovingObjects, restorePreservedMap, getLOS, getLOF, the
  mines, lineOfSight, lineOfFire, lineOfSensor, getOverlayWeight, isLRBlocked);
- the object map (addObject, updateObject on the map and off it, removeObject, getNumObjects,
  getNumSensorBlockingObjects, destroy);
- the paths (init, clear, destroy, getDistanceLeft, mark, unmark, lock, isLocked, isBlocked, crossesBridge,
  crossesTile, the gates, setMoveChunk, getMoveChunk, setDestination) on random steps and walks;
- the chunks (init, both builds, pack, unpack, equalTo, DebugMoveChunk) on random paths, words and bytes;
- the path manager (request, remove by pilot and by record, calcPath, update).

After each: the answer, the asserts and Fatals, mvchunk.dbg's text (and ExceptionGameMsg), the module's globals, the
map's cells, pathMap and saved cells, each object's record and each pilot's request, every path's and chunk's bytes; systemHeap byte for byte (the object map, its rows and records, the manager, the paths and
chunks) every 50 calls and at the end.

Not compared (each a FIX (A) guard, checked on the port alone in mcgtests): more than 300 saved cells, a side or an
overlay past getOverlayWeight's tables, an object, a step or a chunk's cell off its map or the tables, a list or map
not made, a full path manager.

What doesn't reach calcMovePath here: the path manager's calcPath with a pilot that has a vehicle. The world's movers
are stand-ins (BigGameObjects, not Movers), so every pilot here has none and calcPath only takes the request out;
the original's calcMovePath is stubbed to fail if it is ever reached. calcPath into a real calcMovePath is
test_mover_paths.py's, whose movers and pilots are real.
"""
import ctypes
import math
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32  # noqa: E402
from original import finish  # noqa: E402
from terrain import (GAME_MAP, HEAP_FREE, HEAP_MALLOC, SMAP_DESTROY, SMAP_TO_MAP, Fail, Terrains, bits,  # noqa: E402
                     f32)

# ai\Move.cpp.
TO_MAP_COORD, TO_MAP_TILE, REL_POINT, TILE_CELL_POS, CELL_POS = 0x006b8eb0, 0x006b8f30, 0x006b8fb0, 0x006b93f0, \
    0x006b9440
TILE_TYPE, OVERLAY_TYPE, LR_BLOCKED, CELL_FACING = 0x006b9b40, 0x006b9e80, 0x006bdf80, 0x006c1470
SMAP_EDITOR_INIT, SPREAD, PLACE, PLACE_ALL, UPDATE_MOVING, RESTORE = 0x006b96a0, 0x006ba070, 0x006ba190, 0x006ba210, \
    0x006ba4c0, 0x006ba500
GET_LOS, IS_MINE, CLAN_MINE, GET_LOF, LOS, LOF, LOSENSOR, OVERLAY_WEIGHT = 0x006baa80, 0x006baaf0, 0x006bab30, \
    0x006bab70, 0x006bac10, 0x006bae00, 0x006baf30, 0x006bb1d0
OM_NEW, OM_DELETE, OM_INIT, OM_ADD, OM_UPDATE, OM_REMOVE, OM_COUNT, OM_SENSOR, OM_DESTROY = 0x006bb430, 0x006bb450, \
    0x006bb470, 0x006bb4d0, 0x006bb5f0, 0x006bb900, 0x006bb960, 0x006bb9b0, 0x006bba50
DEBUG_CHUNK, CH_NEW, CH_DELETE, CH_INIT, CH_BUILD, CH_BUILD_POS, CH_PACK, CH_UNPACK, CH_EQUAL = 0x006bbaa0, \
    0x006bc060, 0x006bc090, 0x0065b5b0, 0x006bc0c0, 0x006bc5f0, 0x006bc660, 0x006bc710, 0x006bc8d0
PATH_NEW, PATH_DELETE = 0x006bc9b0, 0x006bc9e0
# MovePath's, by the probe's number.
PATH_FUNCTIONS = {0: 0x006bca10, 1: 0x006bca40, 2: 0x006bca80, 3: 0x006bca90, 4: 0x006bcaf0, 5: 0x006bcb70,
                  6: 0x006bcbf0, 7: 0x006bcc90, 8: 0x006bcd40, 9: 0x006bce00, 10: 0x006bcee0, 11: 0x006bcf40,
                  12: 0x006bcf50, 13: 0x006bcf60, 14: 0x006bcfd0, 15: 0x006bd0d0, 16: 0x006c39b0}
PM_NEW, PM_DELETE, PM_INIT, PM_DESTROY, PM_REMOVE_REC, PM_REMOVE, PM_REQUEST, PM_CALC, PM_UPDATE = 0x006bd0e0, \
    0x006bd100, 0x006bd120, 0x006bd180, 0x006bd190, 0x006bd1f0, 0x006bd230, 0x006bd310, 0x006bd350
CALC_MOVE_PATH, FATAL, ASSERT, CFLTCVT_INIT = 0x006a3a30, 0x00644180, 0x00644250, 0x0075f92b
FILE_NEW, FILE_DELETE, FILE_CTOR, FILE_DTOR, FILE_WRITE_STRING = 0x006453a0, 0x006453d0, 0x00645400, 0x00645450, \
    0x006466b0
# The globals.
GLOBAL_MOVE_MAP, OBJECT_MAP, PATH_MANAGER = 0x00807fdc, 0x00807fe0, 0x00807fe4
UNPACK_ERR, NUM_PATHS, PRESERVE, MAX_STEPS = 0x00807fb8, 0x00807ff0, 0x00808010, 0x0080801c
WEIGHT_INDEX, WEIGHT_TABLE, MPWU, WUPM = 0x00803abc, 0x00804728, 0x007a1c20, 0x007a1c1c
CHUNK_DEBUG_MSG, EXCEPTION_MSG, CLAN_LIST, IS_LIST, UNIT_X = 0x007dd100, 0x0080bb04, 0x007e371c, 0x007e3720, \
    0x007d8f30
ROW_SHIFT, COL_SHIFT = 0x00794838, 0x00794840
VT_BIG = 0x0077c520
# A stand-in mover's image: BigGameObject's fields, then what the hooks read.
OBJ_SIZE, OBJ_NAME, OBJ_CANT_RUN, OBJ_JUMPING, OBJ_GOAL, OBJ_PILOT, OBJ_WEIGHT = 0x900, 0xc4, 0x8a8, 0x8b4, 0x8b8, \
    0x8f0, 0x8f4
PILOT_SIZE, PILOT_PATHS, PILOT_RUN, PILOT_REQUEST = 0x1e5c, 0x1dac, 0x1dd0, 0x1e40
PATH_SIZE, CHUNK_SIZE, MAX_STEPS_PER_PATH = 0x1610, 0x58, 200

I32, U32, U64, F, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_uint64, ctypes.c_float, ctypes.c_void_p, \
    ctypes.c_char_p
PI32, PU32, PU64, PI64 = ctypes.POINTER(I32), ctypes.POINTER(U32), ctypes.POINTER(U64), ctypes.POINTER(ctypes.c_int64)
SIGNATURES = {
    'probe_mv_setup': ([], None), 'probe_mv_world': ([F, F, PI32, PI32], None), 'probe_mv_type': ([I32, F], P),
    'probe_mv_object': ([U32], P), 'probe_mv_object_set': ([P, PI32, ctypes.POINTER(F), P, P, P, S], None),
    'probe_mv_object_record': ([P], U32), 'probe_mv_pilot': ([U32], P), 'probe_mv_pilot_set': ([P, I32], None),
    'probe_mv_pilot_request': ([P], U32), 'probe_mv_pilot_unrequest': ([P], None),
    'probe_mv_lists': ([I32, P, P], None),
    'probe_mv_global': ([I32, I32, I32, I32, P], None), 'probe_mv_clear': ([], None),
    'probe_mv_editor_map': ([I32, I32], U32), 'probe_mv_preserved': ([PU32, I32], None),
    'probe_mv_map': ([I32, PU64, PU64], I32), 'probe_mv_objmap': ([I32, P, I32, I32], I32),
    'probe_mv_path_new': ([], P), 'probe_mv_path_delete': ([P], None), 'probe_mv_chunk_new': ([], P),
    'probe_mv_chunk_delete': ([P], None), 'probe_mv_address': ([P], U32),
    'probe_mv_path': ([I32, P, P, PU64, PU64], I32), 'probe_mv_chunk': ([I32, P, P, P, P, PU64], I32),
    'probe_mv_manager': ([I32, P, I32, U32, F, I32], I32), 'probe_mv_globals': ([PI32], None),
    'probe_mv_take': ([S, S, S], I32), 'probe_mv_asserts_size': ([], I32), 'probe_smap_cells': ([], P),
    'probe_smap_path_map': ([], P),
}


def u(v):
    return v & 0xffffffff


def words(values):
    a = (U64 * 16)()
    for k, v in enumerate(values):
        a[k] = (v or 0) & 0xffffffffffffffff  # ints (their low word read), float bits, the port's pointers
    return a


class Moves(Terrains):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o, p = self.o, self.probe
        self.orig_asserts, self.orig_file = [], [None, None]
        o.stubs[ASSERT] = (self.orig_assert, 0)  # Terrains' stub replaced, not hooked twice
        # packfiles' stub replaced, not hooked twice (two hooks both return, popping the caller's arguments).
        o.stubs[FATAL] = (lambda o: self.orig_asserts.append(f'F {o.arg(0):08X} - {self.text(o.arg(1))}'), 0)
        # The pilots have no vehicle (the movers aren't Movers): calcPath never reaches calcMovePath (docstring).
        o.stub_function(CALC_MOVE_PATH, self.calc_move_path, 12)
        # The dump's File, stood in for only while a map is loaded (the map's own files are real): the stubs made
        # once, swapped in and out.
        vt = o.alloc(0x40)
        # Each create starts the file afresh (openlist.dbg keeps the last dump); its strings are added up.
        o.stub_import(vt + 8, lambda o: self.orig_file.__setitem__(slice(0, 2), [self.text(o.arg(0)), None]), 4)
        o.stub_import(vt + 0xc, lambda o: 0)

        def ctor(o):
            o.u32(o.ecx, vt)
            return o.ecx
        self.file_stubs = {FILE_NEW: (lambda o: o.alloc(0x4c), 0), FILE_CTOR: (ctor, 0),
                           FILE_WRITE_STRING: (lambda o: self.orig_file.__setitem__(
                               1, (self.orig_file[1] or '') + self.text(o.arg(0))), 4),
                           FILE_DTOR: (lambda o: 0, 0), FILE_DELETE: (lambda o: 0, 0)}
        for addr, (fn, pop) in self.file_stubs.items():
            o.stub_function(addr, fn, pop)
            del o.stubs[addr]
        self.call(CFLTCVT_INIT)
        # The movers' vtable: BigGameObject's, getPilot and getOverlayWeightClass from the image.
        self.vtable = o.alloc(0x210)
        o.write(self.vtable, o.read(VT_BIG, 0x1d0))
        o.stub_import(self.vtable + 0x110, lambda o: o.r32(o.ecx + OBJ_PILOT))
        o.stub_import(self.vtable + 0x204, lambda o: o.r32(o.ecx + OBJ_WEIGHT))
        o.write(UNIT_X, struct.pack('<12f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0))
        self.row_shift = struct.unpack('<8b', o.read(ROW_SHIFT, 8))
        self.col_shift = struct.unpack('<8b', o.read(COL_SHIFT, 8))
        p.probe_mv_setup()
        self.extra_masks = []
        self.live = None  # the world's objects in systemHeap, (address, size)
        # Records addObject made, whose map cell (+0x14, +0x18) is what their block held before (a quirk): there the
        # sides differ where the heap's free bytes did (unread, left out) until updateObject sets it.
        self.fresh = set()
        self.ops = 0
        self.seen = {}

    def calc_move_path(self, o):
        raise Fail(f'the original reached calcMovePath (pilot {o.ecx:#x}), which a pilot with no vehicle never does')

    def orig_assert(self, o):
        if o.arg(0) == 0:
            self.orig_asserts.append(f'A {o.arg(1):08X} - {self.text(o.arg(2))}')
        return 0

    def dump_files(self, on):
        for addr, stub in self.file_stubs.items():
            if on:
                self.o.stubs[addr] = stub
            else:
                self.o.stubs.pop(addr, None)

    def slack(self, heap, objects):
        """The bytes of each live object's block past the object: what the block held before, which nothing reads
        (where an earlier load left different names there on the two sides, they differ)."""
        r32 = self.o.r32
        at, end, out, objects = r32(heap + 0x1c), r32(heap + 0x20), [], sorted(objects)
        while at < end and objects:
            size = r32(at) & ~1
            if size == 0:
                break
            for a, n in objects:
                if at < a < at + size and a + n < at + size:
                    out.append((a + n, at + size - a - n))
            at += size
        return out

    def compare_system_heap(self, name):
        """As Terrains', less a made-up map's object and the loaded one's while it is set aside."""
        r32 = self.o.r32
        masks = list(self.extra_masks)
        tt, mbm = r32(0x00809ee8), r32(0x00809ee0)
        files = ([r32(tt + 0x10), r32(tt + 0x14)] if tt else []) + ([r32(mbm + 0x30)] if mbm else [])
        masks += [(f, 0x6c) for f in files if f]
        if self.gamemap:
            masks.append((self.gamemap, 0x978))
        masks += self.free_blocks(self.sys_orig)
        masks += self.slack(self.sys_orig, self.live() if self.live else [])
        masks += [(r + 0x14, 8) for r in self.fresh]
        self.compare_user_heap(f'{name}: systemHeap', self.sys_orig, self.sys_port)
        self.heap_memory(f'{name}: systemHeap', self.sys_orig, self.sys_port, masks)

    def dump_text(self, text):
        """A dump's text as compared (test_globalmap.py leaves some words out)."""
        return text

    # What each side reported.
    def take(self, what):
        p = self.probe
        a, n, t = ctypes.create_string_buffer(p.probe_mv_asserts_size()), ctypes.create_string_buffer(64), \
            ctypes.create_string_buffer(0x100000)  # openlist.dbg lists the whole open list
        exc = p.probe_mv_take(a, n, t)
        port_asserts = []
        for line in a.value.decode('latin1').splitlines():
            flags, _, text = line.partition(' ')
            port_asserts.append(f'{"A" if flags == "68" else "F"} {text}')
        self.check(f'{what}: asserts', self.orig_asserts, port_asserts)
        orig_name, orig_text = self.orig_file
        port_name = n.value.decode('latin1') or None
        port_text = t.value.decode('latin1') if port_name else None
        self.check(f'{what}: the dump', (orig_name, self.dump_text(orig_text)), (port_name, self.dump_text(port_text)))
        if orig_name:
            self.check(f'{what}: ExceptionGameMsg is ChunkDebugMsg', self.o.r32(EXCEPTION_MSG) == CHUNK_DEBUG_MSG,
                       bool(exc))
            self.seen['dumps'] = self.seen.get('dumps', 0) + 1
        self.seen['asserts'] = self.seen.get('asserts', 0) + len(self.orig_asserts)
        self.orig_asserts, self.orig_file = [], [None, None]

    def globals(self):
        out = (I32 * 4)()
        self.probe.probe_mv_globals(out)
        return [s32(self.o.r32(a)) for a in (UNPACK_ERR, NUM_PATHS, MAX_STEPS, PRESERVE)], list(out)


class World:
    """A session's stand-ins and the things made on both sides, on the map GameMap is now."""

    def __init__(self, b, rng, name, piloted=False):
        """piloted: every mover has a pilot (test_movemap's: the original's getMovePath reads through its pilot)."""
        self.b, self.rng, self.name, self.piloted = b, rng, name, piloted
        o, p = b.o, b.probe
        gm = o.r32(GAME_MAP)
        self.gm = gm
        self.height, self.width = s32(o.r32(gm + 4)), s32(o.r32(gm + 8))
        self.h, self.m = b.half(), b.mpv()
        self.elev = struct.unpack('<f', o.read(0x00809f28, 4))[0]  # Terrain::metersPerElevLevel
        # numPreserved, which no init sets: 0, as in a fresh heap's block (any other count saves cells outside the
        # map; the port's starts at 0, FIX (A)).
        o.u32(gm + 0x10, 0)
        # The world's numbers.
        mpwu, wupm = struct.unpack('<2f', o.read(MPWU, 4) + o.read(WUPM, 4))
        index = [rng.randrange(0, 0x2a3 - 9) for _ in range(75)]
        table = [rng.randrange(-5, 3000) for _ in range(5 * 0x2a3)]
        o.write(WEIGHT_INDEX, struct.pack('<75i', *index))
        o.write(WEIGHT_TABLE, struct.pack(f'<{len(table)}i', *table))
        p.probe_mv_world(mpwu, wupm, (I32 * 75)(*index), (I32 * len(table))(*table))
        self.wupm = wupm
        # Types, pilots, movers.
        self.types = []
        for k in range(4):
            num, extent = rng.randrange(1000), f32(rng.choice((rng.uniform(0, 40), rng.uniform(6.4, 12.8), 0.0)))
            t = o.alloc(0x40)
            o.write(t, bytes(0x40))
            o.u32(t + 4, num)
            o.write(t + 0x20, struct.pack('<f', extent))
            self.types.append((t, p.probe_mv_type(num, extent)))
        self.pilots = []
        for k in range(20):
            a = o.alloc(PILOT_SIZE)
            o.write(a, bytes(PILOT_SIZE))
            self.pilots.append((a, p.probe_mv_pilot(a)))
            self.set_pilot(k, rng.randrange(2) * rng.choice((1, 7)))
        self.objects = []
        for k in range(14):
            a = o.alloc(OBJ_SIZE)
            o.write(a, bytes(OBJ_SIZE))
            self.objects.append((a, p.probe_mv_object(a)))
            self.set_object(k)
        # The mech lists: a few each (each object in one list at most).
        clan, inner = self.objects[:3], self.objects[3:6]
        heads = []
        for group in (clan, inner):
            node = o.alloc(0x18)
            o.write(node, bytes(0x18))
            o.u32(node + 0xc, group[0][0] if group else 0)
            heads.append(node)
            for k, (a, port) in enumerate(group):
                self.set_object(self.objects.index((a, port)), nxt=group[k + 1] if k + 1 < len(group) else None)
        o.u32(CLAN_LIST, heads[0])
        o.u32(IS_LIST, heads[1])
        p.probe_mv_lists(1, clan[0][1], inner[0][1])
        # The long-range map, its areas over GameMap's cells.
        n = self.height * self.width
        small = rng.randrange(2) == 0
        if small:
            areas = bytes(rng.choice((0xff, rng.randrange(256))) for _ in range(n))
        else:
            areas = struct.pack(f'<{n}h', *(rng.choice((-1, rng.randrange(-3, 3000))) for _ in range(n)))
        g, ga = o.alloc(0x40), o.alloc(len(areas) + 4)
        o.write(g, bytes(0x40))
        o.write(ga, areas)
        o.u32(g + 8, self.height)
        o.u32(g + 0xc, self.width)
        o.u32(g + (0x2c if small else 0x30), ga)
        o.u32(GLOBAL_MOVE_MAP, g)
        self.areas = ctypes.create_string_buffer(areas, len(areas))
        p.probe_mv_global(1, self.height, self.width, int(small), ctypes.cast(self.areas, P))
        # The object map, the manager, the paths and chunks.
        a = b.call(OM_NEW, args=(0x10,))
        c = p.probe_mv_objmap(0, None, 0, 0)
        b.check(f'{name}: ObjectMap\'s block', hex(a), hex(u(c)))
        b.call(OM_INIT, ecx=a, args=(gm,))
        o.u32(OBJECT_MAP, a)
        self.objmap = a
        a = b.call(PM_NEW, args=(0x2a3c,))
        b.call(PM_INIT, ecx=a)
        c = p.probe_mv_manager(0, None, 0, 0, 0.0, 0)
        b.check(f'{name}: MovePathManager\'s block', hex(a), hex(u(c)))
        o.u32(PATH_MANAGER, a)
        self.manager = a
        self.paths, self.chunks = [], []
        for _ in range(4):
            a, c = b.call(PATH_NEW, args=(PATH_SIZE,)), p.probe_mv_path_new()
            b.check(f'{name}: a path\'s block', hex(a), hex(p.probe_mv_address(c)))
            self.paths.append((a, c))
        for _ in range(3):
            a, c = b.call(CH_NEW, args=(CHUNK_SIZE,)), p.probe_mv_chunk_new()
            b.check(f'{name}: a chunk\'s block', hex(a), hex(p.probe_mv_address(c)))
            self.chunks.append((a, c))
        b.live = self.live_objects
        self.compare('setup')

    # The stand-ins' fields.
    def live_objects(self):
        """The world's objects in systemHeap and their sizes: the object map, its rows and records, the manager, the
        paths and chunks."""
        r32 = self.b.o.r32
        out = [(self.manager, 0x2a3c)] + [(a, PATH_SIZE) for a, _ in self.paths] + \
            [(a, CHUNK_SIZE) for a, _ in self.chunks]
        om = r32(OBJECT_MAP)
        if om:
            out += [(om, 0x10), (r32(om + 0xc), r32(om + 4) * 4)]
        out += [(r32(a + 0x3c), 0x24) for a, _ in self.objects if r32(a + 0x3c)]
        return [x for x in out if x[0]]

    def set_pilot(self, k, run):
        a, port = self.pilots[k]
        self.b.o.u32(a + PILOT_RUN, run)
        self.b.probe.probe_mv_pilot_set(port, run)

    def point(self, margin=0.0, inner=False):
        """A random point on the map (margin meters inside its edges). inner: off a made-up map's last row and column
        of vertices, whose corner getTerrainElevation reads past the map's memory (it holds the corner to the
        terrain's 240 vertices, not the map's; the port's FIX (A))."""
        left, top = -self.h, self.h
        cut = self.m if inner and 'made-up' in self.name else 0.0
        w, hh = self.width * self.m - cut, self.height * self.m - cut
        return (f32(self.rng.uniform(left + margin + 0.01, left + w - margin - 0.01)),
                f32(self.rng.uniform(top - hh + margin + 0.01, top - margin - 0.01)), f32(self.rng.uniform(0, 400)))

    def set_object(self, k, nxt=None, keep=False):
        o, p, rng = self.b.o, self.b.probe, self.rng
        a, port = self.objects[k]
        if keep:
            nxt_addr = o.r32(a + 0x10)
            nxt = next((x for x in self.objects if x[0] == nxt_addr), None)
        cls = rng.choice((2, 2, 3, 4, 8, 9, 0x15, 0x15, 10))
        part, flags, align = rng.randrange(1, 9999), rng.choice((5, 7, 1, 4)), rng.choice((-1, 0, 1))
        weight, cant, jumping = rng.randrange(5), rng.choice((0, 0, 1, 0x100)), rng.randrange(3) == 0
        named = rng.randrange(4) != 0
        name = f'Mech{rng.randrange(1000)}'.encode() if named else None
        pos, goal = self.point(), self.point()
        type_k, pilot_k = rng.randrange(len(self.types)), rng.randrange(len(self.pilots) + 3)
        if self.piloted:
            pilot_k %= len(self.pilots)
        pilot = self.pilots[pilot_k] if pilot_k < len(self.pilots) else (0, None)
        o.u32(a, self.vtable_of())
        o.u32(a + 4, cls)
        o.u32(a + 0xc, part)
        o.u32(a + 0x10, nxt[0] if nxt else 0)
        o.u32(a + 0x14, self.types[type_k][0])
        o.write(a + 0x18, struct.pack('<3f', *pos))
        o.u32(a + 0x34, u(align))
        o.write(a + 0x5c, bytes([flags]))
        o.u32(a + OBJ_NAME, self.b.cstr(name.decode()) if named else 0)
        o.write(a + OBJ_CANT_RUN, bytes([cant & 0xff]))
        o.u32(a + OBJ_JUMPING, int(jumping))
        o.write(a + OBJ_GOAL, struct.pack('<3f', *goal))
        o.u32(a + OBJ_PILOT, pilot[0])
        o.u32(a + OBJ_WEIGHT, weight)
        ints = (I32 * 8)(cls, part, flags, align, weight, cant & 0xff, int(jumping), int(named))
        floats = (F * 6)(*pos, *goal)
        p.probe_mv_object_set(port, ints, floats, self.types[type_k][1], nxt[1] if nxt else None, pilot[1], name)

    def vtable_of(self):
        return self.b.vtable

    def move_object(self, k, how):
        """An object moved: a little, anywhere, or (how 2) off the map's right or bottom inside the tables."""
        o, p, rng = self.b.o, self.b.probe, self.rng
        a, port = self.objects[k]
        x, y, z = struct.unpack('<3f', o.read(a + 0x18, 12))
        if how == 0:
            nx, ny = x + rng.uniform(-60, 60), y + rng.uniform(-60, 60)
            left, top = -self.h, self.h
            nx = min(max(nx, left + 0.01), left + self.width * self.m - 0.01)
            ny = min(max(ny, top - self.height * self.m + 0.01), top - 0.01)
            pos = (f32(nx), f32(ny), z)
        elif how == 1:
            pos = self.point()
        else:
            room_c, room_r = 240 - self.width, 240 - self.height
            if room_c < 1 and room_r < 1:
                return False
            px, py, pz = self.point()
            if room_c >= 1 and (room_r < 1 or rng.randrange(2)):
                px = f32(-self.h + (self.width + rng.uniform(0.01, min(room_c, 4) - 0.01)) * self.m)
            else:
                py = f32(self.h - (self.height + rng.uniform(0.01, min(room_r, 4) - 0.01)) * self.m)
            # Only where the original's lookup stays in its tables (its vertex from 0 to 239).
            r = o.alloc(16)
            self.b.call(SMAP_TO_MAP, ecx=self.gm, args=(bits(px), bits(py), bits(pz), r, r + 4, r + 8, r + 12))
            row, col = s32(o.r32(r)), s32(o.r32(r + 4))
            if not (0 <= row < 240 and 0 <= col < 240):
                return False
            pos = (px, py, pz)
        o.write(a + 0x18, struct.pack('<3f', *pos))
        ints = (I32 * 8)(s32(o.r32(a + 4)), s32(o.r32(a + 0xc)), o.read(a + 0x5c, 1)[0], s32(o.r32(a + 0x34)),
                         s32(o.r32(a + OBJ_WEIGHT)), o.read(a + OBJ_CANT_RUN, 1)[0], s32(o.r32(a + OBJ_JUMPING)),
                         int(o.r32(a + OBJ_NAME) != 0))
        floats = (F * 6)(*pos, *struct.unpack('<3f', o.read(a + OBJ_GOAL, 12)))
        type_addr = o.r32(a + 0x14)
        nxt = next((x for x in self.objects if x[0] == o.r32(a + 0x10)), None)
        pilot = next((x for x in self.pilots if x[0] == o.r32(a + OBJ_PILOT)), (0, None))
        name = self.b.text(o.r32(a + OBJ_NAME)).encode() if o.r32(a + OBJ_NAME) else None
        p.probe_mv_object_set(port, ints, floats, next(t[1] for t in self.types if t[0] == type_addr),
                              nxt[1] if nxt else None, pilot[1], name)
        return True

    # Comparing.
    def compare(self, what):
        b, o, p = self.b, self.b.o, self.b.probe
        what = f'{self.name}: {what}'
        b.take(what)
        a, c = b.globals()
        b.check(f'{what}: MoveChunkUnpackErr, NumPathsInQueue, MaxMovePathSteps, PreserveMapTiles', a, c)
        cells = self.height * self.width
        mp = o.r32(self.gm)
        if o.read(mp, cells * 8) != ctypes.string_at(p.probe_smap_cells(), cells * 8):
            orig, port = o.read(mp, cells * 8), ctypes.string_at(p.probe_smap_cells(), cells * 8)
            k = next(i for i in range(cells * 8) if orig[i] != port[i]) // 8
            raise Fail(f'{what}: cell {k} (row {k // self.width}, column {k % self.width}): original '
                       f'{orig[k * 8:k * 8 + 8].hex()}, port {port[k * 8:k * 8 + 8].hex()}')
        b.check(f'{what}: pathMap', o.read(o.r32(self.gm + 0x974), cells),
                ctypes.string_at(p.probe_smap_path_map(), cells))
        n = s32(o.r32(self.gm + 0x10))
        k = max(0, min(n, 300))
        out = (U32 * (1 + 2 * 300))()
        p.probe_mv_preserved(out, k)
        b.check(f'{what}: the saved cells', [n] + list(struct.unpack(f'<{2 * k}I', o.read(self.gm + 0x14, 8 * k))),
                [s32(out[0])] + list(out[1:1 + 2 * k]))
        for i, (a_, c_) in enumerate(self.objects):
            b.check(f'{what}: object {i}\'s record', hex(o.r32(a_ + 0x3c)), hex(p.probe_mv_object_record(c_)))
        for i, (a_, c_) in enumerate(self.pilots):
            b.check(f'{what}: pilot {i}\'s request', hex(o.r32(a_ + PILOT_REQUEST)), hex(p.probe_mv_pilot_request(c_)))
        for kind, things, size in (('path', self.paths, PATH_SIZE), ('chunk', self.chunks, CHUNK_SIZE)):
            for i, (a_, c_) in enumerate(things):
                orig, port = o.read(a_, size), ctypes.string_at(c_, size)
                if orig != port:
                    j = next(x for x in range(size) if orig[x] != port[x])
                    raise Fail(f'{what}: {kind} {i} differs from +{j:#x}: original {orig[j:j + 16].hex()}, port '
                               f'{port[j:j + 16].hex()}')
        b.ops += 1
        if b.ops % 50 == 0:
            b.compare_system_heap(what)

    def same(self, what, a, c):
        self.b.check(f'{self.name}: {what}', a, c)

    def close(self, what, a, c):
        self.b.close(f'{self.name}: {what}', a, c, rel=1e-6)

    # The calls.
    def map_op(self, op, args, orig_addr, orig_args, ecx=None, out_n=0, floats=False):
        """The probe's map op `op` beside the original's function; the answer and out words (floats: as floats)."""
        out = (U64 * 16)()
        c = self.b.probe.probe_mv_map(op, words(args), out)
        a = self.b.call(orig_addr, ecx=ecx or 0, args=tuple(u(v) for v in orig_args))
        return s32(a), c, list(out[:out_n])

    def lookups(self):
        b, o, rng = self.b, self.b.o, self.rng
        x, y, z = self.point()
        r = o.alloc(32)
        o.write(r, bytes(32))
        _, _, port = self.map_op(16, [bits(x), bits(y), bits(z)], TO_MAP_COORD, (bits(x), bits(y), bits(z), r, r + 4,
                                                                                r + 8, r + 12), out_n=4)
        self.same(f'worldCoordToMapCoord({x}, {y})', [s32(v) for v in struct.unpack('<4I', o.read(r, 16))],
                  [s32(v) for v in port])
        _, _, port = self.map_op(17, [bits(x), bits(y), bits(z)], TO_MAP_TILE, (bits(x), bits(y), bits(z), r + 16,
                                                                               r + 20), out_n=2)
        self.same(f'worldCoordToMapTile({x}, {y})', [s32(v) for v in struct.unpack('<2I', o.read(r + 16, 8))],
                  [s32(v) for v in port])
        tr, tc, cr, cc = rng.randrange(240), rng.randrange(240), rng.randrange(3), rng.randrange(3)
        v = o.alloc(12)
        _, _, port = self.map_op(18, [tr, tc, cr, cc], TILE_CELL_POS, (tr, tc, cr, cc, v), out_n=3)
        for k, (a_, c_) in enumerate(zip(struct.unpack('<3f', o.read(v, 12)), port)):
            self.close(f'mapTileCellToWorldPos({tr}, {tc}, {cr}, {cc}) [{k}]', a_,
                       struct.unpack('<f', struct.pack('<I', c_))[0])
        rr, rc = rng.randrange(720), rng.randrange(720)
        _, _, port = self.map_op(19, [rr, rc], CELL_POS, (rr, rc, v), out_n=3)
        for k, (a_, c_) in enumerate(zip(struct.unpack('<3f', o.read(v, 12)), port)):
            self.close(f'mapCellToWorldPos({rr}, {rc}) [{k}]', a_, struct.unpack('<f', struct.pack('<I', c_))[0])
        # relativePositionToPoint: its far point on the map too.
        span = min(self.width, self.height) * self.m
        dist = f32(rng.uniform(-1, 1) * min(300.0, span * 0.2 / self.wupm))
        x, y, z = self.point(margin=abs(dist) * self.wupm + self.m)
        angle, flags = f32(rng.uniform(-400, 400)), rng.choice((0, 2, 3, 0x80))
        ret = o.alloc(12)
        _, _, port = self.map_op(20, [bits(x), bits(y), bits(z), bits(angle), bits(dist), flags], REL_POINT,
                                 (ret, bits(x), bits(y), bits(z), bits(angle), bits(dist), flags), out_n=3)
        got = struct.unpack('<3f', o.read(ret, 12))
        vr, vc = math.floor((self.h - got[1]) / self.m), math.floor((got[0] + self.h) / self.m)
        inner = 'made-up' not in self.name or (0 <= vr < self.height - 1 and 0 <= vc < self.width - 1)
        for k, (a_, c_) in enumerate(zip(got, port)):
            # z is getTerrainElevation's, held to test_terrain.py's 1e-5 of the corners' heights (a made-up map's
            # random levels make steep triangles whose sums lose digits at that scale); off a made-up map's inner
            # vertices its corner is past the map's memory (point()), not compared.
            if k == 2:
                if inner:
                    scale = max(1.0, abs(a_), (0x3f + s32(o.r32(self.gm + 0xc))) * self.elev)
                    if abs(a_ - struct.unpack('<f', struct.pack('<I', c_))[0]) > 1e-5 * scale:
                        raise Fail(f'{self.name}: relativePositionToPoint(({x}, {y}), {angle}, {dist}, {flags}) '
                                   f'[2]: original {a_}, port {struct.unpack("<f", struct.pack("<I", c_))[0]}')
                continue
            self.b.close(f'{self.name}: relativePositionToPoint(({x}, {y}), {angle}, {dist}, {flags}) [{k}]', a_,
                         struct.unpack('<f', struct.pack('<I', c_))[0], rel=1e-5 if k == 2 else 1e-6)
        # cellFacing (an object or none).
        k = rng.randrange(len(self.objects) + 1)
        obj = self.objects[k] if k < len(self.objects) else (0, None)
        a, c, _ = self.map_op(21, [ctypes.cast(obj[1], P).value or 0], CELL_FACING, (obj[0],))
        self.same(f'cellFacing(object {k})', a, c)
        self.compare('lookups')

    def set_preserve(self, v):
        self.b.o.u32(PRESERVE, v)
        self.b.probe.probe_mv_map(22, words([v]), (U64 * 4)())

    def preserve_room(self):
        """restorePreservedMap first when the saved cells near the original's 300."""
        if s32(self.b.o.r32(self.gm + 0x10)) > 200:
            a, c, _ = self.map_op(4, [], RESTORE, (), ecx=self.gm)
            self.compare('restorePreservedMap (room)')

    def cells(self):
        b, o, rng = self.b, self.b.o, self.rng
        gm = self.gm
        op = rng.randrange(9)
        if op == 0:
            self.preserve_room()
            pres = rng.randrange(2)
            self.set_preserve(pres)
            r, c_ = rng.randrange(-2, self.height * 3 + 2), rng.randrange(-2, self.width * 3 + 2)
            rad = rng.randrange(-1, 4)
            self.map_op(0, [r, c_, rad], SPREAD, (u(r), u(c_), u(rad)), ecx=gm)
            self.set_preserve(0)
            self.compare(f'spreadState({r}, {c_}, {rad}), preserving {pres}')
        elif op == 1:
            self.preserve_room()
            x, y, z = self.point()
            rad = f32(rng.choice((rng.uniform(0, 40), rng.uniform(6.4, 12.8), 0.0)))
            a, c, _ = self.map_op(1, [bits(x), bits(y), bits(z), bits(rad)], PLACE,
                                  (bits(x), bits(y), bits(z), bits(rad)), ecx=gm)
            self.same('placeObject', a, c)
            self.compare(f'placeObject(({x}, {y}), {rad})')
        elif op == 2:
            self.preserve_room()
            which = rng.randrange(2)
            a, c, _ = self.map_op(2, [which], PLACE_ALL, (o.r32(IS_LIST if which else CLAN_LIST),), ecx=gm)
            self.same('placeObjects', a, c)
            self.compare(f'placeObjects({("clan", "inner sphere")[which]})')
        elif op == 3:
            self.preserve_room()
            self.map_op(3, [], UPDATE_MOVING, (), ecx=gm)
            self.compare('updateMovingObjects')
        elif op == 4:
            self.map_op(4, [], RESTORE, (), ecx=gm)
            self.compare('restorePreservedMap')
        elif op == 5:
            x, y, z = self.point(inner=True)
            v = [bits(x), bits(y), bits(z)]
            for name, k, addr in (('getLOS', 5, GET_LOS), ('getLOF', 6, GET_LOF)):
                a, c, _ = self.map_op(k, v, addr, v, ecx=gm)
                self.same(f'{name}({x}, {y}, {z})', a, c)
            tr, tc, cr, cc = rng.randrange(self.height), rng.randrange(self.width), rng.randrange(3), rng.randrange(3)
            for name, k, addr in (('getInnerSphereMine', 7, IS_MINE), ('getClanMine', 8, CLAN_MINE)):
                a, c, _ = self.map_op(k, [tr, tc, cr, cc], addr, (tr, tc, cr, cc), ecx=gm)
                self.same(f'{name}({tr}, {tc}, {cr}, {cc})', a, c)
            cell = o.r32(gm) + 8 * (self.width * tr + tc)
            a, c, _ = self.map_op(13, [tr, tc], LR_BLOCKED, (cell,))
            self.same(f'isLRBlocked({tr}, {tc})', a, c)
            # getOverlayWeight: an overlay and a side inside its tables.
            overlay = o.r32(cell + 4) & 0x7f
            k = rng.randrange(len(self.objects))
            if overlay < 75:
                obj = self.objects[k]
                a, c, _ = self.map_op(12, [tr, tc, cr, cc, ctypes.cast(obj[1], P).value], OVERLAY_WEIGHT,
                                      (tr, tc, cr, cc, obj[0]), ecx=gm)
                self.same(f'getOverlayWeight({tr}, {tc}, {cr}, {cc}, object {k}) overlay {overlay}', a, c)
            self.compare('cell queries')
        else:
            self.preserve_room()
            f, t = self.point(inner=True), self.point(inner=True)
            if rng.randrange(3):
                t = (f32(f[0] + rng.uniform(-3, 3) * self.m), f32(f[1] + rng.uniform(-3, 3) * self.m), t[2])
                left, top = -self.h, self.h
                cut = self.m if 'made-up' in self.name else 0.0
                if not (left < t[0] < left + self.width * self.m - cut and
                        top - self.height * self.m + cut < t[1] < top):
                    t = f
            v = [bits(x) for x in f + t]
            which = rng.randrange(3)
            if which == 2:
                r = o.alloc(8)
                _, _, port = self.map_op(11, v, LOSENSOR, tuple(v) + (r, r + 4), ecx=gm, out_n=2)
                self.same(f'lineOfSensor({f}, {t})', [s32(x) for x in struct.unpack('<2I', o.read(r, 8))],
                          [s32(x) for x in port])
            else:
                a, c, _ = self.map_op(9 + which, v, (LOS, LOF)[which], v, ecx=gm)
                self.same(f'{("lineOfSight", "lineOfFire")[which]}({f}, {t})', a, c)
            self.compare(f'line {which}')

    def objmap_op(self):
        b, o, p, rng = self.b, self.b.o, self.b.probe, self.rng
        k = rng.randrange(len(self.objects))
        a_, c_ = self.objects[k]
        op = rng.choice((0, 0, 1, 1, 1, 1, 2, 3, 4))
        if op == 0:
            # Only an object on the map (off it, the original links it past its rows: the port's FIX (A)).
            x, y, z = struct.unpack('<3f', o.read(a_ + 0x18, 12))
            r = o.alloc(16)
            b.call(SMAP_TO_MAP, ecx=self.gm, args=(bits(x), bits(y), bits(z), r, r + 4, r + 8, r + 12))
            if not (0 <= s32(o.r32(r)) < self.height and 0 <= s32(o.r32(r + 4)) < self.width):
                return
            b.call(OM_ADD, ecx=self.objmap, args=(a_,))
            p.probe_mv_objmap(1, c_, 0, 0)
            b.fresh.add(o.r32(a_ + 0x3c))
            what = 'addObject'
        elif op == 1:
            how = rng.choice((0, 0, 0, 1, 2))
            if not self.move_object(k, how):
                return
            if o.r32(a_ + 0x3c) == 0:
                return  # not on the object map (the original writes through address 0)
            b.fresh.discard(o.r32(a_ + 0x3c))
            a = s32(b.call(OM_UPDATE, ecx=self.objmap, args=(a_, 7)))
            c = p.probe_mv_objmap(2, c_, 7, 0)
            self.same(f'updateObject (moved {how})', a, c)
            what = f'updateObject (moved {how})'
        elif op == 2:
            b.fresh.discard(o.r32(a_ + 0x3c))
            b.call(OM_REMOVE, ecx=self.objmap, args=(a_,))
            p.probe_mv_objmap(3, c_, 0, 0)
            what = 'removeObject'
        elif op == 3:
            self.set_object(k, keep=True)
            what = 'object changed'
        else:
            r, c = rng.randrange(self.height), rng.randrange(-1, self.width + 1)
            for name, fn, n in (('getNumObjects', OM_COUNT, 4), ('getNumSensorBlockingObjects', OM_SENSOR, 5)):
                a = s32(b.call(fn, ecx=self.objmap, args=(r, u(c))))
                self.same(f'{name}({r}, {c})', a, p.probe_mv_objmap(n, None, r, c))
            what = 'counts'
        self.compare(f'object {k}: {what}')

    # Paths.
    def random_steps(self, start, count):
        """Steps from start: a walk from cell to cell mostly, now and then a jump or a stay."""
        rng = self.rng
        out = []
        R, C = rng.randrange(self.height * 3), rng.randrange(self.width * 3)
        for _ in range(count):
            kind = rng.randrange(12)
            if kind == 0:
                R, C, d = rng.randrange(self.height * 3), rng.randrange(self.width * 3), rng.randrange(-2, 8)
            elif kind == 1:
                d = rng.randrange(-2, 8)
            else:
                d = rng.randrange(8)
                nr, nc = R + self.b.row_shift[d], C + self.b.col_shift[d]
                if 0 <= nr < self.height * 3 and 0 <= nc < self.width * 3:
                    R, C = nr, nc
            out.append(struct.pack('<4hf3fb3B', R // 3, C // 3, R % 3, C % 3, f32(rng.uniform(0, 5000)),
                                   *(f32(rng.uniform(-9000, 9000)) for _ in range(3)), d, *rng.randbytes(3)))
        return out

    def write_path(self, k):
        o, rng = self.b.o, self.rng
        a, c = self.paths[k]
        n = rng.choice((0, 1, 2, 3, 4, 5, rng.randrange(MAX_STEPS_PER_PATH + 1)))
        steps = self.random_steps(0, MAX_STEPS_PER_PATH)
        nswnp = rng.choice((n, n, rng.randrange(n + 1)))
        cur = rng.choice((0, 0, rng.randrange(max(n, 1)), max(n - 1, 0), rng.randrange(MAX_STEPS_PER_PATH)))
        head = struct.pack('<6f4i', *(f32(rng.uniform(-9000, 9000)) for _ in range(6)), n, nswnp, cur,
                           rng.randrange(-5, 900))
        tail = struct.pack('<2i', rng.choice((0, 0, 1)), rng.choice((-1, -1, 0, 1, 2, 3)))
        data = head + b''.join(steps) + tail
        o.write(a, data)
        ctypes.memmove(c, data, len(data))

    def set_global_step(self, k, step):
        o = self.b.o
        a, c = self.paths[k]
        o.u32(a + 0x160c, u(step))
        ctypes.memmove(c + 0x160c, struct.pack('<i', step), 4)

    def steps_on_map(self, k, lo=0, hi=None):
        """Whether every step of path k from lo up to hi (its numSteps) lies on the map: mark and unmark count in
        pathMap there and the runs read its cells, and off it the original goes past the map's memory (into the path
        itself, or the heap beyond; the port's FIX (A))."""
        a = self.paths[k][0]
        n = self.path_header(k)[0] if hi is None else hi
        if n > MAX_STEPS_PER_PATH:
            return False
        for i in range(max(lo, 0), max(n, 0)):
            r, c = struct.unpack('<2h', self.b.o.read(a + 0x28 + i * 0x1c, 4))
            if not (0 <= r < self.height and 0 <= c < self.width):
                return False
        return True

    def path_header(self, k):
        n, nswnp, cur = struct.unpack('<3i', self.b.o.read(self.paths[k][0] + 0x18, 12))
        return n, nswnp, cur

    def path(self):
        b, o, p, rng = self.b, self.b.o, self.b.probe, self.rng
        k = rng.randrange(len(self.paths))
        a_, c_ = self.paths[k]
        n, nswnp, cur = self.path_header(k)
        op = rng.choice((99, 99, 0, 1, 2, 3, 4, 5, 6, 7, 7, 8, 8, 9, 9, 10, 11, 12, 13, 13, 14, 15, 16))
        if op in (1, 4, 5) and not self.steps_on_map(k):  # clear unmarks
            op = 99
        if op == 99:
            self.write_path(k)
            what = 'steps written'
        elif op in (0, 1, 2, 4, 5):
            args = [rng.choice((0, 1, 3, rng.randrange(MAX_STEPS_PER_PATH + 1)))] if op == 0 else []
            c = p.probe_mv_path(op, c_, None, words(args), (U64 * 4)())
            a = s32(b.call(PATH_FUNCTIONS[op], ecx=a_, args=tuple(args)))
            if op == 0:
                self.same(f'path {k}: init({args[0]})', a, c)
            what = ('init', 'clear', 'destroy', '', 'mark', 'unmark')[op]
        elif op == 3:
            step = rng.choice((-1, rng.randrange(max(nswnp, 1))))
            if (step == -1 and not 0 <= cur < MAX_STEPS_PER_PATH) or not -1 <= step < MAX_STEPS_PER_PATH:
                return
            x, y, z = self.point()
            out = (U64 * 4)()
            p.probe_mv_path(3, c_, None, words([bits(x), bits(y), bits(z), step]), out)
            b.call(PATH_FUNCTIONS[3], ecx=a_, args=(bits(x), bits(y), bits(z), u(step)))
            self.close(f'path {k}: getDistanceLeft(({x}, {y}, {z}), {step})', b.st0(),
                       struct.unpack('<f', struct.pack('<I', out[0]))[0])
            what = 'getDistanceLeft'
        else:
            # A run of steps: from -1 (the current one) or a step, up to the path's end (inside its 200).
            if op != 16 and op != 14:
                start = rng.choice((-1, -1, rng.randrange(max(nswnp, 1))))
                first = cur if start == -1 else start
                if not 0 <= first <= MAX_STEPS_PER_PATH or nswnp > MAX_STEPS_PER_PATH:
                    return
                rng_ = rng.choice((1, 2, 3, 5, rng.randrange(-2, 40)))
                if not self.steps_on_map(k, first, min(first + rng_, nswnp)):
                    return
            if op == 6:
                setting = rng.choice((0, 1, 1, 3, 0xff))
                p.probe_mv_path(6, c_, None, words([start, rng_, setting]), (U64 * 4)())
                b.call(PATH_FUNCTIONS[6], ecx=a_, args=(u(start), u(rng_), setting))
                what = f'lock({start}, {rng_}, {setting})'
            elif op in (7, 8):
                want = rng.randrange(3) != 0
                out = (U64 * 4)()
                c = p.probe_mv_path(op, c_, None, words([start, rng_, int(want)]), out)
                r = o.alloc(4)
                o.u32(r, 0x5a5a)
                a = s32(b.call(PATH_FUNCTIONS[op], ecx=a_, args=(u(start), u(rng_), r if want else 0)))
                what = f'{("isLocked", "isBlocked")[op - 7]}({start}, {rng_}, {want})'
                self.same(f'path {k}: {what}', (a, s32(o.r32(r))), (c, s32(out[0])))
            elif op in (9, 11, 12, 13):
                c = p.probe_mv_path(op, c_, None, words([start, rng_]), (U64 * 4)())
                a = s32(b.call(PATH_FUNCTIONS[op], ecx=a_, args=(u(start), u(rng_))))
                fn = {9: 'crossesBridge', 11: 'crossesClosedClanGate', 12: 'crossesClosedISGate',
                      13: 'crossesClosedGate'}[op]
                what = f'{fn}({start}, {rng_})'
                self.same(f'path {k}: {what}', a, c)
            elif op == 10:
                if n > 0 and rng.randrange(2):
                    s = rng.randrange(min(n, MAX_STEPS_PER_PATH))
                    tr, tc = struct.unpack('<2h', o.read(a_ + 0x28 + s * 0x1c, 4))
                else:
                    tr, tc = rng.randrange(self.height), rng.randrange(self.width)
                c = p.probe_mv_path(10, c_, None, words([start, rng_, tr, tc]), (U64 * 4)())
                a = s32(b.call(PATH_FUNCTIONS[10], ecx=a_, args=(u(start), u(rng_), u(tr), u(tc))))
                what = f'crossesTile({start}, {rng_}, {tr}, {tc})'
                self.same(f'path {k}: {what}', a, c)
            elif op == 14:
                j = rng.randrange(len(self.chunks))
                ca, cc = self.chunks[j]
                steps = s32(o.r32(ca + 0x4c))
                # A fifth step reads the chunk's counts as its cells (cellCol is numSteps, 5): past cellToWorldCoord.
                if not 0 <= steps <= 4 or not self.chunk_cells_ok(j):
                    return
                p.probe_mv_path(14, c_, cc, words([]), (U64 * 4)())
                b.call(PATH_FUNCTIONS[14], ecx=a_, args=(ca,))
                what = f'setMoveChunk(chunk {j})'
            elif op == 15:
                j = rng.randrange(len(self.chunks))
                args = [rng.randrange(-1, 10), rng.randrange(-1, 10), rng.randrange(2)]
                p.probe_mv_path(15, c_, self.chunks[j][1], words(args), (U64 * 4)())
                b.call(PATH_FUNCTIONS[15], ecx=a_, args=(self.chunks[j][0],) + tuple(u(v) for v in args))
                what = 'getMoveChunk'
            else:
                step = rng.randrange(MAX_STEPS_PER_PATH)
                x, y, z = self.point()
                p.probe_mv_path(16, c_, None, words([step, bits(x), bits(y), bits(z)]), (U64 * 4)())
                b.call(PATH_FUNCTIONS[16], ecx=a_, args=(step, bits(x), bits(y), bits(z)))
                what = f'setDestination({step})'
        self.compare(f'path {k}: {what}')

    # Chunks.
    def chunk_cells_ok(self, j):
        """Every word the chunk's users read inside the tables: tiles 0 to 239, cells 0 to 2."""
        w = struct.unpack('<16i', self.b.o.read(self.chunks[j][0], 64))
        return all(0 <= w[i * 4] < 240 and 0 <= w[i * 4 + 1] < 240 and 0 <= w[i * 4 + 2] < 3 and
                   0 <= w[i * 4 + 3] < 3 for i in range(4))

    def write_chunk(self, j):
        rng = self.rng
        a, c = self.chunks[j]
        steps = []
        for _ in range(4):
            steps += [rng.randrange(min(self.height, 240)), rng.randrange(min(self.width, 240)), rng.randrange(3),
                      rng.randrange(3)]
        data = struct.pack('<16i3i2iI', *steps, *(rng.randrange(-2, 8) for _ in range(3)), rng.randrange(-1, 6),
                           rng.choice((0, 1, 2)), rng.randrange(1 << 32))
        self.b.o.write(a, data)
        ctypes.memmove(c, data, len(data))

    def mover(self):
        """An object on the object map (its record set) with a pilot, or none when no object is."""
        on = [x for x in self.objects if self.b.o.r32(x[0] + 0x3c) and self.b.o.r32(x[0] + OBJ_PILOT)]
        return self.rng.choice(on) if on else None

    def chunk(self):
        b, o, p, rng = self.b, self.b.o, self.b.probe, self.rng
        j = rng.randrange(len(self.chunks))
        a_, c_ = self.chunks[j]
        op = rng.choice((9, 9, 0, 1, 1, 1, 2, 3, 3, 4, 4, 8, 5, 5, 6))
        mover = self.mover()
        if op == 1 and mover is None:
            return
        m_a, m_c = mover if mover else (0, None)
        none = words([])
        if op == 9:
            self.write_chunk(j)
            what = 'bytes written'
        elif op == 8:
            # A packed word whose first cell is inside the tables.
            d = (rng.randrange(720) << 22) | (rng.randrange(720) << 12) | rng.randrange(1 << 12)
            o.u32(a_ + 0x54, d)
            ctypes.memmove(c_ + 0x54, struct.pack('<I', d), 4)
            what = f'word {d:#x} written'
        elif op == 0:
            p.probe_mv_chunk(0, c_, None, None, None, none)
            b.call(CH_INIT, ecx=a_)
            what = 'init'
        elif op == 1:
            k1, k2 = rng.randrange(len(self.paths) + 1), rng.randrange(len(self.paths) + 1)
            p1 = self.paths[k1] if k1 < len(self.paths) else (0, None)
            p2 = self.paths[k2] if k2 < len(self.paths) else (0, None)
            for k in (k1, k2):
                if k < len(self.paths):
                    n, nswnp, cur = self.path_header(k)
                    if not 0 <= n <= MAX_STEPS_PER_PATH or not 0 <= cur < MAX_STEPS_PER_PATH or \
                            nswnp > MAX_STEPS_PER_PATH or not self.steps_on_map(k, cur, n):
                        return  # (its steps index tileMulMAPCELL_DIM: off the map, past it)
            if k1 < len(self.paths) and k2 < len(self.paths) and rng.randrange(2):
                g = rng.randrange(-1, 5)
                self.set_global_step(k1, g)
                self.set_global_step(k2, g + 1)
            p.probe_mv_chunk(1, c_, m_c, p1[1], p2[1], none)
            b.call(CH_BUILD, ecx=a_, args=(m_a, p1[0], p2[0]))
            what = f'build(paths {k1}, {k2})'
        elif op == 2:
            x, y, z = self.point()
            p.probe_mv_chunk(2, c_, m_c, None, None, words([bits(x), bits(y), bits(z)]))
            b.call(CH_BUILD_POS, ecx=a_, args=(m_a, bits(x), bits(y), bits(z)))
            what = 'build(position)'
        elif op == 3:
            if not self.chunk_cells_ok(j) or not -1 <= s32(o.r32(a_ + 0x4c)) <= 5:
                return
            if rng.randrange(3) == 0 and mover is None:
                return
            p.probe_mv_chunk(3, c_, m_c, None, None, none)
            b.call(CH_PACK, ecx=a_, args=(m_a,))
            what = 'pack'
        elif op == 4:
            d = o.r32(a_ + 0x54)
            if (d >> 22) >= 720 or ((d >> 12) & 0x3ff) >= 720:
                return
            p.probe_mv_chunk(4, c_, m_c, None, None, none)
            b.call(CH_UNPACK, ecx=a_, args=(m_a,))
            what = 'unpack'
        elif op == 5:
            j2 = rng.randrange(len(self.chunks))
            if not -1 <= s32(o.r32(a_ + 0x4c)) <= 5 or not self.chunk_cells_ok(j) or not self.chunk_cells_ok(j2):
                return
            if rng.randrange(2):  # the same chunk copied, to compare equal
                data = o.read(a_, CHUNK_SIZE)
                o.write(self.chunks[j2][0], data)
                ctypes.memmove(self.chunks[j2][1], data, CHUNK_SIZE)
            c = p.probe_mv_chunk(5, c_, m_c, self.chunks[j2][1], None, none)
            a = s32(b.call(CH_EQUAL, ecx=a_, args=(m_a, self.chunks[j2][0])))
            self.same(f'chunk {j}: equalTo(chunk {j2})', a, c)
            what = f'equalTo(chunk {j2})'
        else:
            j2 = rng.randrange(len(self.chunks) + 1)
            c2 = self.chunks[j2] if j2 < len(self.chunks) else (0, None)
            on = [x for x in self.objects if o.r32(x[0] + 0x3c)]
            m = rng.choice(on) if on and rng.randrange(4) else (0, None)
            p.probe_mv_chunk(6, c_, m[1], c2[1], None, none)
            b.call(DEBUG_CHUNK, args=(m[0], a_, c2[0]))
            what = f'DebugMoveChunk(chunk {j2})'
        self.compare(f'chunk {j}: {what}')

    # The path manager.
    def queued(self):
        """The records in the original's queue, front first."""
        o = self.b.o
        out, rec = [], o.r32(self.manager + 0x2a30)
        while rec and len(out) < 400:
            out.append(rec)
            rec = o.r32(rec + 0x20)
        return out

    def manager_op(self):
        b, o, p, rng = self.b, self.b.o, self.b.probe, self.rng
        op = rng.choice((1, 1, 1, 1, 2, 3, 4, 5, 7))
        k = rng.randrange(len(self.pilots))
        pa, pc = self.pilots[k]
        if op == 1:
            sel, params, prio, init = rng.randrange(-1, 30), rng.randrange(1 << 32), \
                f32(rng.choice((0.0, 1.0, 2.0, rng.uniform(-5, 50)))), rng.randrange(-1, 3)
            p.probe_mv_manager(1, pc, sel, params, prio, init)
            b.call(PM_REQUEST, ecx=self.manager, args=(pa, u(sel), params, bits(prio), u(init)))
            what = f'request(pilot {k}, {prio})'
        elif op == 2:
            c = p.probe_mv_manager(2, pc, 0, 0, 0.0, 0)
            a = b.call(PM_REMOVE, ecx=self.manager, args=(pa,))
            self.same(f'remove(pilot {k})', hex(a), hex(u(c)))
            what = f'remove(pilot {k})'
        elif op == 3:
            q = self.queued()
            if not q:
                return
            rec = rng.choice(q)
            i = (rec - self.manager) // 0x24
            p.probe_mv_manager(3, None, i, 0, 0.0, 0)
            b.call(PM_REMOVE_REC, ecx=self.manager, args=(rec,))
            # The game clears the pilot's request with it (calcPath); left set, a second remove unlinks it twice.
            for a_, c_ in self.pilots:
                if o.r32(a_ + PILOT_REQUEST) == rec:
                    o.u32(a_ + PILOT_REQUEST, 0)
                    p.probe_mv_pilot_unrequest(c_)
            what = f'remove(record {i})'
        elif op == 4:
            p.probe_mv_manager(4, None, 0, 0, 0.0, 0)
            b.call(PM_CALC, ecx=self.manager)
            what = 'calcPath'
        elif op == 5:
            p.probe_mv_manager(5, None, 0, 0, 0.0, 0)
            b.call(PM_UPDATE, ecx=self.manager)
            what = 'update'
        else:
            self.set_pilot(k, rng.randrange(2))
            what = f'pilot {k} changed'
        self.compare(f'manager: {what}')

    def run(self, rounds):
        rng = self.rng
        for _ in range(rounds):
            kind = rng.choice(('lookups', 'cells', 'cells', 'objmap', 'objmap', 'objmap', 'path', 'path', 'path',
                               'chunk', 'chunk', 'chunk', 'manager', 'manager'))
            if kind == 'lookups':
                self.lookups()
            elif kind == 'cells':
                self.cells()
            elif kind == 'objmap':
                self.objmap_op()
            elif kind == 'path':
                self.path()
            elif kind == 'chunk':
                self.chunk()
            else:
                self.manager_op()
            self.b.seen[kind] = self.b.seen.get(kind, 0) + 1

    def teardown(self):
        b, o, p = self.b, self.b.o, self.b.probe
        b.live = None
        b.fresh.clear()
        b.call(OM_DESTROY, ecx=self.objmap)
        b.call(OM_DELETE, args=(self.objmap,))
        p.probe_mv_objmap(6, None, 0, 0)
        o.u32(OBJECT_MAP, 0)
        self.compare('object map destroyed')
        b.call(PM_DESTROY, ecx=self.manager)
        b.call(PM_DELETE, args=(self.manager,))
        p.probe_mv_manager(6, None, 0, 0, 0.0, 0)
        o.u32(PATH_MANAGER, 0)
        for a, c in self.paths:
            b.call(PATH_DELETE, args=(a,))
            p.probe_mv_path_delete(c)
        for a, c in self.chunks:
            b.call(CH_DELETE, args=(a,))
            p.probe_mv_chunk_delete(c)
        self.paths, self.chunks = [], []
        # Each pilot's request was the manager's: let go with it.
        for a, c in self.pilots:
            o.u32(a + PILOT_REQUEST, 0)
        p.probe_mv_clear()
        o.u32(GLOBAL_MOVE_MAP, 0)
        o.u32(CLAN_LIST, 0)
        o.u32(IS_LIST, 0)
        b.take(f'{self.name}: teardown')
        b.compare_system_heap(f'{self.name}: after teardown')


def indices(b, name):
    """calcTileTypeFromIndex and calcOverlayTypeFromIndex over every index they tell apart, and past them."""
    p = b.probe
    for i in range(-5, 0x1000):
        for op, addr, what in ((14, TILE_TYPE, 'calcTileTypeFromIndex'),
                               (15, OVERLAY_TYPE, 'calcOverlayTypeFromIndex')):
            a = s32(b.call(addr, args=(u(i),)))
            c = p.probe_mv_map(op, words([i]), (U64 * 4)())
            b.check(f'{name}: {what}({i})', a, c)


def made_up_map(b, rng, name, rounds):
    """A made-up map in GameMap's place (the editor's init), its cells random, the session run on it."""
    o, p = b.o, b.probe
    cols, rows = rng.randrange(2, 41), rng.randrange(2, 41)
    real = b.gamemap
    block = b.call(HEAP_MALLOC, ecx=b.sys_orig, args=(0x978,))
    b.call(SMAP_EDITOR_INIT, ecx=block, args=(cols, rows))
    c = p.probe_mv_editor_map(cols, rows)
    b.check(f'{name}: the made-up map\'s block', hex(block), hex(c))
    o.u32(GAME_MAP, block)
    b.extra_masks = [(real, 0x978)]
    b.gamemap = block
    # Its cells: random words, many crossable.
    n = cols * rows
    cells = b''.join(struct.pack('<2I', rng.choice((0xffffc000, rng.randrange(1 << 32), 0x55554000 |
                                                    rng.randrange(1 << 14))) & ~0x2000,
                                 rng.randrange(1 << 32) & ~0x7f | rng.choice((0, 0, rng.randrange(128),
                                                                              rng.randrange(67, 76))))
                     for _ in range(n))
    o.write(o.r32(block), cells)
    ctypes.memmove(p.probe_smap_cells(), cells, len(cells))
    w = World(b, rng, f'{name} made-up {cols}x{rows}')
    w.run(rounds)
    w.teardown()
    b.call(SMAP_DESTROY, ecx=block)
    b.call(HEAP_FREE, ecx=b.sys_orig, args=(block,))
    p.probe_mv_editor_map(0, 0)
    o.u32(GAME_MAP, real)
    b.gamemap = real
    b.extra_masks = []
    b.compare_system_heap(f'{name}: after the made-up map')


def run(names, rounds, seed):
    b = Moves()
    rng = random.Random(seed)
    done = 0
    try:
        for name in names:
            r = b.load(name)
            if r == 0:
                b.dump_files(True)
                if done == 0:
                    indices(b, name)
                w = World(b, rng, name)
                w.run(rounds)
                w.teardown()
                made_up_map(b, rng, name, rounds // 2)
                b.dump_files(False)
            b.unload(name, r == 0)
            done += 1
    except Fail as e:
        finish(False, f'FAIL: {e}')
    return b, done


MAPS = ('Achilles', 'Bakwoods', 'm0506')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 1500
    b, done = run(MAPS, rounds, 7001)
    seen = ', '.join(f'{k} {v}' for k, v in sorted(b.seen.items()))
    finish(True, f'{done} maps and their made-up ones, {rounds} rounds each ({seen}), {b.calls} calls into the '
                 f'original: the port matched the original')


if __name__ == '__main__':
    main()
