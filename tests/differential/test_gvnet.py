"""The ground vehicles, part 3 (docs/vehicles.md, MC1-120): their static collisions, crash avoidance, mines and the
network's movement and chunks, against the original x86. handleStaticCollision, crashAvoidanceSystem, mineCheck,
netUpdateMovePath, netUpdateMovement, buildStatusChunk, handleStatusChunk, buildMoveChunk, handleMoveChunk and
getBodyState.

    .venv/bin/python tests/differential/test_gvnet.py [worlds [steps]]

test_gvmove.py's world (the real map, real pilots with their paths, the vehicles with a type, an appearance and a
control with orders) with the vehicles given dynamics and a real control data (its brake). Each round draws a vehicle's
place, frame, flags, pilot and paths as test_gvmove.py does, then the function's own state: the TBlk list of its block
with movers standing there as the classes handleStaticCollision looks at; the tiles about it with mines; the roster
and the chunk words (built by the original's own functions, or at random). Both sides then run the function, in a
network game now and then (MPlayer's server flag, roster size and mover table), and compare the answer, the
out parameters, the mover (its status and move chunks too), the network's chunks and DebugStatusChunk's calls (logged),
the map's cells, the Fatal reports, and everything else the world compares.
"""
import ctypes
import os
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_ESP  # noqa: E402
import netchunks  # noqa: E402
from original import finish  # noqa: E402
from terrain import GAME_MAP, Fail, f32  # noqa: E402
from test_artlry import OBJECT_LIST, QUEUE_ADD_LIST, QUEUE_ADD_NODE, QUEUE_NODE_CTOR  # noqa: E402
from test_effects import I32, P, U64  # noqa: E402
from test_gvmove import F32P, I8P, GVMove, bits  # noqa: E402
from test_mover import HEAP_FREE, HEAP_MALLOC  # noqa: E402
from test_mover_paths import PILOT_VEHICLE  # noqa: E402
from warrior import PILOT_PATHS  # noqa: E402
from test_refit import TMAP_GLOBAL, VEHICLE  # noqa: E402
from test_teams import FATAL  # noqa: E402
from test_wchunk import FILE_CTOR, FILE_DELETE, FILE_DTOR, FILE_NEW, FILE_WRITE_STRING  # noqa: E402
from fastfiles import s32  # noqa: E402

SIGNATURES = {
    'probe_gn_hooks': ([], None), 'probe_gn_unhook': ([], None), 'probe_gn_roster': ([ctypes.c_int32], None),
    'probe_gn_log': ([ctypes.POINTER(U64), ctypes.c_int32], ctypes.c_int32),
    'probe_gn_dynamics_new': ([ctypes.c_float], P), 'probe_gn_dynamics_set': ([P, ctypes.c_float], None),
    'probe_gn_field934': ([P, ctypes.c_int32, ctypes.c_int32], ctypes.c_int32),
    'probe_gn_count_type': ([P], P), 'probe_gn_restore_type': ([P, P], None),
    'probe_art_set_explosion': ([P, ctypes.c_int32, ctypes.c_float], None),
    'probe_gn_cell_diagonal': ([ctypes.c_float], None),
    'probe_gn_armor': ([P, ctypes.c_int32, ctypes.c_float], ctypes.c_float),
    'probe_gn_block': ([P, ctypes.POINTER(ctypes.c_int32)], None), 'probe_gn_list_drop': ([P], None),
    'probe_gh_nohit': ([P, I32], None),
    'probe_gn_mines': ([ctypes.c_int32, ctypes.c_float, ctypes.c_float, ctypes.c_float], None),
    'probe_gn_call': ([P, ctypes.c_int32, ctypes.c_int32, ctypes.c_uint32, I8P, ctypes.POINTER(ctypes.c_int32), F32P],
                      ctypes.c_int32),
    'probe_art_block_list': ([ctypes.c_char_p], P), 'probe_art_list_add': ([P, P], None),
    'probe_smap_cells': ([], P),
}
# The original's addresses: the vehicle's slots this test sets, then each function by the probe's number.
SLOT_FUNCTIONS = {0x40: 0x0066a460, 0x228: 0x0066d890, 0x230: 0x0066b8f0, 0x254: 0x0066fb60, 0x258: 0x0066fd90,
                  0x260: 0x0066fea0, 0x264: 0x0066ff80, 0x270: 0x0066a310,
                  0x50: 0x0066f7e0, 0xe8: 0x0066f730}  # (calcHitLocation and relFacingTo: the mines roll where they hit)
FUNCTIONS = {0: 0x0066a460, 1: 0x0066d890, 2: 0x0066b8f0, 3: 0x0066d080, 4: 0x0066d470, 5: 0x0066fb60, 6: 0x0066fd90,
             7: 0x0066fea0, 8: 0x0066ff80, 9: 0x0066a310}
NAMES = ('handleStaticCollision', 'crashAvoidanceSystem', 'mineCheck', 'netUpdateMovePath', 'netUpdateMovement',
         'buildStatusChunk', 'handleStatusChunk', 'buildMoveChunk', 'handleMoveChunk', 'getBodyState')
