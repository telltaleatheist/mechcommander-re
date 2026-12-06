"""Walls, bridges and forests (MiscTerrainObject, docs/bridges.md) against the original x86 on test_terrobjs.py's
world (test_trains.py's: Achilles, the fires, the TBlk lists).

    python tests/differential/test_bridges.py [rounds]

A long-range map (GlobalMap) in systemHeap on both sides, made up over GameMap's cells: its areas bytes (255 areas)
or shorts (400) at random, each area's record with up to three doors, the doors, the cost table. Walls made as the object
block manager makes them from a .bdg record (createObject of type 0x1c0, then its vertex, block and kind set, and
when it starts damaged its kind's DmgLevel and one, +0x44 and +0x54), most given their first update (where they
stand, and whether their tile's cells make them start destroyed), most put on their block's TBlk list.

Then `rounds` random rounds: new walls; the functions with the fields drawn at random (update, render, kill,
handleEvent, getBlockAndVertexNumber, handleWeaponHit, killFireObject, lightOnFire, getAppearance, the type's
handleCollision and handleDestruction, isRevealed, setDamage, getDamage, init(), clearLineOfFire,
restoreLineOfFire, isBuilding, getScreenPos, drawBars); their tiles' cells, their vertices' overlay tiles, the
type's DmgLevels, ForestFireFX (none or a fire) and explosion drawn at random; fires reaching the walls
(FireType::handleCollision, a fire's handleStaticCollision on its block's list, the fires' update and finish: a
forest's fire burnt out); render passes (the draw list compared: the damage bars and the forests' edges); a long-range
area of none under a falling bridge (Fatal on both sides, the port then settled as the original stopped). After each:
the answer, every wall's bytes (the original's layout), every fire's, the map's cells, every wall's overlay tile,
bridge.cpp's cellArray, Terrain::forceRedraw, the long-range map's areas, doors and cost table (a fallen bridge's
area closed: GlobalMap::closeArea), the hooks' log, what was put on objectList's first list, the random seed; the
heaps every 200 rounds and at the end, every wall and fire deleted.

Never asked (the original's crashes, the port's FIX (A)s: tests/test_bridges_bounds.cpp): no GameMap, no long-range map, a
vertex off the map, a ForestFireFX that isn't a fire (its owner written past a smaller object), a class 0x18 collidee
that isn't a wall, a wall deleted while its fire burns.
"""
import ctypes
import random
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402

import netchunks  # noqa: E402
import test_effects as fx  # noqa: E402
from fastfiles import s32  # noqa: E402
from objtypes import GameEnded  # noqa: E402
from original import finish  # noqa: E402
from heaps import MALLOC as HEAP_MALLOC  # noqa: E402
from terrain import LAND, Fail, bits, f32  # noqa: E402
from test_globalmap import GM_NEW, GM_SIZE  # noqa: E402
from test_effects import I32, F, P, U32, U64, PU32, close, fl  # noqa: E402
from test_terrobjs import (BLOCK_OFFSETS, CLAN_VISIBLE_BITS, FIRE, LIGHT, QUEUE_ADD_NODE, SCREEN_POS_X,  # noqa: E402
                           SCREEN_POS_Y, SET_FLAG, VISIBLE_BITS, TerrObjs, terrobj_world)

BRIDGE = 13
fx.NAMES.update({BRIDGE: 'wall'})
fx.SIZES.update({BRIDGE: 0x58})
fx.DELETING_DTOR.update({BRIDGE: 0x00653850})
PACKET_KIND = {BRIDGE: 0xf, FIRE: 5}
FUNCTIONS = {0: 0x00653bf0, 1: 0x00653f00, 3: 0x00653810, 5: 0x00653e60, 6: 0x00653830, 7: 0x00654ed0,
             8: 0x006537e0, 10: 0x00654d30, 11: 0x00653800, 12: 0x00653b60, 13: 0x00653be0, 14: 0x00655090,
             17: 0x00654660, 21: 0x006537f0, 26: 0x006537d0, 27: 0x00654da0, 28: 0x00654e40, 29: 0x00653820,
             30: 0x00653ec0, 31: 0x00654340}
