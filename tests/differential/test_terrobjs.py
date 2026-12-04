"""Trees, terrain objects and fires (docs/fire.md), against the original x86 on test_trains.py's world
(test_effects.py's: Achilles, the smoke manager, the crater file; the mission's sensor shapes, drawExtents, the home
team).

    .venv/bin/python tests/differential/test_terrobjs.py [rounds]

createObject for every Tree (OBJECT2.PAK kind 0), TerrainObject (0xb) and Fire (5) packet, twice; each tree and
terrain object given a place (setTerrainPosition: a block and a vertex of the map, block 0 or 1 often, where a fire
looks) and put on its block's TBlk list. Compared after each: the object's block, every byte of the original's object
(its fire, owner and light by what they name; its appearance's block, a fire's arrays' blocks), its appearance's
bytes (each flame's for a fire), a fire's flames (state, time left, offset, delay), the type's extent radius,
NextIdNumber.

Then `rounds` random rounds in a world drawn at random (test_trains.py's, and the vertices' places on the screen,
the eye's haze, the collision grid's radius, the home side's seen vertices about each object, each fire's contact
type): the objects' fields drawn at random (a fire's flames too) and their functions called: a tree's and a terrain
object's update, render, isVisible, kill, init, handleEvent, getBlockAndVertexNumber, handleWeaponHit, killFireObject,
setTerrainPosition, lightOnFire, getAppearance, the type's handleCollision (a light standing as a mech, a vehicle, a
fire, artillery or anything) and handleDestruction, a tree's isRevealed, getFrame and setFrame, a terrain object's
setDamage; a fire's update, render, isVisible, kill, handleStaticCollision (the trees and terrain objects on TBlk0
and TBlk1, and lights standing as walls and tree buildings), get/setExtentRadius, finishFireNow, addTimeLeftToBurn,
isRevealed, getAppearancePtr, the type's handleCollision (a tree; a light standing as a building, with a building's
type for the call, a wall or a tree building) and handleDestruction. Render passes (the draw list: the objects, their
shadows, fires and lights, the extents' ellipses, the fires' sensor blips). Fires made on the way (a hit, lightOnFire,
a fire reaching a tree) are followed. After each: the answer, every object compared, what was put on objectList's
first list, the hooks' log (the network's chunks, the buildings' and walls' lightOnFire), the contact manager's
fields and records (contacts.py: the real one on both sides, as test_trains.py's), maxFiresList and
currentFireIndex, the random seed; the heaps every 200 rounds and at the end.

Stood in for on the original's side as in test_trains.py, and Building::lightOnFire, MiscTerrainObject::lightOnFire,
TreeBuilding::lightOnFire and MultiPlayer::addLightOnFireChunk (logged). Never asked (the original's crashes, the
port's FIX (A)s: tests/test_terrobj_bounds.cpp): a vertex off the map, a fire's slot past maxFiresList, a fire with no
appearance; a forest owner (MiscTerrainObject, not ported). A type's extent too large for the grid ends the
original's call (Fatal): the port's object and type are then settled as the original left them. Every frame takes
time (a frame of none can stop the game in an appearance's update: test_appearance_render.py's).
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

import test_effects as fx  # noqa: E402
from appearance import EYE  # noqa: E402
from contacts import Contacts  # noqa: E402
from fastfiles import s32  # noqa: E402
from objtypes import FATAL_PACKETS, GameEnded  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail, bits, f32  # noqa: E402
from test_effects import (DRAW_GRID, FRAME_LENGTH, LIGHT, NEXT_ID, OBJECT_LIST, QUEUE_ADD_LIST,  # noqa: E402
                          QUEUE_ADD_NODE, QUEUE_NODE_CTOR, RAND_SEED, I32, F, P, U32, U64, PU32, close, fl)
from test_shots import GAME_MAP  # noqa: E402
from test_trains import (BLOCKS_SIDE, CLAN_VISIBLE_BITS, CONTACTS, ELLIPSE_ELEMENT, SET_FLAG,  # noqa: E402
                         VISIBLE_BITS, Trains)

TREE, TOBJ, FIRE = 8, 9, 10
PIECES = (TREE, TOBJ)
fx.NAMES.update({TREE: 'tree', TOBJ: 'terrain object', FIRE: 'fire'})
fx.SIZES.update({TREE: 0x100, TOBJ: 0xd0, FIRE: 0xb4})
fx.APPEARANCE_AT.update({TREE: 0x88, TOBJ: 0x88})
fx.DELETING_DTOR.update({TREE: 0x0069c760, TOBJ: 0x00698570, FIRE: 0x006605f0})
PACKET_KIND = {TREE: 0, TOBJ: 0xb, FIRE: 5}
BUILDING_KIND = 1
FUNCTIONS = {
    TREE: {0: 0x0069ce00, 1: 0x0069d220, 2: 0x0069cc30, 3: 0x0069c730, 4: 0x0069c5f0, 5: 0x0069d140, 6: 0x0069c740,
           7: 0x0069d770, 8: 0x0069c600, 9: 0x0069c610, 10: 0x0069d1a0, 11: 0x0069c720, 12: 0x0069ca10,
           13: 0x0069cc20, 14: 0x0069d880, 15: 0x0069c660, 16: 0x0069c6c0},
    TOBJ: {0: 0x00698860, 1: 0x00698c40, 2: 0x006987f0, 3: 0x00698540, 4: 0x006984a0, 5: 0x00698be0, 6: 0x00698550,
           7: 0x00699110, 8: 0x006984b0, 9: 0x006984c0, 10: 0x00699080, 11: 0x00698530, 12: 0x00698770,
           13: 0x006987e0, 17: 0x00698f50},
    FIRE: {0: 0x00661120, 1: 0x006613a0, 2: 0x00660e90, 3: 0x006605b0, 5: 0x00660c50, 6: 0x006605d0, 7: 0x006605e0,
           8: 0x00660fb0, 9: 0x00661010, 10: 0x00661050, 11: 0x006605c0, 12: 0x00660ad0, 13: 0x00660c40},
}
TYPE_FUNCTIONS = (12, 13)  # called on the type (ecx), the object first
ANSWERS = {TREE: (0, 2, 3, 5, 7, 12, 13, 14), TOBJ: (0, 2, 3, 5, 7, 12, 13), FIRE: (0, 2, 3, 10, 12, 13)}
BUILDING_LIGHT, MISC_LIGHT, TREE_BUILDING_LIGHT, LIGHT_CHUNK = 0x00652500, 0x00654d30, 0x00695d20, 0x00605d90
MAX_FIRES_BURNING, CURRENT_FIRE_INDEX, MAX_FIRES_LIST, GRID_RADIUS = 0x007dd0d0, 0x007dd0d4, 0x007dd0d8, 0x007dd06c
VERTICES_BLOCK_SIDE, TOTAL_BLOCKS, SCREEN_POS_X, SCREEN_POS_Y, BLOCK_OFFSETS = \
    0x00809f0c, 0x00809f18, 0x00809f58, 0x00809f5c, 0x00809f60
MAX_FIRES = 6
# The image's pointers past BigGameObject's (probe_to_get's order): a piece's fire; a fire's owner and light.
CLASS_POINTERS = {TREE: {0xcc: 7}, TOBJ: {0xcc: 7}, FIRE: {0xa0: 7, 0xac: 8}}
# Blocks named in the image (compared as words, never set): the appearance's; a fire's arrays'.
BLOCKS = {TREE: (0x88,), TOBJ: (0x88,), FIRE: (0x84, 0x90, 0x94, 0xa4, 0xa8)}
CLASS_FLOATS = {TREE: (0xbc, 0xc0, 0xc4) + tuple(range(0xdc, 0x100, 4)), TOBJ: (0xbc, 0xc0, 0xc4), FIRE: (0x98,)}
# Left by createInstance as objectCache's block held them (the port's: 0).
UNSET = {TREE: (0x8c, 0x90) + tuple(range(0xa4, 0xc8, 4)), TOBJ: tuple(range(0xa4, 0xc8, 4)), FIRE: (0x88,)}
APPEARANCE_SIZE, DELTA_ELEMENT, LINE_ELEMENT = 0x84, 0x007806d4, 0x007806c8

U64P = ctypes.POINTER(U64)
SIGNATURES = {
    'probe_to_kind': ([P], I32), 'probe_to_get': ([P, ctypes.c_char_p, U64P], None),
    'probe_to_set': ([P, ctypes.c_char_p], None), 'probe_to_flames': ([P, PU32, I32], I32),
    'probe_to_set_flame': ([P, I32, I32, F, F], None), 'probe_to_call': ([P, I32, U64P, U64P], I32),
    'probe_to_fires': ([I32, I32], None), 'probe_to_grid': ([U32], None), 'probe_to_fire_list': ([U64P, I32], I32),
    'probe_to_something_on_fire': ([I32], I32), 'probe_to_hooks': ([], None), 'probe_to_unhook': ([], None),
    'probe_to_log': ([U64P, I32], I32), 'probe_to_list': ([PU32, I32], I32),
    'probe_to_screen_vertex': ([I32, I32, I32], None), 'probe_to_eye_haze': ([I32, I32], None),
    'probe_to_type_extent': ([P], U32), 'probe_to_set_type_extent': ([P, F], None),
    'probe_to_appearance': ([P, I32], P), 'probe_ar_image': ([P, ctypes.c_char_p], I32),
}


class TerrObjs(Trains):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o = self.o
        self.flog = []           # the original's stand-ins' log of the fires' calls
        self.pieces = []         # the trees and terrain objects
        self.fires = []          # every fire made
        self.settled_apps = set()
        self.building_type = None

        def flog(entry, value=0):
            self.flog.append(entry)
            return value
        for code, addr in ((30, BUILDING_LIGHT), (31, MISC_LIGHT), (32, TREE_BUILDING_LIGHT)):
            o.stub_function(addr, lambda o, code=code: flog((code, o.ecx, o.arg(0))), 4)
        o.stub_function(LIGHT_CHUNK, lambda o: flog((33, o.arg(0), o.arg(1))), 8)

    # The world past test_trains.py's.
    def piece_world(self):
        o, r, p = self.o, self.rng, self.probe
        mp = self.train_world()
        if struct.unpack('<f', o.read(FRAME_LENGTH, 4))[0] == 0.0:
            # (a frame of no time can stop the game in an appearance's update, " Frame Count wrong":
            # test_appearance_render.py's; here every frame takes time)
            o.write(FRAME_LENGTH, struct.pack('<f', f32(0.016)))
            p.probe_ar_world(f32(0.016), s32(o.r32(self.team + 8)), s32(o.r32(DRAW_GRID)))
        if not self.camera_there:
            # (camera 1 not found stands as the port's camera not active, and that camera is the eye: the
            # original's eye not active too, so that isVisible(eye) agrees)
            o.u32(self.orig_eye + 0xd8, 0)
        level = r.choice((0, 0, 3, 7, -4, 0x7fff))
        inc = r.choice((0, 1, 2, -1))
        o.write(self.orig_eye + 0x4c, struct.pack('<ii', level, inc))
        p.probe_to_eye_haze(level, inc)
        radius = r.choice((400, 40, 5)) if r.random() < 0.05 else 1000
        o.u32(GRID_RADIUS, radius)
        p.probe_to_grid(radius)
        return mp

    # The objects.
    def add_object(self, addr, port, what):
        kind = self.probe.probe_to_kind(port)
        if kind not in (TREE, TOBJ, FIRE):
            return super().add_object(addr, port, what)
        self.pair(addr, port)
        self.kind[addr] = kind
        if kind == FIRE:
            self.fires.append(addr)
            light = self.o.r32(addr + 0xac)
            _, ptrs = self.port_image(addr)
            if bool(light) != bool(ptrs[8]):
                raise Fail(f'{what}: its light: original {light:#x}, port {ptrs[8]:#x}')
            if light:
                fx.Effects.add_object(self, light, ptrs[8], f'{what}: its light')
                self.light_of[addr], self.lit_by[light] = light, addr
        self.settle_appearances(addr)
        return kind

    def port_image(self, addr):
        if self.kind[addr] not in (TREE, TOBJ, FIRE):
            return super().port_image(addr)
        img, ptrs = ctypes.create_string_buffer(0x100), (U64 * 12)()
        self.probe.probe_to_get(self.o2p[addr], img, ptrs)
        return img.raw, list(ptrs)

    def flames(self, addr):
        """A fire's flames on the original's side: (appearance, state, time left, x, y, z, delay) each."""
        o = self.o
        n = s32(o.r32(o.r32(addr + 0x14) + 0x50))
        apps, states, left, offsets, delays = (o.r32(addr + off) for off in (0x84, 0x90, 0x94, 0xa4, 0xa8))
        if not (apps and states and left and offsets and delays):
            return []
        return [(o.r32(apps + 4 * i), o.r32(states + 4 * i), o.r32(left + 4 * i), o.r32(offsets + 12 * i),
                 o.r32(offsets + 12 * i + 4), o.r32(offsets + 12 * i + 8), o.r32(delays + 4 * i)) for i in range(n)]

    def appearances_of(self, addr):
        """The object's appearances: (original's block, port's) each."""
        o, p = self.o, self.probe
        if self.kind[addr] in PIECES:
            return [(o.r32(addr + 0x88), p.probe_to_appearance(self.o2p[addr], 0) or 0)]
        return [(f[0], p.probe_to_appearance(self.o2p[addr], i) or 0) for i, f in enumerate(self.flames(addr))]

    def settle_appearances(self, addr):
        """A new appearance's framesAdvanced and damageSet (+0x50, +0x6c): what its heap block held, till update and
        setDamageLvl write them; the port's 0, as set."""
        for block, _ in self.appearances_of(addr):
            if block and block not in self.settled_apps:
                self.o.write(block + 0x50, bytes(4))
                self.o.write(block + 0x6c, bytes(4))
                self.settled_apps.add(block)

    def compare_appearance(self, addr, block, port, what):
        o = self.o
        if bool(block) != bool(port):
            raise Fail(f'{what}: original {block:#x}, port {port:#x}')
        if not block:
            return
        orig = bytearray(o.read(block, APPEARANCE_SIZE))
        img = ctypes.create_string_buffer(0x200)
        self.probe.probe_ar_image(port, img)
        got = bytearray(img.raw[:APPEARANCE_SIZE])
        owner = struct.unpack_from('<I', orig, 0x10)[0]
        if owner != addr:
            raise Fail(f'{what}: its object: {owner:#x}, not {addr:#x}')
        orig[0:4], orig[0x10:0x14] = bytes(4), bytes(4)
        orig[0x65:0x68] = bytes(3)
        table = struct.unpack_from('<I', orig, 0x68)[0]
        orig[0x68:0x6c] = struct.pack('<I', int(table != 0))
        if orig != got:
            k = next(i for i in range(APPEARANCE_SIZE) if orig[i] != got[i]) & ~3
            raise Fail(f'{what}: +{k:#x}: original {orig[k:k + 4].hex()}, port {got[k:k + 4].hex()} (original '
                       f'{orig.hex()}, port {got.hex()})')

    def compare_object(self, addr, what, unset=()):
        kind = self.kind[addr]
        if kind not in (TREE, TOBJ, FIRE):
            return super().compare_object(addr, what, unset)
        o, p = self.o, self.probe
        for i, (block, port) in enumerate(self.appearances_of(addr)):  # (first: they decide what the object's are)
            self.compare_appearance(addr, block, port, f'{what}: appearance {i}')
        size = fx.SIZES[kind]
        orig = o.read(addr, size)
        img, ptrs = self.port_image(addr)
        pointers = {**fx.POINTERS, **CLASS_POINTERS[kind]}
        floats = fx.FLOATS + CLASS_FLOATS[kind]
        for off in range(4, size, 4):
            if off in unset:
                continue
            a = struct.unpack_from('<I', orig, off)[0]
            if off in pointers:
                k = pointers[off]
                c = ptrs[k]
                if k == 0:
                    c = p.probe_ot_block(c) if c else 0
                else:
                    c = self.to_orig(c, f'{what}: +{off:#x}')
                if a != c:
                    raise Fail(f'{what}: +{off:#x} (a pointer): original {a:#x}, port {c:#x}')
                continue
            c = struct.unpack_from('<I', img, off)[0]
            if off in floats:
                if not close(fl(a), fl(c)):
                    raise Fail(f'{what}: +{off:#x}: original {fl(a)!r}, port {fl(c)!r}')
                continue
            for b in range(4):
                if off + b not in fx.PADDING and orig[off + b] != img[off + b]:
                    raise Fail(f'{what}: +{off + b:#x}: original {orig[off:off + 4].hex()}, port '
                               f'{img[off:off + 4].hex()}')
        typ = o.r32(addr + 0x14)
        if typ:
            a, c = o.r32(typ + 0x20), p.probe_to_type_extent(self.o2p[addr])
            if not close(fl(a), fl(c)):
                raise Fail(f'{what}: the type\'s extent radius: original {fl(a)!r}, port {fl(c)!r}')
        if kind == FIRE:
            orig_flames = self.flames(addr)
            buf = (U32 * (7 * 64))()
            n = p.probe_to_flames(self.o2p[addr], buf, 7 * 64)
            self.check(f'{what}: its flames', len(orig_flames), n)
            for i, f in enumerate(orig_flames):
                g = list(buf)[7 * i:7 * i + 7]
                if f[0] != g[0] or f[1] != g[1] or not all(close(fl(x), fl(y)) for x, y in zip(f[2:], g[2:])):
                    raise Fail(f'{what}: flame {i} (appearance, state, time left, offset, delay): original '
                               f'{[hex(f[0]), s32(f[1])] + [fl(x) for x in f[2:]]}, port '
                               f'{[hex(g[0]), s32(g[1])] + [fl(x) for x in g[2:]]}')
            light = o.r32(addr + 0xac)
            if light and light in self.kind:
                self.compare_object(light, f'{what}: its light')

    def set_object(self, addr, image):
        kind = self.kind[addr]
        if kind not in (TREE, TOBJ, FIRE):
            return super().set_object(addr, image)
        size = fx.SIZES[kind]
        orig = bytearray(self.o.read(addr, size))
        keep = {**fx.POINTERS, **CLASS_POINTERS[kind]}.keys() | set(BLOCKS[kind])
        for off in range(4, size, 4):
            if off not in keep:
                orig[off:off + 4] = image[off:off + 4]
        self.o.write(addr, orig)
        self.probe.probe_to_set(self.o2p[addr], bytes(orig) + bytes(0x100 - size))

    def settle(self, addr):
        """createInstance's fields left as objectCache held them: the port's."""
        orig = bytearray(self.o.read(addr, fx.SIZES[self.kind[addr]]))
        img = self.port_image(addr)[0]
        for off in UNSET[self.kind[addr]]:
            orig[off:off + 4] = img[off:off + 4]
        self.o.write(addr, bytes(orig))

    def random_place(self):
        """A block (0 or 1 often: a fire's handleStaticCollision looks there) and a vertex in it."""
        r = self.rng
        block = r.choice((0, 1)) if r.random() < 0.5 else r.randrange(0, self.total_blocks)
        return block, r.randrange(0, self.vbs * self.vbs)

    def random_piece(self, addr):
        """A tree's or terrain object's fields at random, as play leaves them."""
        r, o = self.rng, self.o
        kind = self.kind[addr]
        img = bytearray(o.read(addr, fx.SIZES[kind]))
        struct.pack_into('<i', img, 0x24, r.choice((0, 1, 1)))  # field24
        struct.pack_into('<i', img, 0x28, r.choice((0, 0, 1)))  # selected
        struct.pack_into('<i', img, 0x30, r.choice((0, 0, 1, 2)))  # status
        if r.random() < 0.3:
            struct.pack_into('<f', img, 0x48, f32(r.choice((0.0, 1.0, r.uniform(0, 30)))))  # damage
        struct.pack_into('<2f', img, 0x54, f32(r.uniform(-50, 700)), f32(r.uniform(-50, 500)))  # screenPos
        struct.pack_into('<i', img, 0x60, r.choice((self.turn, self.turn - 1, 0)))  # windowsVisible
        struct.pack_into('<i', img, 0x84, r.choice((0, 0, 0, 0, 1)))  # justCreated
        if r.random() < 0.2:
            struct.pack_into('<ii', img, 0x8c, r.randrange(-40, 40), r.randrange(-40, 40))  # pixel offset
        if r.random() < 0.2:
            block, vertex = self.random_place()
            struct.pack_into('<ii', img, 0x94, vertex, block)
        struct.pack_into('<i', img, 0xc8, r.choice((0, 0, 1)))  # onFire
        if kind == TREE:
            struct.pack_into('<iii', img, 0xd0, r.choice((0, 0, 1)), r.choice((0, 0, 1)), r.choice((0, 1)))
        return bytes(img)

    def random_fire(self, addr):
        """A fire's fields and flames at random."""
        r, o, p = self.rng, self.o, self.probe
        img = bytearray(o.read(addr, fx.SIZES[FIRE]))
        struct.pack_into('<i', img, 0x24, r.choice((0, 0, 1)))  # field24
        if r.random() < 0.3:
            struct.pack_into('<f', img, 0x38, f32(r.choice((20.0, 40.0, 60.0, 35.0, 50.0))))  # tonnage
        struct.pack_into('<2f', img, 0x54, f32(r.uniform(-50, 700)), f32(r.uniform(-50, 500)))  # screenPos
        struct.pack_into('<i', img, 0x60, r.choice((self.turn, self.turn - 1, 0)))
        struct.pack_into('<if', img, 0x78, r.randrange(0, 12), f32(r.choice((0.0, r.uniform(0, 0.1)))))
        struct.pack_into('<i', img, 0x8c, r.choice((0, 0, 0, 1)))  # justCreated
        if r.random() < 0.3:
            struct.pack_into('<f', img, 0x98, f32(r.choice((0.0, r.uniform(0, 80)))))  # extent
        struct.pack_into('<i', img, 0x9c, r.choice((0, 0, 0, 1)))  # done
        struct.pack_into('<i', img, 0xb0, r.choice((self.turn, self.turn - 1, 0)))  # lastSeen
        self.set_object(addr, bytes(img))
        states, left, delays = (o.r32(addr + off) for off in (0x90, 0x94, 0xa8))
        for i in range(len(self.flames(addr))):
            if r.random() < 0.5:
                continue
            s = r.choice((0, 1, 2, 3, 5, 999))
            t = f32(r.choice((0.0, 5.0, r.uniform(-1, 6))))
            d = f32(r.choice((0.0, 0.0, r.uniform(-0.5, 1.5))))
            o.u32(states + 4 * i, s)
            o.write(left + 4 * i, struct.pack('<f', t))
            o.write(delays + 4 * i, struct.pack('<f', d))
            p.probe_to_set_flame(self.o2p[addr], i, s, t, d)

    def new_piece(self, kind, what, ident=None):
        """A tree or terrain object made, settled, placed (setTerrainPosition) and on its block's list."""
        r, p = self.rng, self.probe
        ident = ident if ident is not None else r.choice(self.idents[kind])
        a = self.create(ident, what, unset=UNSET[kind])
        if not a:
            return 0
        self.compare_log(what)
        self.settle(a)
        self.compare_object(a, f'{what}: settled')
        self.pieces.append(a)
        block, vertex = self.random_place()
        self.call_fn(a, 9, f'{what}: placed', r.randrange(-30, 30), r.randrange(-30, 30), vertex, block)
        if r.random() < 0.7:
            self.call_fn(a, 0, f'{what}: its first update')
        node, pn = self.block_lists[block]
        self.call(QUEUE_ADD_NODE, ecx=node, args=(a,))
        p.probe_art_list_add(pn, self.o2p[a])
        self.on_block_lists.add(a)
        self.counts[f'{fx.NAMES[kind]}s made'] = self.counts.get(f'{fx.NAMES[kind]}s made', 0) + 1
        return a

    # The world's parts.
    def reveal_about(self, addr):
        """The home side's (and the Clans') seen vertices about a piece's, some."""
        o, r, p = self.o, self.rng, self.probe
        img = o.read(addr, 0xa0)
        vertex, block = struct.unpack_from('<ii', img, 0x94)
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

    def place_vertex(self, addr):
        """The piece's vertex drawn somewhere on (or off) the screen, or not drawn (0x11111111)."""
        o, r = self.o, self.rng
        vertex, block = struct.unpack('<ii', o.read(addr + 0x94, 8))
        block = min(max(block, 0), self.total_blocks - 1)
        vertex = min(max(vertex, 0), self.vbs * self.vbs - 1)
        i = s32(o.r32(o.r32(BLOCK_OFFSETS) + 4 * block)) + vertex
        if r.random() < 0.15:
            x = y = 0x11111111
        else:
            x, y = r.randrange(-100, 760), r.randrange(-100, 580)
        o.u32(o.r32(SCREEN_POS_X) + 4 * i, x & 0xffffffff)
        o.u32(o.r32(SCREEN_POS_Y) + 4 * i, y & 0xffffffff)
        self.probe.probe_to_screen_vertex(i, x, y)

    def fire_contact(self, addr):
        o, p = self.o, self.probe
        contact = o.r32(addr + 0x44)
        if contact:
            ct = self.rng.choice((0, 1, 2, 2)) if self.has_scenario else self.rng.choice((0, 1))
            o.write(contact + 8 + self.number, bytes([ct]))
            p.probe_tr_set_contact(self.o2p[contact], self.number, ct)

    def follow_fires(self, what):
        """Fires made on the way: the pieces' (their +0xcc) paired."""
        o = self.o
        for a in self.pieces:
            f = o.r32(a + 0xcc)
            if f and f not in self.kind:
                c = self.port_image(a)[1][7]
                if not c:
                    raise Fail(f'{what}: piece {a:#x}\'s fire: original {f:#x}, port none')
                self.add_object(f, c, f'{what}: piece {a:#x}\'s fire')
                self.counts['fires made on the way'] = self.counts.get('fires made on the way', 0) + 1

    # The logs and lists.
    def compare_flog(self, what):
        out = (U64 * 4096)()
        n = self.probe.probe_to_log(out, 4096)
        words, port, k = list(out)[:n], [], 0
        while k < n:
            m = words[k]
            e = words[k + 1:k + 1 + m]
            port.append((e[0], self.p2o.get(e[1], 0xbad)) + tuple(e[2:]))
            k += 1 + m
        orig, self.flog = self.flog, []
        for x in orig:
            self.counts[f'log {x[0]}'] = self.counts.get(f'log {x[0]}', 0) + 1
        self.check(f'{what}: the fires\' hooks\' log', [tuple(hex(v) for v in x) for x in orig],
                   [tuple(hex(v) for v in x) for x in port])

    def compare_fire_list(self, what):
        o = self.o
        out = (U64 * (2 + MAX_FIRES))()
        n = self.probe.probe_to_fire_list(out, 2 + MAX_FIRES)
        lst = o.r32(MAX_FIRES_LIST)
        orig = [s32(o.r32(CURRENT_FIRE_INDEX)), lst] + ([o.r32(lst + 4 * k) for k in range(MAX_FIRES)] if lst else [])
        got = [s32(out[0]), out[1]] + [self.p2o.get(out[2 + k], 0xbad) for k in range(n - 2)]
        self.check(f'{what}: currentFireIndex, maxFiresList and its slots', [hex(v) for v in orig],
                   [hex(v) for v in got])

    def compare_all(self, what, objects=None):
        self.compare_fatals(what)
        self.follow_fires(what)  # (before the log: a fire's contact names it)
        self.compare_log(what)
        self.compare_flog(what)
        self.follow_list(what)
        for a in (objects if objects is not None else list(self.kind)):
            if a in self.kind and self.kind[a] in (TREE, TOBJ, FIRE):
                self.compare_object(a, f'{what}: {fx.NAMES[self.kind[a]]} {a:#x}')
        self.compare_fire_list(what)
        self.check(f'{what}: NextIdNumber', self.o.r32(NEXT_ID), self.probe.probe_art_next_id())
        self.check(f'{what}: the random seed', self.o.r32(RAND_SEED), self.probe.probe_fx_seed())

    def compare_draw_list(self, what):
        """The draw list (test_trains.py's): the extents' ellipses (kind 7), VFX elements (4: the objects, the
        shadows, the sensor blips) and delta elements (3: an appearance's frames drawn over its first)."""
        o = self.o
        room = 8 + 3 * fx.MAX_GROUPS + 18 * 4096
        out = (U32 * room)()
        n = self.probe.probe_to_list(out, room)
        port, k = list(out)[:n], 1
        self.check(f'{what}: the draw list\'s groups', len(self.groups), port[0])
        elements = []
        for depth, sortable, made in self.groups:
            got = port[k:k + 3]
            self.check(f'{what}: a group (depth, sortable, count)', [depth & 0xffffffff, sortable, len(made)],
                       [int(fl(got[0])) & 0xffffffff, got[1], got[2]])
            k += 3
            elements += made
        self.check(f'{what}: the elements', len(elements), port[k])
        k += 1
        for i, e in enumerate(elements):
            vt = o.r32(e)
            if vt == ELLIPSE_ELEMENT and port[k] == 7:
                orig = struct.unpack('<f2f2fi', o.read(e + 4, 4) + o.read(e + 0xc, 0x14))
                got = [fl(port[k + 1]), fl(port[k + 2]), fl(port[k + 3]), fl(port[k + 4]), fl(port[k + 5]),
                       s32(port[k + 6])]
                if not all(close(a, c) for a, c in zip(orig[:5], got[:5])) or orig[5] != got[5]:
                    raise Fail(f'{what}: element {i} (an ellipse): original {orig}, port {got}')
                k += 7
                self.counts['ellipses'] = self.counts.get('ellipses', 0) + 1
                continue
            kind = {fx.VFX_ELEMENT: 4, DELTA_ELEMENT: 3, LINE_ELEMENT: 0}.get(vt)
            if kind is None or port[k] != kind:
                raise Fail(f'{what}: element {i}: original\'s vtable {vt:#x}, port\'s kind {port[k]}')
            words = {4: 14, 3: 10, 0: 9}[kind]
            if kind == 0:
                orig = list(struct.unpack('<9I', o.read(e + 4, 36)))
                orig[8] = 0  # (its table: none)
                got = port[k + 3:k + 12]
                k += 12
                if orig != got:
                    raise Fail(f'{what}: element {i} (a line): original {[hex(w) for w in orig]}, port '
                               f'{[hex(w) for w in got]}')
                self.counts['elements 0'] = self.counts.get('elements 0', 0) + 1
                continue
            place = port[k + 1:k + 3]
            orig = list(struct.unpack(f'<{words}I', o.read(e + 4, 4 * words)))
            got = port[k + 3:k + 3 + words]
            k += 3 + words
            if 0x10 <= place[0] < 0x15:
                if orig[2] != self.shape_at[place[0] - 0x10]:
                    raise Fail(f'{what}: element {i}: original\'s shape {orig[2]:#x}, port\'s sensor shape '
                               f'{place[0] - 0x10}')
                self.counts['sensor blips'] = self.counts.get('sensor blips', 0) + 1
            elif place[0] == 0xff or orig[2] != place[1]:
                raise Fail(f'{what}: element {i}: its shape: original {orig[2]:#x}, port heap {place[0]} '
                           f'{place[1]:#x}')
            elif place[0] == 4:
                self.counts['shadows'] = self.counts.get('shadows', 0) + 1
            orig[2] = 0
            t = orig[7]
            orig[7] = t - self.fade_at + 1 if self.fade_at <= t < self.fade_at + fx.FADE_TABLES * 0x100 else \
                0xffffffff if t else 0
            if kind == 4:
                name = struct.pack('<2I', *got[10:12])
                cut = lambda b: b[:b.index(0) + 1].ljust(8, b'\0') if 0 in b else b
                if name.startswith((b'actor1\0', b'actor2\0', b'gvactor\0')):
                    for w in (orig, got):
                        b = struct.pack('<4I', *w[10:14])
                        w[10:14] = list(struct.unpack('<4I', cut(b[:8]) + bytes(8)))
                else:
                    orig[10:14] = got[10:14] = [0, 0, 0, 0]
            if orig != got:
                raise Fail(f'{what}: element {i} (kind {kind}): original {[hex(w) for w in orig]}, port '
                           f'{[hex(w) for w in got]}')
            self.counts[f'elements {kind}'] = self.counts.get(f'elements {kind}', 0) + 1
        return len(elements)

    def heap_memory(self, what, oh, ph, masks=()):
        if oh == self.sys_orig:
            # The fires' appearances' arrays and maxFiresList: the original's 4-byte pointers, the port's beside them.
            blocks = [self.o.r32(f + 0x84) for f in self.fires if f in self.kind and self.o.r32(f + 0x84)]
            if self.o.r32(MAX_FIRES_LIST):
                blocks.append(self.o.r32(MAX_FIRES_LIST))
            masks = list(masks) + self.taken(self.sys_orig, blocks)
        super().heap_memory(what, oh, ph, masks)

    def compare_heaps(self, what):
        flames = [f[0] for a in self.fires if a in self.kind for f in self.flames(a) if f[0]]
        self.left_appearances += flames
        try:
            super().compare_heaps(what)
        finally:
            del self.left_appearances[len(self.left_appearances) - len(flames):]

    # Calls on both sides.
    def call_fn(self, addr, fn, what, *args):
        """fn on both sides with `args` (ints; floats as floats), compared after: the answer (where it has one) and
        every object. Returns the original's answer."""
        o, p = self.o, self.probe
        kind = self.kind[addr]
        words, orig_args, out = [0] * 11, (), None
        if fn in (2,) and kind in PIECES:
            orig_args = (o.r32(EYE),)
        elif fn == 2:
            words[0], orig_args = args[0], (args[0],)
        elif fn == 5 and kind in PIECES:
            ev = o.alloc(0x48)
            o.write(ev, struct.pack('<iiii', args[0], 0, 0, args[1]) + bytes(0x38))
            words[:2], orig_args = [args[0] & 0xffffffff, args[1] & 0xffffffff], (ev,)
        elif fn == 6 and kind in PIECES:
            out = o.alloc(8)
            o.write(out, struct.pack('<ii', args[0], args[1]))
            words[:2], orig_args = [args[0] & 0xffffffff, args[1] & 0xffffffff], (out, out + 4)
        elif fn == 7 and kind in PIECES:
            attacker, master, damage, where, angle, given, chunk = args
            block = 0
            if given:
                block = o.alloc(0x14)
                o.write(block, struct.pack('<IIfIf', attacker, master & 0xffffffff, damage, where & 0xffffffff, angle))
            words[:7] = [self.o2p[attacker], master & 0xffffffff, bits(damage), where & 0xffffffff, bits(angle),
                         given, chunk]
            orig_args = (block, chunk)
        elif fn == 9 and kind in PIECES:
            v = [f32(x) for x in args]
            at = o.alloc(0x10)
            o.write(at, struct.pack('<4f', *v))
            words[:4], orig_args = [bits(x) for x in v], (at, at + 8)
        elif fn in (10,) and kind in PIECES or fn in (7, 9) and kind == FIRE:
            words[0], orig_args = bits(f32(args[0])), (bits(f32(args[0])),)
        elif fn == 12:
            words[0], orig_args = self.o2p[args[0]], (addr, args[0])
        elif fn == 13:
            orig_args = (addr, 0)
        elif fn == 15:
            out = o.alloc(0x24)
            orig_args = (out,)
        elif fn == 16:
            v = [f32(x) for x in args]
            at = o.alloc(0x24)
            o.write(at, struct.pack('<9f', *v))
            words[:9], orig_args = [bits(x) for x in v], (at,)
        elif fn == 17:
            words[0], orig_args = args[0] & 0xffffffff, (args[0] & 0xffffffff,)
        res = (U64 * 9)()
        fatal = False
        try:
            if fn in TYPE_FUNCTIONS:
                a = self.call(FUNCTIONS[kind][fn], ecx=o.r32(addr + 0x14), args=orig_args)
            else:
                a = self.call(FUNCTIONS[kind][fn], ecx=addr, args=orig_args)
                if fn == 6 and kind == FIRE:
                    a = bits(float(o.st0()))
        except GameEnded:
            fatal, a = True, None
        p.probe_to_call(self.o2p[addr], fn, (U64 * 11)(*words), res)
        name = f'{what}: {fx.NAMES[kind]} {addr:#x} fn {fn}'
        if fatal:
            self.fatal_settle(addr, name)
            return None
        self.compare_all(name)  # (first: what differs there tells why an answer does)
        if fn in ANSWERS[kind]:
            self.check(f'{name}: the answer', s32(a), s32(res[0]))
        elif fn == 6 and kind == FIRE:
            if not close(fl(a), fl(res[0])):
                raise Fail(f'{name}: original {fl(a)!r}, port {fl(res[0])!r}')
        elif fn == 11:
            self.check(f'{name}: the appearance', hex(a), hex(res[0]))
        elif fn == 6:
            self.check(f'{name}: block and vertex', list(struct.unpack('<ii', o.read(out, 8))),
                       [s32(res[0]), s32(res[1])])
        elif fn == 15:
            got = struct.unpack('<9f', o.read(out, 0x24))
            if not all(close(x, fl(y)) for x, y in zip(got, res)):
                raise Fail(f'{name}: original {got}, port {[fl(w) for w in res[:9]]}')
        self.counts[(kind, fn)] = self.counts.get((kind, fn), 0) + 1
        return a

    def fatal_settle(self, addr, what):
        """The original's call ended at Fatal (an extent too large for the grid): the same report the port's, then
        the port's object and type settled as the original left them (the port went on)."""
        o, p = self.o, self.probe
        self.compare_fatals(what, first=True)
        self.set_object(addr, o.read(addr, fx.SIZES[self.kind[addr]]))
        typ = o.r32(addr + 0x14)
        p.probe_to_set_type_extent(self.o2p[addr], fl(o.r32(typ + 0x20)))
        self.counts['extent Fatal'] = self.counts.get('extent Fatal', 0) + 1
        self.compare_all(f'{what}: settled after Fatal')

    def as_building(self, collider, on):
        """A light standing as a building for FireType::handleCollision: its class 0x10 and a building's type (the
        call reads its TimeToBurnDamage); then put back."""
        o, p = self.o, self.probe
        if on:
            self.saved = (o.read(collider, 0x18), self.port_image(collider)[1][0])
            img = bytearray(o.read(collider, fx.SIZES[LIGHT]))
            struct.pack_into('<i', img, 4, 0x10)
            self.set_object(collider, bytes(img))
            o.u32(collider + 0x14, self.building_type[0])
            p.probe_art_set_type(self.o2p[collider], self.building_type[1])
        else:
            head, port_type = self.saved
            img = bytearray(o.read(collider, fx.SIZES[LIGHT]))
            img[4:8] = head[4:8]
            self.set_object(collider, bytes(img))
            o.u32(collider + 0x14, struct.unpack_from('<I', head, 0x14)[0])
            p.probe_art_set_type(self.o2p[collider], port_type)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 500
    start = time.time()
    rng = random.Random(7801)
    t = TerrObjs(rng)
    o, p = t.o, t.probe
    counts = t.counts
    try:
        kinds = t.start()
        t.contacts = Contacts(t, CONTACTS, owner_of=lambda a: t.o2p.get(a))
        for i in range(CONTACTS):
            t.pair(*t.contacts.record(i))
        p.probe_tr_hooks()
        p.probe_to_hooks()
        t.idents = {k: sorted(i for i in kinds if kinds[i] == PACKET_KIND[k] and i not in FATAL_PACKETS)
                    for k in (TREE, TOBJ, FIRE)}
        lights = sorted(i for i in kinds if kinds[i] == fx.PACKET_KIND[LIGHT] and i not in FATAL_PACKETS)
        buildings = sorted(i for i in kinds if kinds[i] == BUILDING_KIND and i not in FATAL_PACKETS)
        for k in (TREE, TOBJ, FIRE):
            if not t.idents[k]:
                raise Fail(f'no {fx.NAMES[k]} packets')
        size = (I32 * 2)()
        p.probe_tr_map_size(size)
        t.height, t.width = size[0], size[1]
        t.cells = o.r32(o.r32(GAME_MAP))
        t.vbs, t.bms = s32(o.r32(VERTICES_BLOCK_SIDE)), s32(o.r32(BLOCKS_SIDE))
        t.total_blocks = s32(o.r32(TOTAL_BLOCKS))
        if t.vbs * t.bms > min(t.height, t.width) or t.total_blocks != t.bms * t.bms:
            raise Fail(f'the map ({t.height} by {t.width}) is smaller than its vertices ({t.bms} blocks of {t.vbs}): '
                       f'a vertex could be off it (test bug)')
        out = (U64 * 2)()
        p.probe_art_first_list(out)
        t.list_end = (o.r32(o.r32(o.r32(OBJECT_LIST)) + 0x10), out[1])
        # The fires' globals: MaxFiresBurning, no list yet, the index at its start.
        o.u32(MAX_FIRES_BURNING, MAX_FIRES)
        o.u32(CURRENT_FIRE_INDEX, 0)
        o.u32(MAX_FIRES_LIST, 0)
        o.u32(GRID_RADIUS, 1000)
        p.probe_to_fires(MAX_FIRES, 0)
        p.probe_to_grid(1000)
        t.train_world()
        # A building's type (for a light standing as a building in FireType::handleCollision).
        if buildings:
            got = t.ot_load(buildings[0], 1)
            if not got:
                raise Fail(f'the building type {buildings[0]} did not load')
            t.building_type = got
        # A TBlk list for every terrain block (handleStaticCollision's), TBlk0 and TBlk1 with lights standing as
        # walls (0x18) and tree buildings (0x1b) too.
        t.block_lists = {}
        for block in range(t.total_blocks):
            name = f'TBlk{block}'
            node = o.alloc(0x18)
            t.call(QUEUE_NODE_CTOR, ecx=node, args=(t.cstr(name),))
            t.call(QUEUE_ADD_LIST, ecx=o.r32(OBJECT_LIST), args=(node,))
            pn = p.probe_art_block_list(name.encode())
            t.block_lists[block] = (node, pn)
            if block < 2:
                for _ in range(rng.choice((1, 2))):
                    a = t.create(rng.choice(lights), f'{name}\'s light')
                    if a:
                        img = bytearray(o.read(a, fx.SIZES[LIGHT]))
                        struct.pack_into('<i', img, 4, rng.choice((0x18, 0x1b, 0)))
                        t.set_object(a, bytes(img))
                        t.call(QUEUE_ADD_NODE, ecx=node, args=(a,))
                        p.probe_art_list_add(pn, t.o2p[a])
                        t.on_block_lists.add(a)
            t.compare_fatals(f'block list {name}')
        t.compare_log('the block lists')
        # Colliders for handleCollision: lights standing as anything.
        colliders = []
        while len(colliders) < 6:
            a = t.create(rng.choice(lights), 'a collider')
            if a:
                colliders.append(a)
        t.compare_log('the colliders')

        # Every packet twice.
        for k in (TREE, TOBJ):
            for ident in t.idents[k] * 2:
                t.piece_world()
                t.new_piece(k, f'{fx.NAMES[k]} {ident}', ident)
        for ident in t.idents[FIRE] * 2:
            t.piece_world()
            a = t.create(ident, f'fire {ident}', unset=UNSET[FIRE])
            if a:
                t.settle(a)
                t.compare_all(f'fire {ident}: made')
        t.compare_heaps('after createObject')

        for r in range(rounds):
            t.piece_world()
            what = f'round {r}'
            live = [a for a in t.pieces if a in t.kind]
            fires = [a for a in t.fires if a in t.kind]
            roll = rng.random()
            if roll < 0.03 or len(live) < 10:
                k = rng.choice(PIECES)
                t.new_piece(k, f'{what}: a new {fx.NAMES[k]}')
                continue
            if roll < 0.08:
                # A render pass: every piece and fire, the draw list compared.
                t.reset_list()
                for a in live:
                    t.place_vertex(a)
                    if rng.random() < 0.5:
                        t.reveal_about(a)
                for a in live + fires:
                    if t.kind[a] == FIRE:
                        t.fire_contact(a)
                    t.call_fn(a, 1, f'{what}: render pass')
                counts['render passes'] = counts.get('render passes', 0) + 1
                t.compare_draw_list(f'{what}: render pass')
                continue
            if fires and roll < 0.4:
                addr = rng.choice(fires)
                if rng.random() < 0.3:
                    t.random_fire(addr)
                if rng.random() < 0.3:
                    t.fire_contact(addr)
                fn = rng.choice(list(FUNCTIONS[FIRE]) + [0, 0, 0, 0, 1, 1, 1, 5, 5, 9, 9, 12, 12, 12])
                args = ()
                if fn == 2:
                    args = (rng.randrange(0, max(len(t.flames(addr)), 1)),)
                elif fn == 7:
                    args = (rng.choice((0.0, rng.uniform(0, 80))),)
                elif fn == 9:
                    args = (rng.choice((2.0, 15.0, 10.0, rng.uniform(-3, 8))),)
                elif fn == 12:
                    roll = rng.random()
                    if roll < 0.4:
                        args = (rng.choice(live),)  # a tree or terrain object reached
                    else:
                        collider = rng.choice(colliders)
                        args = (collider,)
                if fn == 1:
                    t.reset_list()
                if fn == 12 and t.kind[args[0]] == LIGHT:
                    cls = rng.choice((0x10, 0x18, 0x1b, 0, 2, 0x16)) if t.building_type else \
                        rng.choice((0x18, 0x1b, 0, 2, 0x16))
                    if cls == 0x10:
                        t.as_building(args[0], True)
                    else:
                        img = bytearray(o.read(args[0], fx.SIZES[LIGHT]))
                        struct.pack_into('<i', img, 4, cls)
                        struct.pack_into('<i', img, 0x30, rng.choice((0, 0, 0, 2)))  # status: destroyed or not
                        t.set_object(args[0], bytes(img))
                    t.call_fn(addr, fn, what, *args)
                    if cls == 0x10:
                        t.as_building(args[0], False)
                    continue
                t.call_fn(addr, fn, what, *args)
                if fn == 1:
                    t.compare_draw_list(f'{what}: fire {addr:#x} render')
                continue
            addr = rng.choice(live)
            kind = t.kind[addr]
            if rng.random() < 0.3:
                t.set_object(addr, t.random_piece(addr))
            if rng.random() < 0.3:
                t.reveal_about(addr)
            if rng.random() < 0.3:
                t.place_vertex(addr)
            if rng.random() < 0.05:
                # The type's extent: none (-1) for a terrain object's next update to measure, or as it was.
                typ = o.r32(addr + 0x14)
                v = f32(rng.choice((-1.0, 0.0, rng.uniform(0, 60))))
                o.write(typ + 0x20, struct.pack('<f', v))
                p.probe_to_set_type_extent(t.o2p[addr], v)
            fn = rng.choice(list(FUNCTIONS[kind]) + [0, 0, 1, 1, 1, 2, 7, 7, 7, 10, 10, 12, 12, 12])
            args = ()
            if fn == 5:
                args = (rng.choice((0, 0, 0, 2)), rng.choice((0x1c, 0x1d, 0x1e, 0x1f, 0, 0x20)))
            elif fn == 6:
                args = (rng.randrange(-2, 50), rng.randrange(-2, 50))
            elif fn == 7:
                attacker = rng.choice(colliders)
                args = (attacker, rng.randrange(-2, 60), f32(rng.choice((0.0, 1.0, rng.uniform(0, 40)))),
                        rng.choice((-1, 0, 3)), f32(rng.uniform(-180, 180)), int(rng.random() < 0.95),
                        rng.choice((0, 1)))
            elif fn == 9:
                block, vertex = t.random_place()
                args = (rng.uniform(-40, 40), rng.uniform(-40, 40), vertex + rng.choice((0.0, 0.4, 0.6)), block)
            elif fn == 10:
                args = (rng.choice((15.0, 10.0, 2.0, rng.uniform(-2, 8))),)
            elif fn == 12:
                collider = rng.choice(colliders)
                img = bytearray(o.read(collider, fx.SIZES[LIGHT]))
                struct.pack_into('<i', img, 4, rng.choice((2, 3, 4, 5, 6, 7, 8, 0x10, 0x15, 0)))
                x, y, z = struct.unpack('<3f', o.read(addr + 0x18, 12))
                struct.pack_into('<3f', img, 0x18, f32(x + rng.uniform(-60, 60)), f32(y + rng.uniform(-60, 60)), z)
                t.set_object(collider, bytes(img))
                args = (collider,)
            elif fn == 16:
                args = tuple(rng.uniform(-1, 1) for _ in range(9))
            elif fn == 17:
                args = (rng.randrange(-2, 40),)
            if fn == 1:
                t.reset_list()
            t.call_fn(addr, fn, what, *args)
            if fn == 1:
                t.compare_draw_list(f'{what}: {fx.NAMES[kind]} {addr:#x} render')
            if r % 200 == 199:
                t.compare_heaps(f'after {what}')
        t.compare_heaps('the end')
        # Every fire not on a list let go (its light with it), then every piece not on one.
        listed = t.listed()
        for a in [f for f in t.fires if f in t.kind and f not in listed] + \
                 [a for a in t.pieces if a in t.kind and a not in listed]:
            t.delete(a)
            t.compare_log(f'{a:#x} deleted')
            counts['deleted'] = counts.get('deleted', 0) + 1
        t.compare_heaps('the end, deleted')
        p.probe_to_unhook()
        p.probe_tr_unhook()
        p.probe_fx_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e} (after {counts})')
    except UcError as e:
        eip = o.uc.reg_read(UC_X86_REG_EIP)
        finish(False, f'FAIL: the original stopped at {eip:#x} ({e}), after {counts}')
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    finish(True, f'PASS: {sum(len(v) for v in t.idents.values())} tree, terrain object and fire packets made as the '
                 f'original; {rounds} rounds ({fns}); {t.sounds} sounds; {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