GV_DYNAMICS_VT, GV_CONTROL_VT, STATUS_CHUNK_VT = 0x0077e1e0, 0x0077e584, 0x0077db18
MINE_CHUNK, DEBUG_STATUS = 0x00605d10, 0x006848a0
MAP_CELL_DIAGONAL = 0x00807ff4
MINE_EXPLOSION, MINE_SPLASH_DAMAGE, MINE_SPLASH_RANGE, MINE_DAMAGE = 0x00808c98, 0x00808c8c, 0x00808bc0, 0x00808fd8
MAX_VELOCITY = 0x007de664
TILE_MUL = 0x00807be4  # tileMulMAPCELL_DIM (the map's loading fills it: 240 tiles, three cells each)
# The classes a list's objects stand as (handleStaticCollision looks at 0x10, 0x15, 0x16 and 0x1b through their
# own block and vertex, 0x18 through the vehicle's: a real terrain object's, the bounds test's).
LIST_CLASSES = (0x10, 0x15, 0x16, 0x1b, 0x10, 0x15, 5, 2)
# The classes a target of buildStatusChunk stands as (its switch: the parts, the movers, 0x1c, 0x1d, others).
TARGET_CLASSES = (2, 3, 4, 1, 0x10, 0x13, 0x15, 0x19, 0x1b, 0x1e, 0x20, 0x1c, 0x1d, 0x11, 9)
# Places the rounds must reach in the original, by address (counted as they run): each function's basic blocks (a
# jump's target and the instruction after a conditional one).
BLOCKS = {
    'handleStaticCollision': (0x66a460, 0x66a475, 0x66a491, 0x66a4cf, 0x66a4de, 0x66a4e5, 0x66a517, 0x66a52d, 0x66a551,
                              0x66a56a, 0x66a574, 0x66a578, 0x66a585, 0x66a588, 0x66a58c),
    'crashAvoidanceSystem': (0x66d890, 0x66d8a7, 0x66d8b1, 0x66d8ba, 0x66d8d0, 0x66d8d9, 0x66d8ec, 0x66d8f5, 0x66da9c,
                             0x66daa1, 0x66daa6, 0x66daab, 0x66daff, 0x66db0a, 0x66db11, 0x66db6c, 0x66db70, 0x66db77,
                             0x66db7e, 0x66db82, 0x66db9c, 0x66dbaf, 0x66dbb3, 0x66dbba, 0x66dbc1, 0x66dbc5, 0x66dbce,
                             0x66dbd5, 0x66dbdc, 0x66dc0f),
    'mineCheck': (0x66b8f0, 0x66b904, 0x66b912, 0x66b920, 0x66b934, 0x66b948, 0x66b95a, 0x66b965, 0x66b98c, 0x66b9a1,
                  0x66b9b4, 0x66b9c1, 0x66b9e0, 0x66b9e6, 0x66ba01, 0x66ba08, 0x66ba0d, 0x66ba15, 0x66ba20, 0x66ba22,
                  0x66ba26, 0x66ba2d, 0x66ba43, 0x66ba49, 0x66ba50, 0x66ba53, 0x66ba64, 0x66ba69, 0x66ba79, 0x66ba7b,
                  0x66ba7e, 0x66ba85, 0x66ba8a, 0x66ba8f, 0x66ba94, 0x66ba9b, 0x66ba9d, 0x66bad3, 0x66bad8, 0x66badb,
                  0x66bae4, 0x66bae9, 0x66bb00, 0x66bb19, 0x66bb30, 0x66bb44, 0x66bb4a, 0x66bb56, 0x66bb64, 0x66bba6,
                  0x66bbcd, 0x66bbe2, 0x66bc05, 0x66bc26, 0x66bc38, 0x66bc48, 0x66bc59, 0x66bc60, 0x66bc6e, 0x66bcea,
                  0x66bcff, 0x66bd2b, 0x66bd3d, 0x66bd4d, 0x66bd5a, 0x66bd5c, 0x66bd7f, 0x66bd89),
    'netUpdateMovePath': (0x66d080, 0x66d0d5, 0x66d0dc, 0x66d0e8, 0x66d14f, 0x66d157, 0x66d177, 0x66d197, 0x66d1b7,
                          0x66d1ef, 0x66d1f7, 0x66d20d, 0x66d221, 0x66d24b, 0x66d258, 0x66d25f, 0x66d27a, 0x66d283,
                          0x66d285, 0x66d29f, 0x66d2a8, 0x66d2ad, 0x66d2c2, 0x66d2c9, 0x66d2dc, 0x66d2ef, 0x66d2f8,
                          0x66d2fd, 0x66d305, 0x66d31e, 0x66d32d, 0x66d33a, 0x66d355, 0x66d364, 0x66d36b, 0x66d376,
                          0x66d379, 0x66d391, 0x66d396, 0x66d3a8, 0x66d3af, 0x66d3bf, 0x66d3cf, 0x66d3d8, 0x66d3e1,
                          0x66d3e6, 0x66d3eb, 0x66d3fd, 0x66d400, 0x66d40d, 0x66d420, 0x66d433, 0x66d43b, 0x66d445,
                          0x66d44e, 0x66d455),
    'netUpdateMovement': (0x66d470, 0x66d4d2, 0x66d4df, 0x66d4f1, 0x66d504, 0x66d506, 0x66d509, 0x66d511, 0x66d52a,
                          0x66d52d, 0x66d534, 0x66d53c, 0x66d559, 0x66d561, 0x66d575, 0x66d583, 0x66d591, 0x66d5a4,
                          0x66d5b3, 0x66d60e, 0x66d61a),
    'buildStatusChunk': (0x66fb60, 0x66fba5, 0x66fbaa, 0x66fbb2, 0x66fbb8, 0x66fbc6, 0x66fbd3, 0x66fbe5, 0x66fcd2,
                         0x66fce1, 0x66fd40, 0x66fd4f),
    'handleStatusChunk': (0x66fd90, 0x66fde0, 0x66fde8, 0x66fdf5, 0x66fdff, 0x66fe03, 0x66fe05, 0x66fe09, 0x66fe14,
                          0x66fe2a, 0x66fe35, 0x66fe3a, 0x66fe3f, 0x66fe4a, 0x66fe54, 0x66fe66, 0x66fe6d, 0x66fe75,
                          0x66fe7d, 0x66fe91),
    'buildMoveChunk': (0x66fea0, 0x66fed3, 0x66fef0, 0x66ff23, 0x66ff54, 0x66ff64, 0x66ff73),
    'handleMoveChunk': (0x66ff80, 0x66ffec, 0x66fff3, 0x670025, 0x67003a, 0x670043, 0x670049, 0x670078, 0x67007a,
                        0x67007c, 0x670085, 0x670094),
    'getBodyState': (0x66a310,),
}
CHECK_EXTENTS = 0x657d50
# Blocks the rounds do not reach, each with why (the check-in lists them as not checked).
NOT_REACHED = {
    0x66a551: 'a class 0x18 object (its kind is the port\'s MiscTerrainObject: no mover stands as one)',
    0x66ba20: 'the 3 by 3 count at the map\'s top or left edge (the vehicle never stands in the first row or column)',
    0x66ba26: 'the 3 by 3 count at the map\'s left edge', 0x66ba43: 'the 3 by 3 count at the map\'s far edge',
    0x66ba50: 'the 3 by 3 count at the map\'s far edge', 0x66ba9b: 'the "Map Tile out of bounds" assert\'s failing side',
    0x66d2c9: 'a move mode and goal pair netUpdateMovePath\'s mode 1 branch takes (4)',
    0x66fe09: 'a status word naming a part by class 2 or 3 that the object list holds',
    0x66ff23: 'MoveChunk::unpack reporting an error inside buildMoveChunk (not checked whether a packed word can)',
    0x66ffec: 'MoveChunk::unpack reporting an error on a handled word (not checked whether a word can)',
}
COVER = {a: f'{name} {a:#x}' for name, addresses in BLOCKS.items() for a in addresses}