TYPE_FUNCTIONS = (12, 13)  # called on the type (ecx), the object first
ANSWERS = (0, 3, 5, 7, 12, 13, 14, 29)
DRAWS = (1, 31)  # the draw list compared after
GET_OVERLAY, SET_OVERLAY = 0x0073c060, 0x0073c040
CELL_ARRAY, FORCE_REDRAW, GLOBAL_MOVE_MAP = 0x007dd024, 0x007a33f8, 0x00807fdc
# The image's pointers: GameObject's (probe_go_get's order) and its fire.
POINTERS = {0x10: 6, 0x14: 0, 0x50: 7}
FLOATS = (0x18, 0x1c, 0x20, 0x48)
UNSET = (0x44,)  # left by createInstance as objectCache's block held it (the port's: 0)
TYPE_FIELDS = dict(explosion=0x14, wall=0x30, medium=0x34, light=0x38, bridge=0x3c, forest=0x40, fire=0x58)
LEVEL_AT = {5: 0x3c, 6: 0x40, 7: 0x30, 8: 0x34, 9: 0x38}
# The overlay tiles a wall's vertex is given: a forest's edges (0xd0a to 0xd0d, 0xd66 to 0xd6d) and those about them,
# the fallen ones (4, 8, 0xf, 0x13), none.
OVERLAYS = tuple(range(0xd08, 0xd10)) + tuple(range(0xd60, 0xd70)) + (4, 8, 0xf, 0x13, 0, 0x30)

U64P = ctypes.POINTER(U64)
SIGNATURES = {
    'probe_mt_kind': ([P], I32), 'probe_mt_get': ([P, ctypes.c_char_p, U64P], None),
    'probe_mt_set': ([P, ctypes.c_char_p], None), 'probe_mt_call': ([P, I32, U64P, U64P], I32),
    'probe_mt_type_field': ([P, I32, U32], I32), 'probe_mt_globals': ([PU32], None),
    'probe_mt_set_globals': ([PU32], None), 'probe_gm_new': ([], P), 'probe_gm_block': ([P], U32),
    'probe_gm_load': ([P], None), 'probe_gm_global': ([P], None), 'probe_heap_malloc': ([P, U32], U32),
    'probe_mo_heap_at': ([P, U32], P),
    'probe_ter_get_tile': ([I32, I32, I32], I32), 'probe_ter_set_tile': ([I32, I32, I32, I32], None),
    'probe_sh_cell_of': ([F, F, F], I32), 'probe_tr_set_cell': ([I32, U32, U32], None),
}