class GVNet(GVMove):
    mover_count = (6, 8)

    def __init__(self):
        super().__init__()
        o = self.o
        for name, (args, res) in {**SIGNATURES, **netchunks.SIGNATURES}.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        vt = self.vtables[VEHICLE]
        for slot, fn in SLOT_FUNCTIONS.items():
            o.u32(vt + slot, fn)
        self.olog = []
        self.sent = ((0, []), (0, []))  # (the original's chunk list and the port's, from with_net)
        self.swapped = {}
        self.struck = 0
        o.write(TILE_MUL, struct.pack('<240i', *[3 * i for i in range(240)]))
        self.words = {5: [0], 7: [0]}
        self.net_rounds = 0
        self.hits_off = True
        self.fatal_stub = None

        def hit(uc, address, size, name):
            self.reached[name] = self.reached.get(name, 0) + 1
        for address, name in COVER.items():
            o.uc.hook_add(UC_HOOK_CODE, hit, name, begin=address, end=address)
        def extents(uc, address, size, _):  # checkExtents(obj1, obj2): obj2's type is asked first (as the port's counting type)
            esp = uc.reg_read(UC_X86_REG_ESP)
            self.olog.append((12, o.r32(esp + 8), o.r32(esp + 4)))
        o.uc.hook_add(UC_HOOK_CODE, extents, None, begin=CHECK_EXTENTS, end=CHECK_EXTENTS)
        at = o.code(b'\xc3')  # (the types' handleCollision, answering 0: the pair is what checkExtents logs)
        o.stub_function(at, lambda o: 0, 8)
        o.u32(self.type_vt + 0x10, at)
        o.stub_function(MINE_CHUNK, lambda o: self.olog.append((8,) + tuple(o.arg(k) & 0xffffffff for k in range(5))),
                        20)

        def debug_status(o):
            entry = [20]
            for chunk in (o.arg(1), o.arg(2)):
                entry += [o.r32(chunk + 4), o.read(chunk + 8, 1)[0], o.r32(chunk + 0xc),
                          struct.unpack('<H', o.read(chunk + 0x1a, 2))[0], struct.unpack('<H', o.read(chunk + 0x1c, 2))[0],
                          o.r32(chunk + 0x20), o.r32(chunk + 0x24)]
            self.olog.append(tuple(entry))
        o.stub_function(DEBUG_STATUS, debug_status)
        self.probe.probe_gn_hooks()

    # The vehicle's dynamics and control data, real on both sides.
    def equip(self, rng, a, w):
        super().equip(rng, a, w)
        if self.hits_off:  # (the original's hit slot is a bare return here; the port's made one: test_gvhits.py runs the real)
            self.probe.probe_gh_nohit(self.ports[a], 1)
        o, p = self.o, self.probe
        data = self.eq[a][4]
        o.u32(data, GV_CONTROL_VT)
        o.u32(a + 0x1e0, STATUS_CHUNK_VT)  # (the chunk's vtable: its build, pack and unpack)
        old = o.r32(a + 0x1cc)
        if old:  # (the world's plain dynamics, let go for the vehicle's own)
            _, words = self.port_words(a)
            self.mover_set(a, ptrs=[(0x1cc, 0, 0)])
            self.call(HEAP_FREE, ecx=self.cache_orig, args=(old,))
            p.probe_mo_drop_cached(words[self.ptr_index[0x1cc]])
            self.blocks[a] = [b for b in self.blocks[a] if b[0] != old]
        d = self.call(HEAP_MALLOC, ecx=self.cache_orig, args=(0x1c,)) & 0xffffffff
        dc = p.probe_gn_dynamics_new(0.0)
        self.check(f'{w}: the dynamics\' block', d, p.probe_mo_block(dc))
        o.write(d, bytes(0x1c))
        self.zero_slack(self.cache_orig, d, 0x1c)
        self.blocks[a].append((d, 0x1c))
        o.u32(d, GV_DYNAMICS_VT)
        self.mover_set(a, ptrs=[(0x1cc, d, dc)])
        self.dyn = getattr(self, 'dyn', {})
        self.dyn[a] = (d, dc)

    def world_made(self, rng, w):
        super().world_made(rng, w)
        # objectList with its first list and no objects, on both sides (the TBlk lists are added to it)
        o = self.o
        queue, node = o.alloc(8), o.alloc(0x18)
        o.write(queue, bytes(8))
        self.call(QUEUE_NODE_CTOR, ecx=node, args=(self.cstr('DEFAULT'),))
        self.call(QUEUE_ADD_LIST, ecx=queue, args=(node,))
        o.u32(OBJECT_LIST, queue)
        self.probe.probe_mw_object_list(1)
        self.compare_everything(f'{w}: the object list made')

    def world_ending(self, rng, w):
        for a in self.eq:
            self.probe.probe_gh_nohit(self.ports[a], 0)
        self.o.u32(OBJECT_LIST, 0)
        self.probe.probe_mw_object_list(0)
        # (the plain Mover's destroy, the original's here, leaves the dynamics: let go by the test, both sides)
        for a, (d, dc) in getattr(self, 'dyn', {}).items():
            self.mover_set(a, ptrs=[(0x1cc, 0, 0)])
            self.call(HEAP_FREE, ecx=self.cache_orig, args=(d,))
            self.probe.probe_mo_drop_cached(dc)
            self.blocks[a].remove((d, 0x1c))
        self.dyn = {}
        if os.environ.get('GVNET_TRACE'):
            for a in self.mine:
                print('   blocks', hex(a), [(hex(x), hex(n)) for x, n in self.blocks[a]], 'ctl', hex(self.o.r32(a + 0x1c8)), 'dyn', hex(self.o.r32(a + 0x1cc)), flush=True)
        super().world_ending(rng, w)

    def orders_set(self, a, data):
        self.o.write(self.eq[a][4] + 4, data[4:])  # (its vtable stays)
        self.probe.probe_gm_data_set(self.ports[a], (ctypes.c_uint8 * 0x18)(*data))

    def compare_orders(self, a, what):
        orig, port = self.o.read(self.eq[a][4], 0x18)[4:], self.orders_get(a)[4:]
        if orig != port:
            k = next(i for i in range(0x14) if orig[i] != port[i])
            raise Fail(f'{what}: the control\'s orders +{k + 4:#x}: original {orig.hex()}, port {port.hex()}')

    # The network game: MPlayer's flags, roster size and mover table (none beyond the roster's 24).
    def with_net(self, rng, call, force=None, roster_min=0):
        o = self.o
        on = rng.random() < 0.5 if force is None else force
        self.sent = ((0, []), (0, []))
        if not on:
            return call()
        slots = [rng.choice(self.mine + [0, 0]) for _ in range(24)] + [0] * (8 * 12)
        if not getattr(self, 'mplayer', 0):
            self.mplayer = o.alloc(netchunks.MPLAYER_SIZE)
        o.write(self.mplayer, bytes(netchunks.MPLAYER_SIZE))
        self.set_network(1, rng.choice((0, 1)), slots)
        n = max(roster_min, rng.choice((0, 3, 24, rng.randrange(25), rng.randrange(25))))
        o.u32(self.mplayer + 0x2c, n)
        self.probe.probe_gn_roster(n)
        self.net_rounds += 1
        self.last_net = (self.network[1], n)
        try:
            return call()
        finally:
            self.sent = (netchunks.original_words(o, self.mplayer), netchunks.port_words(self.probe))
            self.set_network(self.mp)
            self.mplayer = 0

    # The network game's MPlayer is a MultiPlayer on both sides: the hits the vehicle sends are in its chunk list.
    def set_network(self, on, server=0, slots=()):
        if on and not getattr(self, 'mplayer', 0):
            self.mplayer = self.o.alloc(netchunks.MPLAYER_SIZE)
        super().set_network(on, server, slots)
        if on:
            self.o.u32(self.mplayer + netchunks.CHUNK_COUNT, 0)
        self.probe.probe_nc_player(on)
        self.probe.probe_nc_server(server)

    def fatals_logged(self):
        """Fatal reports counted, not ended: both sides go on past one."""
        self.fatal_stub = self.o.stubs[FATAL]
        self.o.stubs[FATAL] = (lambda o: self.orig_fatals.append(o.arg(0)), 0)

    def fatals_ended(self):
        self.o.stubs[FATAL] = self.fatal_stub

    def set_tail(self, m, k, data):
        """One of the vehicle's six tail words (test_gvmove.py's: +0x8a4, 0x8ac, 0x8b8, 0x8d0, 0x8d4, 0x8d8), both sides."""
        out = (ctypes.c_uint8 * 24)()
        self.probe.probe_gm_tail_get(self.ports[m], out)
        tail = bytearray(out)
        tail[4 * k:4 * k + 4] = data
        self.o.write(m + (0x8a4, 0x8ac, 0x8b8, 0x8d0, 0x8d4, 0x8d8)[k], data)
        self.probe.probe_gm_tail_set(self.ports[m], (ctypes.c_uint8 * 24)(*tail))

    # The map's cells about a place.
    def stir_cells(self, rng, row, col, mines):
        o, p = self.o, self.probe
        base, host = o.r32(self.gm), p.probe_smap_cells()
        for r in range(row - 2, row + 3):
            for c in range(col - 2, col + 3):
                if not (0 <= r < self.height and 0 <= c < self.width) or rng.random() < 0.3:
                    continue
                k = r * self.width + c
                w1 = self.tile_word1(r, c)
                if mines:
                    w1 = (w1 & ~0x1e7f800) | (rng.choice((0, 1, 2, 3, 3)) << 11) | (rng.choice((0, 1, 2, 3, 3)) << 13) \
                        | (rng.choice((0, 0, 1, 2, 3)) << 25) | (rng.choice((0, 0, 1, 2, 3)) << 27)
                    w1 = (w1 & ~0x1800) | rng.choice((0, 0x800, 0x1000, 0x1800, 0x6000)) if rng.random() < 0.3 else w1
                else:
                    w1 = rng.getrandbits(32) & rng.getrandbits(32) | (w1 & 0x7fff)
                self.write_both(base + 8 * k + 4, host + 8 * k + 4, struct.pack('<I', w1 & 0xffffffff))

    # A round's preparation, as test_gvmove.py's.
    def prepare(self, rng, w):
        o = self.o
        vehicles = [a for a in self.mine if self.kinds[a] == VEHICLE and o.r32(a + 0x3c)]
        if not vehicles:
            return None
        m = rng.choice(vehicles)
        self.mover_fields(rng, m, place=True)
        pilot = o.r32(m + 0x124)
        if not pilot:
            pilot = rng.choice(self.pilots)
            self.mover_set(m, ptrs=[(0x124, pilot, self.o2p[pilot])])
        self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
        for a in self.pilots:
            if not o.r32(a + PILOT_VEHICLE):
                self.pilot_write_pointer(a, PILOT_VEHICLE, m, self.ports[m])
        self.draw_vehicle(rng, m, pilot)
        self.draw_pilot(rng, m, pilot)
        self.draw_paths(rng, m, pilot)
        return m, pilot

    def set_mines(self, rng):
        splash = f32(rng.choice((0.0, 12.0, 30.0)))
        rng_ = f32(rng.choice((0.0, 5.0, 20.0)))
        damage = f32(rng.choice((0.0, 25.0, 60.0)))
        self.o.u32(MINE_EXPLOSION, 0xffffffff)
        self.o.write(MINE_SPLASH_DAMAGE, struct.pack('<f', splash))
        self.o.write(MINE_SPLASH_RANGE, struct.pack('<f', rng_))
        self.o.write(MINE_DAMAGE, struct.pack('<f', damage))
        self.probe.probe_gn_mines(-1, splash, rng_, damage)

    # What each function needs.
    def setup(self, rng, m, pilot, fn):
        o, p = self.o, self.probe
        d, dc = self.dyn[m]
        v = f32(rng.choice((0.0, 3.0, -2.0, 9.5, 30.0)))
        o.write(d + 0x18, struct.pack('<f', v))
        p.probe_gn_dynamics_set(dc, v)
        f934 = rng.choice((0, 1, 1))
        o.u32(m + 0x934, f934)
        p.probe_gn_field934(self.ports[m], 1, f934)
        self.mover_set(m, [(0x24, struct.pack('<i', rng.choice((0, 1, 1, 1)))),
                           (0x34, struct.pack('<i', rng.choice((-1, -1, 0, 1, 2)))),
                           (0x790, struct.pack('<i', rng.choice((0, 1)))),
                           (0x1dc, struct.pack('<i', rng.randrange(32))),
                           (0x7d4, struct.pack('<i', rng.choice((0, 1, 3, 5, 6)))),
                           (0x7e0, struct.pack('<f', f32(rng.choice((0.0, 2.5, 10.0))))),
                           (0x20c, struct.pack('<I', rng.choice((0, 1))))])
        if fn == 2:
            self.set_mines(rng)
            rec = o.r32(m + 0x3c)
            row, col = struct.unpack('<ii', o.read(rec + 4, 8))
            self.stir_cells(rng, row, col, True)
            if o.r32(m + 0x10c):  # (a sweeper's points: it spends one, and is done at none)
                points = f32(rng.choice((1.0, 1.0, 2.0, 0.5, 5.0)))
                o.write(o.r32(m + 0x10c), struct.pack('<f', points))
                self.probe.probe_gn_armor(self.ports[m], 1, points)
            if not o.r32(m + 0x10c):  # (no armor block: no sweeper, the original's would read through 0)
                self.set_tail(m, 3, struct.pack('<i', 0))
        if fn == 1 and rng.random() < 0.15:  # (a pilot waiting out the mission: crash avoidance leaves it alone)
            self.pilot_write(pilot, 0x1dcc, struct.pack('<f', f32(rng.choice((999995.0, 1.0e7)))))
        ap = o.r32(m + 0x1c4)
        if ap in self.o2p and fn in (4, 5, 9):  # (the body state: the chunk keeps 0 to 3)
            state = rng.choice((0, 1, 2, 3, 3, 4, -1, 9))
            o.u32(ap + 0x74, state & 0xffffffff)
            p.probe_gm_appearance_state(self.o2p[ap], state)
        if fn == 3:  # (the move mode and goal pairs of its branches)
            mode, goal = rng.choice(((1, 1), (1, 2), (2, 2), (2, 1), (2, 3), (2, 4), (2, 0), (3, 3), (4, 4)))
            self.pilot_write(pilot, 0x1db8, struct.pack('<ii', mode, goal))
        if fn == 1:
            rec = o.r32(m + 0x3c)
            row, col = struct.unpack('<ii', o.read(rec + 4, 8))
            self.stir_cells(rng, row, col, False)

    def valid_steps(self, rng, m, pilot):
        """The pilot's two paths' steps a chunk is built from on cells of the map: the first path's from its current
        step on, the first by the vehicle's own cell and each next by the one before, the second's from its start on,
        by the first's last (a chunk's cells index the original's tables, and its relations go into the packed word:
        a step off them, on the last one or far from it is the pathfinder's bug, not these functions')."""
        o = self.o
        ports = dict(self.paths)
        rec = o.r32(m + 0x3c)
        tr, tc, cr, cc = struct.unpack('<4i', o.read(rec + 4, 16))
        here = (tr * 3 + cr, tc * 3 + cc)
        cells = {}
        pilot = o.r32(m + 0x124)  # (the vehicle's own now: its pilot's paths are what a chunk is built from)
        first, second = (o.r32(pilot + PILOT_PATHS + 4 * j) for j in range(2))
        if not o.r32(first + 0x1c):  # (getMovePath swaps a finished path out: the other is the one a chunk starts from)
            first, second = second, first

        def walk(pa, indexes, start):
            r, c = start
            for i in indexes:
                dr, dc = rng.choice([(a, b) for a in (-1, 0, 1) for b in (-1, 0, 1) if (a, b) != (0, 0)
                                     and 3 <= r + a <= self.height * 3 - 4 and 3 <= c + b <= self.width * 3 - 4])
                r, c = r + dr, c + dc
                cells[pa, i] = (r, c)
                self.write_both(pa + 0x28 + 0x1c * i, ports[pa] + 0x28 + 0x1c * i, struct.pack('<4h', r // 3, c // 3, r % 3, c % 3))
                self.write_both(pa + 0x40 + 0x1c * i, ports[pa] + 0x40 + 0x1c * i, bytes([rng.randrange(8)]))
                reach = rng.choice((10.0, 100.0, 400.0))  # (a step's point near the vehicle or far: handleMoveChunk walks back to the first near)
                at = struct.pack('<3f', *(f32(a + rng.uniform(-reach, reach)) for a in struct.unpack('<3f', o.read(m + 0x18, 12))))
                self.write_both(pa + 0x34 + 0x1c * i, ports[pa] + 0x34 + 0x1c * i, at)
        cur, total = o.r32(first + 0x20), o.r32(first + 0x18)
        walk(first, range(max(cur, 0), min(cur + 6, 200)), here)
        walk(second, range(0, 6), cells.get((first, total - 1), here))

    def list_objects(self, rng, m):
        """The TBlk list of the vehicle's block with 0 to 3 movers standing as classes it looks at, most at its vertex."""
        o, p = self.o, self.probe
        out = (ctypes.c_int32 * 2)()
        p.probe_gn_block(self.ports[m], out)
        name = f'TBlk{out[0]}'
        node = o.alloc(0x18)
        self.call(QUEUE_NODE_CTOR, ecx=node, args=(self.cstr(name),))
        self.call(QUEUE_ADD_LIST, ecx=o.r32(OBJECT_LIST), args=(node,))
        pn = p.probe_art_block_list(name.encode())
        x, y, z = struct.unpack('<3f', o.read(m + 0x18, 12))
        chosen, saved = [], {}
        radius = f32(rng.choice((0.0, 4.0, 8.0, 12.0)))  # (the types' circles: what the objects' reach is)
        for a in self.mine:
            t = o.r32(a + 0x14)
            if t in self.o2p:
                o.write(t + 0x20, struct.pack('<f', radius))
                p.probe_art_set_explosion(self.o2p[t], o.r32(t + 0x14) - (1 << 32) if o.r32(t + 0x14) >> 31 else o.r32(t + 0x14), radius)
        for a in rng.sample([a for a in self.mine if a != m], rng.randrange(0, 4)):
            saved[a] = o.r32(a + 4)
            fields = [(4, struct.pack('<i', rng.choice(LIST_CLASSES))),
                      (0x24, struct.pack('<i', rng.choice((0, 1, 1))))]
            if rng.random() < 0.75:  # (in the vehicle's vertex, within reach of its circle)
                fields.append((0x18, struct.pack('<3f', f32(x + rng.uniform(-6, 6)), f32(y + rng.uniform(-6, 6)), z)))
            self.mover_set(a, fields)
            self.call(QUEUE_ADD_NODE, ecx=node, args=(a,))
            p.probe_art_list_add(pn, self.ports[a])
            self.swapped[a] = p.probe_gn_count_type(self.ports[a])
            chosen.append(a)
        return node, pn, chosen, saved

    def list_drop(self, node, pn, chosen, saved):
        o = self.o
        prev = o.r32(o.r32(OBJECT_LIST) + 4)
        for a in chosen:
            o.u32(a + 0x10, 0)
        o.u32(node + 0xc, 0)
        o.u32(node + 0x10, 0)
        # the node off the end of objectList's lists
        queue = o.r32(OBJECT_LIST)
        before, at = 0, o.r32(queue)
        while at and at != node:
            before, at = at, o.r32(at + 8)
        if before:
            o.u32(before + 8, 0)
        o.u32(queue + 4, before)
        self.probe.probe_gn_list_drop(pn)
        for a, cls in saved.items():
            self.mover_set(a, [(4, struct.pack('<i', cls))])
            self.probe.probe_gn_restore_type(self.ports[a], self.swapped.pop(a))

    def target_class(self, rng, pilot):
        """The pilot's last target stands as one of buildStatusChunk's classes for the call."""
        o = self.o
        t = rng.choice([a for a in self.mine if o.r32(a + 0x1dc) is not None])
        cls = rng.choice(TARGET_CLASSES)
        saved = o.r32(t + 4)
        part = rng.choice((rng.randrange(32), rng.randrange(0x1000, 0x1000 + 0xc80 * 250), rng.randrange(0x802c8, 0x803c8),
                           rng.randrange(0x6400, 0x6400 + 0x14 * 5 * 128)))
        self.mover_set(t, [(4, struct.pack('<i', cls)), (0xc, struct.pack('<i', part)), (0x1dc, struct.pack('<i', rng.randrange(32)))])
        self.set_last_target(pilot, t)
        return t, saved

    def word_for(self, rng, kind):
        pool = self.words[kind]
        w = rng.choice(pool)
        roll = rng.random()
        if roll < 0.2:
            w = rng.getrandbits(32)
        elif roll < 0.4:
            w ^= 1 << rng.randrange(32)
        if kind == 7:
            # (a cell's tile row or column from 240 on indexes past tileMulMAPCELL_DIM: the original reads what lies
            # beyond it, the port's FIX (A) answers the tile times 3; MoveChunk::unpack's, not this story's: and a path
            # set from the word reaches cells off the map, which the original's isBlocked and world tables read past: the
            # first cell stays four in from the edge, its three moves can't leave)
            col, row = (w >> 12) & 0x3ff, w >> 22
            w = (w & 0xfff) | (4 + col % (3 * self.width - 8)) << 12 | (4 + row % (3 * self.height - 8)) << 22
        return w

    # The call, on both sides.
    def call_net(self, rng, m, fn, what):
        o, p = self.o, self.probe
        c = self.ports[m]
        S = self.scr
        steer = rng.choice((0, 0, rng.randrange(-120, 120)))
        throttle = rng.choice((0, -1, rng.randrange(-100, 101), 100, -100))
        turn = f32(rng.choice((0.0, rng.uniform(-200, 200), rng.uniform(-3, 3))))
        longs = [-1, rng.choice((-100, -50)), rng.choice((100, 50))]
        first = rng.choice((0, 1, -1, 5))
        word = self.word_for(rng, 5) if fn == 6 else self.word_for(rng, 7) if fn == 8 else 0
        o.write(S, struct.pack('<bb', steer, throttle))
        o.write(S + 0x10, struct.pack('<3i', *longs))
        o.write(S + 0x20, struct.pack('<f', turn))
        bytes_, longs_, turn_ = (ctypes.c_int8 * 2)(steer, throttle), (ctypes.c_int32 * 3)(*longs), ctypes.c_float(turn)
        args = {3: (S, S + 1, S + 0x20, S + 0x10, S + 0x14, S + 0x18), 6: (first, word), 8: (word,)}.get(fn, ())
        self.last_m = m
        rec = o.r32(m + 0x3c)
        row, col = struct.unpack('<ii', o.read(rec + 4, 8))
        self.last = (fn, word, first, bytes(o.read(m + 0x210, 0x58)), o.r32(m + 0x934), s32(o.r32(m + 0x34)),
                     hex(self.tile_word1(row, col)), row, col, struct.unpack('<2i', o.read(rec + 0xc, 8)),
                     o.r32(m + 0x8d0), o.r32(m + 0x8d8))
        extras = None
        if fn == 0:
            extras = self.list_objects(rng, m)
            self.trace('list made')
        if fn == 5:
            extras = self.target_class(rng, o.r32(m + 0x124))
        self.fatals_logged()

        def both():
            oret = self.call(FUNCTIONS[fn], ecx=m, args=args) & 0xffffffff
            pret = p.probe_gn_call(c, fn, first, word, bytes_, longs_, ctypes.byref(turn_))
            return oret, pret
        try:
            if fn == 2:  # (the mine's hit packs the vehicle's roster place: one inside the roster)
                self.mover_set(m, [(0x1dc, struct.pack('<i', 0))])
            oret, pret = self.with_net(rng, both, True if fn in (5, 6) else None, roster_min=1 if fn == 2 else 0)  # (the chunks' roster is MPlayer's: the original reads through none)
        finally:
            self.fatals_ended()
            self.trace('called')
            if fn == 0:
                self.list_drop(*extras)
                self.trace('dropped')
            if fn == 5:
                t, saved = extras
                self.mover_set(t, [(4, struct.pack('<i', saved))])
        if fn in (1, 3, 5, 6, 7, 8, 9):
            self.check(f'{what}: {NAMES[fn]}\'s answer', s32(oret), pret)
        if fn == 3:
            self.check(f'{what}: the bytes', list(struct.unpack('<bb', o.read(S, 2))), [bytes_[0], bytes_[1]])
            self.check(f'{what}: the longs', list(struct.unpack('<3i', o.read(S + 0x10, 12))), list(longs_))
            ot = struct.unpack('<f', o.read(S + 0x20, 4))[0]
            if abs(ot - turn_.value) > 1e-4 * max(1.0, abs(ot)):
                raise Fail(f'{what}: the turn: original {ot!r}, port {turn_.value!r}')
        if fn in (3, 4):
            self.compare_orders(m, what)
            self.compare_tail_fields(m, what)
            omv = struct.unpack('<f', o.read(MAX_VELOCITY, 4))[0]
            pmv = p.probe_gm_maxvel()
            if abs(omv - pmv) > 1e-3 * max(1.0, abs(omv)):
                raise Fail(f'{what}: MaxVelocityMag: original {omv!r}, port {pmv!r}')
        self.check(f'{what}: field934', o.r32(m + 0x934), p.probe_gn_field934(c, 0, 0) & 0xffffffff)
        if fn == 5:
            self.words[5].append(o.r32(m + 0x208))
        if fn == 7:
            self.words[7].append(o.r32(m + 0x210 + 0x54))
        self.compare_log(what)

    def trace(self, text):
        if os.environ.get('GVNET_TRACE'):
            print('  ', text, flush=True)

    def compare_log(self, what):
        p2o = {self.ports[a]: a for a in self.mine}  # (the movers now: a destroyed one's host address comes again)
        out = (U64 * 512)()
        n = self.probe.probe_gn_log(out, 512)
        port, i = [], 0
        while i < n:
            kind = out[i]
            size = {8: 6, 12: 3, 20: 15}[kind]
            entry = [int(x) for x in out[i:i + size]]
            if kind == 12:
                entry[1] = p2o.get(entry[1], entry[1])
                self.struck += 1
                entry[2] = p2o.get(entry[2], entry[2])
            port.append(tuple(entry))
            i += size
        orig, self.olog = self.olog, []
        if os.environ.get('GVNET_TRACE') and orig != port:
            print('MOVERS', [hex(a) for a in self.mine], flush=True)
        self.check(f'{what}: the network and debug calls', orig, port)
        self.check(f'{what}: the hit chunks sent', *self.sent)
        self.sent = ((0, []), (0, []))

    def net_step(self, rng, w):
        prep = self.prepare(rng, w)
        if prep is None:
            return
        m, pilot = prep
        fn = rng.choice((0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 5, 5, 5, 5, 5, 6, 6, 6, 6,
                         6, 7, 7, 7, 8, 8, 8, 8, 9))
        self.rounds[fn] = self.rounds.get(fn, 0) + 1
        what = f'{w} {NAMES[fn]}'
        if os.environ.get('GVNET_TRACE'):
            print('round', what, flush=True)
        self.setup(rng, m, pilot, fn)
        if fn in (7, 8):
            self.valid_steps(rng, m, pilot)
        if fn == 8:  # (how near a step must be for handleMoveChunk's walk back along the path to stop at it)
            reach = f32(rng.choice((18.065557, 400.0, 3000.0, 20000.0, 1.0e6)))
            self.o.write(MAP_CELL_DIAGONAL, struct.pack('<f', reach))
            self.probe.probe_gn_cell_diagonal(reach)
        try:
            self.call_net(rng, m, fn, what)
            self.compare_everything(what)
        except Fail as e:
            if os.environ.get('GVNET_TRACE'):
                print('LAST', hex(self.last_m), hex(self.ports[self.last_m]), self.last[:3], self.last[4:], 'net', getattr(self, 'last_net', None), flush=True)
            raise
        except UcError as e:
            from unicorn.x86_const import UC_X86_REG_ECX, UC_X86_REG_EIP
            if os.environ.get('GVNET_TRACE'):
                rec = self.o.r32(m + 0x3c)
                print('CHUNK', self.o.read(m + 0x210, 0x58).hex(), 'pos', struct.unpack('<5i', self.o.read(rec + 4, 20)), flush=True)
            raise Fail(f'{what}: the original stopped at {self.o.uc.reg_read(UC_X86_REG_EIP):#x} with ecx '
                       f'{self.o.uc.reg_read(UC_X86_REG_ECX):#x} ({e}); vehicle {m:#x}, pilot {self.o.r32(m + 0x124):#x}')

    def step(self, rng, what):
        self.net_step(rng, what)


def main():
    worlds = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    steps = int(sys.argv[2]) if len(sys.argv) > 2 else 50
    rng = random.Random(12001)
    t = GVNet()
    name = 'Achilles'
    try:
        if t.load(name) != 0:
            raise Fail(f'{name}: the map did not load')
        t.dump_stubs()
        gm = t.o.r32(GAME_MAP)
        t.gm, t.height, t.width = gm, s32(t.o.r32(gm + 4)), s32(t.o.r32(gm + 8))
        t.anywhere, _ = t.points(rng, 40)
        t.map_name = name
        t.make_move_map(rng)
        for _ in range(worlds):
            t.world(rng, steps)
        t.drop_move_map()
        for a in (FILE_NEW, FILE_CTOR, FILE_WRITE_STRING, FILE_DTOR, FILE_DELETE):
            t.o.stubs.pop(a, None)
        t.o.u32(TMAP_GLOBAL, 0)
        t.unload(name)
        t.probe.probe_mo_unhook()
        t.probe.probe_tm_unhook()
        t.probe.probe_gn_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    missed = [n for a, n in COVER.items() if n not in t.reached and a not in NOT_REACHED]
    skipped = sorted(a for a in NOT_REACHED if COVER[a] in t.reached)  # (reached now: the list is stale)
    missed += [f'{COVER[a]} (listed as not reached, but is)' for a in skipped]
    rounds = ', '.join(f'{NAMES[k]} {v}' for k, v in sorted(t.rounds.items()))
    blocks = ', '.join(f'{n} {sum(1 for a in addresses if COVER[a] in t.reached)}/{len(addresses)}'
                       for n, addresses in BLOCKS.items())
    finish(not missed, f'{"ok" if not missed else "NOT REACHED " + str(missed)}: {worlds} worlds of {steps} rounds '
                       f'({rounds}; {t.net_rounds} in a network game; {t.struck} objects struck by a static collision); blocks reached {blocks}: as the original')


if __name__ == '__main__':
    main()