class Bridges(TerrObjs):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.walls = []
        self.global_map = None

    # The long-range map, made as Scenario::init makes it (its block by GlobalMap's operator new) and its lists made
    # up in systemHeap on both sides: the areas over GameMap's cells (all of them an area; none only for the Fatal's
    # round), up to three doors each (DoorInfos), the doors (open), the cost table. Areas up to 400 for the shorts
    # (the original's large map is for 256 and over: shorts past a byte's reach read whole; the made-up one's 3000
    # only grew the cost table). The bytes' map for the first half of the rounds, the shorts' for the second.
    def make_global_map(self, small):
        o, p, r = self.o, self.probe, self.rng
        n = self.height * self.width
        self.small = small
        self.num_areas = 255 if self.small else 400
        self.area_list = [r.randrange(0, self.num_areas) for _ in range(n)]
        num_doors = self.num_areas
        g = self.call(GM_NEW, args=(GM_SIZE,)) & 0xffffffff
        c = p.probe_gm_new()
        self.check('the long-range map\'s block', hex(g), hex(p.probe_gm_block(c)))
        self.area_block = self.malloc_both(n * (1 if self.small else 2))
        infos = [[(r.randrange(num_doors), r.randrange(2)) for _ in range(r.randrange(4))]
                 for _ in range(self.num_areas)]
        info_block = self.malloc_both(3 * sum(len(x) for x in infos))
        areas, k = b'', 0
        for x in infos:
            areas += struct.pack('<hhIibiiiiiii', r.randrange(12), r.randrange(12), info_block + 3 * k if x else 0,
                                 r.choice((0, 1, 2)), len(x), 1, -1, 0, 0, 0, 0, 0)
            k += len(x)
        self.areas_at = self.malloc_both(len(areas), areas)
        self.write_block(info_block, b''.join(struct.pack('<hb', d, side) for x in infos for d, side in x))
        door = bytes(7) + struct.pack('<i', 1) + bytes(0x3b - 11)
        self.doors_at = self.malloc_both(num_doors * 0x3b, door * num_doors)
        self.table_at = self.malloc_both(self.num_areas ** 2, bytes(r.randrange(1, 256) for _ in
                                                                    range(self.num_areas ** 2)))
        self.table_sizes = (len(areas), num_doors * 0x3b, self.num_areas ** 2)
        words = [0, 0, self.height, self.width, 10, self.height // 10, self.width // 10, self.num_areas, num_doors,
                 sum(len(x) for x in infos), 0, self.area_block if self.small else 0,
                 0 if self.small else self.area_block, self.areas_at, self.doors_at, info_block, 0, 0, self.table_at,
                 0, 0, 0]
        self.write_block(g, struct.pack('<22I', *[w & 0xffffffff for w in words]))
        p.probe_gm_load(c)
        o.u32(GLOBAL_MOVE_MAP, g)
        p.probe_gm_global(c)
        self.global_map = g
        self.closed = (0, 0)
        self.write_areas()

    def malloc_both(self, size, data=None):
        """A systemHeap block on both sides, its bytes (and the heap's slack after them) the same."""
        a = self.call(HEAP_MALLOC, ecx=self.sys_orig, args=(max(size, 1),)) & 0xffffffff
        c = self.probe.probe_heap_malloc(self.sys_port, max(size, 1))
        self.check(f'the long-range map: malloc({size:#x})', hex(a), hex(c))
        end = a - 8 + (self.o.r32(a - 8) & ~3)
        self.write_block(a, (data or b'') + bytes(end - a - len(data or b'')))
        return a

    def write_block(self, a, data):
        self.o.write(a, data)
        ctypes.memmove(self.probe.probe_mo_heap_at(self.sys_port, a), data, len(data))

    def write_areas(self, k=None):
        """The area map's entries (or entry k) on both sides."""
        size = 1 if self.small else 2
        part = self.area_list if k is None else [self.area_list[k]]
        data = bytes(part) if self.small else struct.pack(f'<{len(part)}h', *part)
        self.write_block(self.area_block + size * (k or 0), data)

    def compare_global_map(self, what):
        """The long-range map's areas, doors and cost table (closeArea's), on both sides."""
        o, p = self.o, self.probe
        for name, at, n in zip(('areas', 'doors', 'cost table'), (self.areas_at, self.doors_at, self.table_at),
                               self.table_sizes):
            a, c = o.read(at, n), ctypes.string_at(p.probe_mo_heap_at(self.sys_port, at), n)
            if a != c:
                j = next(x for x in range(n) if a[x] != c[x])
                raise Fail(f'{what}: the long-range map\'s {name} from +{j:#x}: original {a[j:j + 8].hex()}, port '
                           f'{c[j:j + 8].hex()}')
        closed = [k for k in range(self.num_areas) if o.r32(self.areas_at + 0x29 * k + 0x19)]
        high = sum(k > 255 for k in closed)
        self.counts['areas closed'] = self.counts.get('areas closed', 0) + len(closed) - self.closed[0]
        if high > self.closed[1]:
            self.counts['areas closed past 255'] = self.counts.get('areas closed past 255', 0) + high - self.closed[1]
        self.closed = (len(closed), high)

    # The objects.
    def add_object(self, addr, port, what):
        kind = self.probe.probe_mt_kind(port)
        if kind != BRIDGE:
            return super().add_object(addr, port, what)
        self.pair(addr, port)
        self.kind[addr] = kind
        return kind

    def port_image(self, addr):
        if self.kind[addr] != BRIDGE:
            return super().port_image(addr)
        img, ptrs = ctypes.create_string_buffer(0x58), (U64 * 12)()
        self.probe.probe_mt_get(self.o2p[addr], img, ptrs)
        return img.raw, list(ptrs)

    def appearances_of(self, addr):
        if self.kind[addr] != BRIDGE:
            return super().appearances_of(addr)
        return []

    def settle_appearances(self, addr):
        if self.kind[addr] != BRIDGE:
            super().settle_appearances(addr)

    def compare_object(self, addr, what, unset=()):
        if self.kind[addr] != BRIDGE:
            return super().compare_object(addr, what, unset)
        o, p = self.o, self.probe
        orig = o.read(addr, 0x58)
        img, ptrs = self.port_image(addr)
        for off in range(4, 0x58, 4):
            if off in unset:
                continue
            a = struct.unpack_from('<I', orig, off)[0]
            if off in POINTERS:
                k = POINTERS[off]
                c = ptrs[k]
                if k == 0:
                    c = p.probe_ot_block(c) if c else 0
                elif c:
                    c = self.to_orig(c, f'{what}: +{off:#x}')
                if a != c:
                    raise Fail(f'{what}: +{off:#x} (a pointer): original {a:#x}, port {c:#x}')
                continue
            c = struct.unpack_from('<I', img, off)[0]
            if off in FLOATS:
                if not close(fl(a), fl(c)):
                    raise Fail(f'{what}: +{off:#x}: original {fl(a)!r}, port {fl(c)!r}')
            elif a != c:
                raise Fail(f'{what}: +{off:#x}: original {a:#x}, port {c:#x}')

    def set_object(self, addr, image):
        if self.kind[addr] != BRIDGE:
            return super().set_object(addr, image)
        orig = bytearray(self.o.read(addr, 0x58))
        for off in range(4, 0x58, 4):
            if off not in POINTERS:
                orig[off:off + 4] = image[off:off + 4]
        orig[0xc:0x10] = struct.pack('<i', netchunks.terrain_part(addr))  # (an id a hit chunk packs)
        self.o.write(addr, orig)
        self.probe.probe_mt_set(self.o2p[addr], bytes(orig))

    def settle(self, addr):
        if self.kind[addr] != BRIDGE:
            return super().settle(addr)
        orig = bytearray(self.o.read(addr, 0x58))
        img = self.port_image(addr)[0]
        for off in UNSET:
            orig[off:off + 4] = img[off:off + 4]
        orig[0xc:0x10] = struct.pack('<i', netchunks.terrain_part(addr))
        self.o.write(addr, bytes(orig))
        self.probe.probe_mt_set(self.o2p[addr], bytes(orig))

    def place_of(self, addr):
        """Its block and vertex (+0x40, +0x3c)."""
        vertex, block = struct.unpack('<ii', self.o.read(addr + 0x3c, 8))
        return block, vertex

    def random_wall(self, addr):
        """A wall's fields at random, as play leaves them."""
        r, o = self.rng, self.o
        img = bytearray(o.read(addr, 0x58))
        struct.pack_into('<i', img, 0x24, r.choice((0, 1, 1)))  # field24
        struct.pack_into('<i', img, 0x28, r.choice((0, 0, 1, -1)))  # selected
        struct.pack_into('<i', img, 0x2c, r.choice((0, 0, 1)))  # field2c
        struct.pack_into('<i', img, 0x30, r.choice((0, 0, 0, 2, 0x102, 1)))  # status (a byte compared with 2)
        struct.pack_into('<i', img, 0x38, r.choice((0, 0, 0, 0, 1)))  # justCreated
        if r.random() < 0.15:
            block, vertex = self.random_place()
            struct.pack_into('<ii', img, 0x3c, vertex, block)
        struct.pack_into('<i', img, 0x44, r.choice((0, 0, 0, 1)))  # its overlay changed
        if r.random() < 0.4:
            kind = s32(o.r32(addr + 0x4c))
            level = s32(o.r32(o.r32(addr + 0x14) + LEVEL_AT[kind])) if kind in LEVEL_AT else 0
            struct.pack_into('<f', img, 0x48, f32(r.choice((0.0, 1.0, level - 0.5, float(level), level + 3.0,
                                                            r.uniform(0, 1.2 * level + 5)))))
        if r.random() < 0.1:
            struct.pack_into('<i', img, 0x4c, r.choice((5, 6, 7, 8, 9, 4, 10, -1)))  # kind
        struct.pack_into('<i', img, 0x54, r.choice((0, 0, 0, 1)))  # destroyed
        return bytes(img)

    def type_field(self, addr, name, word):
        """A field of the wall's type set on both sides (TYPE_FIELDS' name)."""
        off = TYPE_FIELDS[name]
        self.o.u32(self.o.r32(addr + 0x14) + off, word & 0xffffffff)
        if not self.probe.probe_mt_type_field(self.o2p[addr], off, word & 0xffffffff):
            raise Fail(f'the type field {name} (+{off:#x}): not set in the port (test bug)')

    def random_type(self, addr, fires):
        """A DmgLevel, ForestFireFX (none or a fire) or the explosion (none or a light) at random."""
        r = self.rng
        roll = r.random()
        if roll < 0.6:
            self.type_field(addr, r.choice(('wall', 'medium', 'light', 'bridge', 'forest')),
                            r.choice((0, 1, 5, 12, 40, 200)))
        elif roll < 0.85:
            self.type_field(addr, 'fire', r.choice((-1, r.choice(fires), r.choice(fires))))
        else:
            self.type_field(addr, 'explosion', r.choice((-1, r.choice(self.lights))))
        self.counts['types drawn'] = self.counts.get('types drawn', 0) + 1

    # The world's parts about a wall.
    def tile_of(self, addr):
        x, y, z = struct.unpack('<3f', self.o.read(addr + 0x18, 12))
        return self.probe.probe_sh_cell_of(x, y, z)

    def stir_tile(self, addr):
        """Its tile's cells at random: all nine crossable, none, some; the terrain 0x29 or 0x2a; the overlay byte a
        bridge's (0x25, 0x27, 0x37, 0x39) or another."""
        r = self.rng
        k = self.tile_of(addr)
        if k < 0:
            return
        w0, w1 = self.cell(k)
        roll = r.random()
        cells = 0x3ffff if roll < 0.35 else 0 if roll < 0.55 else r.randrange(0, 1 << 18)
        w0 = (w0 & 0x3fff) | (cells << 14)
        if r.random() < 0.2:
            w0 = (w0 & ~0x7f) | r.choice((0x29, 0x2a, 0x10, 0x2b))
        if r.random() < 0.4:
            w1 = (w1 & ~0x7f) | r.choice((0x25, 0x27, 0x37, 0x39, 0x26, 0x3f, 0x3d, 0x10))
        self.set_cell(k, w0, w1)

    def set_overlay(self, addr, tile):
        block, vertex = self.place_of(addr)
        self.call(SET_OVERLAY, ecx=self.o.r32(LAND), args=(block, vertex, tile & 0xffffffff))
        self.probe.probe_ter_set_tile(1, block, vertex, tile)

    def reveal_wall(self, addr):
        """The home side's (and the Clans') seen corners about its vertex, some."""
        o, r, p = self.o, self.rng, self.probe
        block, vertex = self.place_of(addr)
        if not (0 <= block < self.total_blocks and 0 <= vertex < self.vbs * self.vbs):
            return
        col = (block % self.bms) * self.vbs + vertex % self.vbs
        row = (block // self.bms) * self.vbs + vertex // self.vbs
        for which, at in ((0, VISIBLE_BITS), (1, CLAN_VISIBLE_BITS)):
            f = o.r32(at)
            rows, cols = o.r32(f + 4), o.r32(f + 8)
            dr, dc = r.choice(((0, 0), (1, 0), (0, 1), (1, 1)))
            if row + dr < rows and col + dc < cols:
                self.call(SET_FLAG, ecx=f, args=(row + dr, col + dc))
                p.probe_tr_reveal(which, row + dr, col + dc)

    def place_wall_vertex(self, addr):
        """Its vertex drawn somewhere on (or off) the screen, or not drawn (0x11111111)."""
        o, r = self.o, self.rng
        block, vertex = self.place_of(addr)
        i = s32(o.r32(o.r32(BLOCK_OFFSETS) + 4 * block)) + vertex
        if r.random() < 0.15:
            x = y = 0x11111111
        else:
            x, y = r.randrange(-100, 760), r.randrange(-100, 580)
        o.u32(o.r32(SCREEN_POS_X) + 4 * i, x & 0xffffffff)
        o.u32(o.r32(SCREEN_POS_Y) + 4 * i, y & 0xffffffff)
        self.probe.probe_to_screen_vertex(i, x, y)

    def new_wall(self, what, listed=0.7):
        """A wall made as the object block manager makes one from a .bdg record, mostly given its first update, on
        its block's list at `listed`."""
        r, p = self.rng, self.probe
        a = self.create(self.idents[BRIDGE][0], what, unset=UNSET)
        if not a:
            return 0
        self.compare_log(what)
        self.settle(a)
        self.compare_object(a, f'{what}: settled')
        self.walls.append(a)
        block, vertex = self.random_place()
        kind = r.choice((5, 5, 6, 6, 7, 8, 9, 9, 4, 10))
        img = bytearray(self.o.read(a, 0x58))
        struct.pack_into('<ii', img, 0x3c, vertex, block)
        struct.pack_into('<i', img, 0x4c, kind)
        if kind in LEVEL_AT and r.random() < 0.2:
            level = s32(self.o.r32(self.o.r32(a + 0x14) + LEVEL_AT[kind]))
            struct.pack_into('<i', img, 0x54, 1)
            struct.pack_into('<f', img, 0x48, f32(float(level + 1)))
            struct.pack_into('<i', img, 0x44, 1)
        self.set_object(a, bytes(img))
        if r.random() < 0.3:
            self.set_overlay(a, r.choice(OVERLAYS))
        if r.random() < 0.8:
            self.call_fn(a, 0, f'{what}: its first update')
            if r.random() < 0.5:
                self.stir_tile(a)
        if r.random() < listed:
            node, pn = self.block_lists[block]
            self.call(QUEUE_ADD_NODE, ecx=node, args=(a,))
            p.probe_art_list_add(pn, self.o2p[a])
            self.on_block_lists.add(a)
        self.counts['walls made'] = self.counts.get('walls made', 0) + 1
        return a

    # The comparisons.
    def follow_fires(self, what):
        """As the base's; the walls' fires (+0x50) too."""
        super().follow_fires(what)
        o = self.o
        for a in self.walls:
            if a not in self.kind:
                continue
            f = o.r32(a + 0x50)
            if f and f not in self.kind:
                c = self.port_image(a)[1][7]
                if not c:
                    raise Fail(f'{what}: wall {a:#x}\'s fire: original {f:#x}, port none')
                self.add_object(f, c, f'{what}: wall {a:#x}\'s fire')
                self.counts['forest fires'] = self.counts.get('forest fires', 0) + 1

    def compare_globals(self, what):
        out = (U32 * 10)()
        self.probe.probe_mt_globals(out)
        orig = [self.o.r32(CELL_ARRAY + 4 * k) for k in range(9)] + [self.o.r32(FORCE_REDRAW)]
        self.check(f'{what}: cellArray and forceRedraw', [hex(v) for v in orig], [hex(v) for v in out])

    def compare_overlays(self, what):
        o = self.o
        for a in self.walls:
            if a not in self.kind:
                continue
            block, vertex = self.place_of(a)
            orig = s32(self.call(GET_OVERLAY, ecx=o.r32(LAND), args=(block, vertex)))
            self.check(f'{what}: wall {a:#x}\'s overlay tile (block {block}, vertex {vertex})', orig,
                       self.probe.probe_ter_get_tile(1, block, vertex))

    def compare_all(self, what, objects=None):
        super().compare_all(what, objects)
        self.compare_global_map(what)
        for a in (objects if objects is not None else list(self.kind)):
            if a in self.kind and self.kind[a] == BRIDGE:
                self.compare_object(a, f'{what}: wall {a:#x}')
        self.compare_cells(what)
        self.compare_globals(what)
        self.compare_overlays(what)

    # Calls on both sides.
    def call_fn(self, addr, fn, what, *args):
        """fn on both sides with `args`, compared after: the answer (where it has one) and every object. Returns the
        original's answer."""
        o, p = self.o, self.probe
        if self.kind[addr] != BRIDGE:
            return super().call_fn(addr, fn, what, *args)
        words, orig_args, out = [0] * 11, (), None
        if fn == 5:
            ev = o.alloc(0x48)
            o.write(ev, struct.pack('<iiii', args[0], 0, 0, args[1]) + bytes(0x38))
            words[:2], orig_args = [args[0] & 0xffffffff, args[1] & 0xffffffff], (ev,)
        elif fn == 6:
            out = o.alloc(8)
            o.write(out, struct.pack('<ii', args[0], args[1]))
            words[:2], orig_args = [args[0] & 0xffffffff, args[1] & 0xffffffff], (out, out + 4)
        elif fn == 7:
            attacker, master, damage, where, angle, given, chunk = args
            block = 0
            if given:
                block = o.alloc(0x14)
                o.write(block, struct.pack('<IIfIf', attacker, master & 0xffffffff, damage, where & 0xffffffff, angle))
            words[:7] = [self.o2p[attacker] if attacker else 0, master & 0xffffffff, bits(damage),
                         where & 0xffffffff, bits(angle), given, chunk]
            orig_args = (block, chunk)
        elif fn in (10, 17):
            words[0], orig_args = bits(f32(args[0])), (bits(f32(args[0])),)
        elif fn == 12:
            words[0], orig_args = self.o2p[args[0]], (addr, args[0])
        elif fn == 13:
            orig_args = (addr, 0)
        elif fn == 30:
            out = o.alloc(8)
            o.write(out, bytes(8))
            orig_args = (out,)
        elif fn == 31:
            v = [bits(f32(x)) for x in args]
            words[:2], orig_args = v, tuple(v)
        res = (U64 * 9)()
        fatal = False
        try:
            if fn in TYPE_FUNCTIONS:
                a = self.call(FUNCTIONS[fn], ecx=o.r32(addr + 0x14), args=orig_args)
            else:
                a = self.call(FUNCTIONS[fn], ecx=addr, args=orig_args)
                if fn == 21:
                    a = bits(float(o.st0()))
        except GameEnded:
            fatal, a = True, None
        if not p.probe_mt_call(self.o2p[addr], fn, (U64 * 11)(*words), res):
            raise Fail(f'{what}: fn {fn}: not a wall\'s in the probe (test bug)')
        name = f'{what}: wall {addr:#x} fn {fn}'
        if fatal:
            self.area_fatal_settle(addr, name)
            return None
        self.compare_all(name)  # (first: what differs there tells why an answer does)
        if fn in ANSWERS:
            self.check(f'{name}: the answer', s32(a), s32(res[0]))
        elif fn == 21:
            if not close(fl(a), fl(res[0])):
                raise Fail(f'{name}: original {fl(a)!r}, port {fl(res[0])!r}')
        elif fn == 11:
            self.check(f'{name}: the appearance', hex(a), hex(res[0]))
        elif fn == 6:
            self.check(f'{name}: block and vertex', list(struct.unpack('<ii', o.read(out, 8))),
                       [s32(res[0]), s32(res[1])])
        elif fn == 30:
            got = struct.unpack('<2f', o.read(out, 8))
            if not all(close(x, fl(y)) for x, y in zip(got, res[:2])):
                raise Fail(f'{name}: original {got}, port {[fl(w) for w in res[:2]]}')
        self.counts[fn] = self.counts.get(fn, 0) + 1
        return a

    def area_fatal_settle(self, addr, what):
        """The original stopped at Fatal (a bridge falling on a long-range area of none): the same report the
        port's, then the port's wall and cells settled as the original left them (the port went on to close the
        cells)."""
        o, p = self.o, self.probe
        self.compare_fatals(what, first=True)
        self.set_object(addr, o.read(addr, 0x58))
        n = self.height * self.width
        buf = (U32 * (2 * n))()
        p.probe_tr_cells(buf, 2 * n)
        orig = o.read(self.cells, 8 * n)
        for k in range(n):
            w0, w1 = struct.unpack_from('<2I', orig, 8 * k)
            if (w0, w1) != (buf[2 * k], buf[2 * k + 1]):
                p.probe_tr_set_cell(k, w0, w1)
        self.counts['area Fatal'] = self.counts.get('area Fatal', 0) + 1
        self.compare_all(f'{what}: settled after Fatal')

    def falling_bridge(self, addr, what):
        """A bridge falling on a tile of no long-range area: its tile's area none for the call, then as it was."""
        k = self.tile_of(addr)
        if k < 0:
            return
        was = self.area_list[k]
        self.area_list[k] = 0xff if self.small else -1
        self.write_areas(k)
        img = bytearray(self.o.read(addr, 0x58))
        struct.pack_into('<iii', img, 0x44, 0, 0, 5)
        struct.pack_into('<i', img, 0x54, 0)
        self.set_object(addr, bytes(img))
        level = s32(self.o.r32(self.o.r32(addr + 0x14) + 0x3c))
        self.call_fn(addr, 17, what, float(level + 2))
        self.area_list[k] = was
        self.write_areas(k)

    def delete(self, addr):
        """As the base's; a wall off the walls (its address may be a new wall's later)."""
        super().delete(addr)
        self.walls = [a for a in self.walls if a != addr]

    def deletable(self, a):
        """Not on a list, no fire of its own and owner of none."""
        o = self.o
        return a not in self.listed() and not o.r32(a + 0x50) and \
            not any(o.r32(f + 0xa0) == a for f in self.fires if f in self.kind)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 4000
    start = time.time()
    rng = random.Random(7901)
    t = Bridges(rng)
    o, p = t.o, t.probe
    counts = t.counts
    try:
        lights, colliders = terrobj_world(t, rng, PACKET_KIND)
        t.lights = lights
        t.make_global_map(True)
        t.compare_all('the long-range map made')
        fire_types = t.idents[FIRE]
        for i in range(24):
            t.piece_world()
            t.new_wall(f'wall {i}', listed=0.5)
        for ident in fire_types:
            t.piece_world()
            a = t.create(ident, f'fire {ident}', unset=(0x88,))
            if a:
                t.settle(a)
                t.compare_all(f'fire {ident}: made')
        t.compare_heaps('after createObject')

        for r in range(rounds):
            if r == rounds // 2:
                t.make_global_map(False)
                t.compare_all('the long-range map of shorts made')
            t.piece_world()
            what = f'round {r}'
            live = [a for a in t.walls if a in t.kind]
            fires = [a for a in t.fires if a in t.kind]
            roll = rng.random()
            if roll < 0.03 or len(live) < 10:
                t.new_wall(f'{what}: a new wall')
                continue
            if roll < 0.08:
                # A render pass: every wall and fire, the draw list compared.
                t.reset_list()
                for a in live:
                    t.place_wall_vertex(a)
                    if rng.random() < 0.5:
                        t.reveal_wall(a)
                for a in live + fires:
                    if t.kind[a] == FIRE:
                        t.fire_contact(a)
                    t.call_fn(a, 1, f'{what}: render pass')
                counts['render passes'] = counts.get('render passes', 0) + 1
                t.compare_draw_list(f'{what}: render pass')
                continue
            if roll < 0.12:
                t.random_type(rng.choice(live), fire_types)
                continue
            if roll < 0.13:
                gone = [a for a in live if t.deletable(a)]
                if gone:
                    a = rng.choice(gone)
                    t.delete(a)
                    t.compare_all(f'{what}: wall {a:#x} deleted')
                    counts['deleted'] = counts.get('deleted', 0) + 1
                continue
            if roll < 0.135:
                standing = [a for a in live if s32(o.r32(a + 0x4c)) == 5 and o.r32(o.r32(a + 0x14) + 0x3c) < 1000]
                if standing:
                    t.falling_bridge(rng.choice(standing), f'{what}: a bridge falling on no area')
                continue
            if fires and roll < 0.3:
                # The fires: one reaching a wall (handleCollision), a block's list (handleStaticCollision), their
                # burning (update, render, finishFireNow, addTimeLeftToBurn).
                addr = rng.choice(fires)
                fn = rng.choice((12, 12, 12, 5, 5, 0, 0, 0, 1, 8, 9))
                args = ()
                if fn == 12:
                    args = (rng.choice(live),)
                elif fn == 9:
                    args = (rng.choice((2.0, 15.0, rng.uniform(-3, 8))),)
                if fn == 1:
                    # (its contact type for this round: a 2 left from a round with a mission's shapes, rendered in
                    # one without, is the original's crash)
                    t.fire_contact(addr)
                    t.reset_list()
                t.call_fn(addr, fn, what, *args)
                if fn == 1:
                    t.compare_draw_list(f'{what}: fire {addr:#x} render')
                continue
            addr = rng.choice(live)
            if rng.random() < 0.3:
                t.set_object(addr, t.random_wall(addr))
            if rng.random() < 0.3:
                t.reveal_wall(addr)
            if rng.random() < 0.3:
                t.place_wall_vertex(addr)
            if rng.random() < 0.3:
                t.stir_tile(addr)
            if rng.random() < 0.15:
                t.set_overlay(addr, rng.choice(OVERLAYS))
            fn = rng.choice(list(FUNCTIONS) + [0, 1, 1, 1, 7, 7, 7, 7, 7, 10, 10, 12, 12, 17, 17, 27, 28, 31, 31])
            args = ()
            if fn == 5:
                args = (rng.choice((0, 0, 0, 2)), rng.choice((0x1c, 0x1d, 0x1e, 0x1f, 0, 0x20)))
            elif fn == 6:
                args = (rng.randrange(-2, 50), rng.randrange(-2, 50))
            elif fn == 7:
                attacker = rng.choice(colliders)
                kind = s32(o.r32(addr + 0x4c))
                level = s32(o.r32(o.r32(addr + 0x14) + LEVEL_AT[kind])) if kind in LEVEL_AT else 10
                damage = f32(rng.choice((0.0, 1.0, 10.0, float(level), netchunks.quarter(rng.uniform(0, level + 10)))))
                args = (attacker, rng.randrange(-2, 60), damage,
                        rng.choice((-1, 0, 3)), f32(rng.uniform(-180, 180)), int(rng.random() < 0.95),
                        netchunks.chunk_flag(rng, o, damage))
            elif fn == 10:
                args = (rng.choice((15.0, 10.0, 2.0, rng.uniform(-2, 8))),)
            elif fn == 12:
                collider = rng.choice(colliders)
                img = bytearray(o.read(collider, fx.SIZES[LIGHT]))
                struct.pack_into('<i', img, 4, rng.choice((2, 3, 3, 1, 4, 5, 0x10, 0)))
                t.set_object(collider, bytes(img))
                args = (collider,)
            elif fn == 17:
                kind = s32(o.r32(addr + 0x4c))
                level = s32(o.r32(o.r32(addr + 0x14) + LEVEL_AT[kind])) if kind in LEVEL_AT else 10
                args = (rng.choice((0.0, 3.0, float(level), level - 0.25, level + 1.0, rng.uniform(-2, level + 5))),)
            elif fn == 31:
                args = (rng.uniform(-100, 760), rng.uniform(-100, 580))
            if fn in DRAWS:
                t.reset_list()
            t.call_fn(addr, fn, what, *args)
            if fn in DRAWS:
                t.compare_draw_list(f'{what}: wall {addr:#x} fn {fn}')
            if r % 200 == 199:
                t.compare_heaps(f'after {what}')
        t.compare_heaps('the end')
        # Every fire not on a list let go (the walls it burns told first, killFireObject, as its end tells them),
        # then every wall not on one that owns no fire left.
        listed = t.listed()
        for f in dict.fromkeys(f for f in t.fires if f in t.kind and f not in listed):
            for b in [b for b in t.walls if b in t.kind and o.r32(b + 0x50) == f]:
                t.call_fn(b, 8, f'the end: fire {f:#x}\'s wall')
            t.delete(f)
            t.compare_all(f'{f:#x} deleted')
            counts['deleted'] = counts.get('deleted', 0) + 1
        fires = [f for f in dict.fromkeys(t.fires) if f in t.kind]
        for a in [a for a in t.walls if a in t.kind and a not in listed]:
            if any(o.r32(f + 0xa0) == a for f in fires):
                continue
            t.delete(a)
            t.compare_all(f'{a:#x} deleted')
            counts['deleted'] = counts.get('deleted', 0) + 1
        t.compare_heaps('the end, deleted')
        if not counts.get('areas closed past 255'):
            raise Fail('no area past a byte\'s reach closed on the map of shorts')
        p.probe_to_unhook()
        p.probe_tr_unhook()
        p.probe_fx_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e} (after {counts})')
    except UcError as e:
        eip = o.uc.reg_read(UC_X86_REG_EIP)
        finish(False, f'FAIL: the original stopped at {eip:#x} ({e}), after {counts}')
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    finish(True, f'PASS: {rounds} rounds ({fns}); {t.sounds} sounds; {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
