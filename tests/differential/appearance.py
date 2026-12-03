"""The appearance types on both sides, as the game makes them (docs/appearance.md): the sprite manager
(SpriteManager::init with the shape files and the mechs' packet files) and the type list (AppearanceTypeList::init
with SPRITES.PAK), then each appearance the objects name (OBJECT2.PAK's "Appearance" ids) loaded with
getAppearance, and each type's frames asked for: every state or gesture, part and scale, at rotations around the
circle and on each frame's edges. Compared after each call: the frame chosen (its Shape's block), the frame rate and
the mirror flag; after each type: the type's fields, every Shape in the least recently used list, the manager's
fields; at the end and every few types: the heaps byte for byte (systemHeap, the shape heap, the data heap, the
types' heap, the line types' own heaps), less the original's objects (the port's live beside their blocks:
docs/heaps.md "Objects in a heap"), compared by their fields instead.

The heaps run as terrain.py's: VirtualAlloc's reservations from a region of their own, the same addresses on both
sides.
"""
import ctypes
import os
import struct
from pathlib import Path

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ESP

from original import ROOT
from heaps import ERROR_HANDLER, SIGNATURES as HEAP_SIGNATURES
from terrain import Fail, Terrains, bits
from vfx import SHAPE_DRAW, SIGNATURES as VFX_SIGNATURES

# The original's functions (sprite\sprtmgr.cpp, Appear\Apprtype.cpp and the types' files).
SM_INIT, SM_DESTROY = 0x006427e0, 0x00643190
ATL_INIT, ATL_GET, ATL_REMOVE, ATL_DESTROY = 0x006ac2d0, 0x006ac400, 0x006aca80, 0x006acae0
VFX_GET, GV_GET, PU_GET, ARM_GET = 0x006384e0, 0x0063b540, 0x006408b0, 0x006395a0
BLD_GET, BLD_TILE = 0x00639fc0, 0x0063a030
TREE_GET, TREE_SET, TREE_PRELOAD = 0x00642340, 0x00642230, 0x00641720
ELM_GET, ELM_SET = 0x0063b010, 0x0063af50
SPRITE_GESTURE_INIT = 0x00641620
LINE_INIT, PAK_SEEK = 0x006acb50, 0x0064d430
ADD_USERS, REMOVE_USERS, HEAP_MALLOC = 0x006ac1e0, 0x006ac280, 0x00648020
# Where each class's appearance keeps its frames (the fields its type's removeShape clears).
USER_FIELDS = {1: (0x40, 0x44, 0x48, 0x4c), 2: (0x3c,), 4: (), 5: (0x3c, 0x40), 6: (0x40,), 7: (0x3c, 0x90),
               8: (0x3c,), 9: (0x3c,)}
APPEARANCE_SIZE = 0x100
# mallocDataRAM's ret, and the places a Shape's block is asked for (sprtmgr.cpp's operator new Shape calls);
# AppearanceType::operator new's ret.
MALLOC_DATA_RAM_RET, SHAPE_NEW_SITES, TYPE_NEW_RET = 0x006436c0, (0x00643935, 0x00643c1c), 0x006ac0a0
# Globals.
SPRITE_MANAGER, USE90, RESTART_RENDER, DUMPED_RECENT, DYNAMIC_TIMING = (0x007d871c, 0x007d8708, 0x007d8714,
                                                                       0x007d8718, 0x00794734)
APPEARANCE_HEAP, TYPE_LIST, EYE, SPRITE_PATH, CD_SPRITE_PATH, IN_DEMO, TURN = (0x007f04fc, 0x007f0500, 0x007f0918,
                                                                              0x007aada0, 0x007aa878, 0x00808798,
                                                                              0x007f09c0)
# Each class's size, and the fields compared (offset, size) past AppearanceType's: the rest of its bytes are the
# heap's (unwritten in both). Class 3 has none.
TYPE_SIZES = {1: 0x58, 2: 0x40, 4: 0x34, 5: 0x44, 6: 0x3c, 7: 0x40, 8: 0x40, 9: 0x3c}
COMMON = [(4, 0x28)]
FIELDS = {1: [(0x2c, 0x2c)], 2: [(0x2c, 0x14)], 4: [(0x2c, 4)], 5: [(0x2c, 0x18)], 6: [(0x2c, 9), (0x38, 4)],
          7: [(0x2c, 0x14)], 8: [(0x2c, 0x14)], 9: [(0x2c, 9), (0x38, 4)]}
CLASS_NAMES = {1: 'SpriteTree', 2: 'VFXAppearanceType', 4: 'LineAppearanceType', 5: 'GVAppearanceType',
               6: 'ArmAppearanceType', 7: 'VFXBuildingAppearanceType', 8: 'ElementalTree', 9: 'PUAppearanceType'}
FILE_OBJECT = 0x6c
RATE0, FLIP0 = 1234.5, 7  # what the out arguments hold before a call (some leave them)

I32, U32, F, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_float, ctypes.c_void_p, ctypes.c_char_p
PF, PI = ctypes.POINTER(F), ctypes.POINTER(I32)
SIGNATURES = {
    'probe_appr_setup': ([S, S, I32, I32], None), 'probe_appr_eye': ([I32], None),
    'probe_sm_init': ([U32, U32, S], I32), 'probe_sm_destroy': ([], I32),
    'probe_sm_heaps': ([ctypes.POINTER(P)], None), 'probe_sm_image': ([S, ctypes.POINTER(U32)], None),
    'probe_sm_lru': ([ctypes.POINTER(U32), I32], I32), 'probe_sm_files': ([ctypes.POINTER(U32)], I32),
    'probe_atl_init': ([S, U32], I32), 'probe_atl_destroy': ([], I32), 'probe_atl_heap': ([], P),
    'probe_atl_image': ([ctypes.POINTER(U32)], None), 'probe_atl_get': ([U32, I32], P),
    'probe_atl_remove': ([P], I32), 'probe_appr_block': ([P], U32), 'probe_appr_image': ([P, S], I32),
    'probe_appr_line_heap': ([P], P),
    'probe_vfx_get_shape': ([P, I32, I32, I32, PF, PI], U32), 'probe_gv_get_shape': ([P, I32, I32, I32, PF], U32),
    'probe_pu_get_shape': ([P, I32, I32, I32, PF], U32), 'probe_arm_get_shape': ([P, I32, PF, PI], U32),
    'probe_bld_get_shape': ([P, U32, I32], U32), 'probe_tree_get_gesture': ([P, I32, I32, F, PI, PF, I32], U32),
    'probe_tree_set_gesture': ([P, I32, I32, F, PI, PF], None), 'probe_tree_preload': ([P], None),
    'probe_elm_get_gesture': ([P, I32, F, PF], U32), 'probe_elm_set_gesture': ([P, I32, F, PF], None),
    'probe_sm_shape_table': ([U32], P), 'probe_appr_user_add': ([P, U32], P),
    'probe_appr_user_fields': ([P, P, ctypes.POINTER(U32)], I32), 'probe_appr_user_remove': ([P, P], None),
    'probe_appr_user_block': ([P], U32), 'probe_line_init': ([P, I32, ctypes.POINTER(U32)], I32), 'probe_sprite_gesture_init': ([S, I32, ctypes.POINTER(P)], I32),
}


def appearance_ids(probe):
    """Every appearance id the objects name, in OBJECT2.PAK's order (each once)."""
    buf = ctypes.create_string_buffer(1 << 20)
    pk = probe.probe_pak_new()
    path = ROOT / 'game' / 'install' / 'data' / 'objects' / 'OBJECT2.PAK'
    if probe.probe_pak_open(pk, str(path).encode(), 1) != 0:
        raise SystemExit(f'appearance.py: cannot open {path}')
    fields = (I32 * 13)()
    probe.probe_pak_fields(pk, fields)
    ids = []
    for i in range(fields[0]):
        if probe.probe_pak_seek(pk, i) != 0:
            continue
        n = probe.probe_pak_read(pk, -1, buf)
        for line in buf.raw[:max(n, 0)].decode('latin-1').splitlines():
            words = line.replace('=', ' ').split()
            if len(words) >= 3 and words[0] == 'l' and words[1] == 'Appearance':
                v = int(words[2], 0) & 0xffffffff
                if v not in ids:
                    ids.append(v)
    probe.probe_pak_close(pk)
    probe.probe_pak_delete(pk)
    return ids


def fit(blocks):
    """A FIT file's text: `blocks` are (name, [(type, id, value)])."""
    out = 'FITini \r\n'
    for name, lines in blocks:
        out += f'[{name}]\r\n' + ''.join(f'{t} {i} = {v}\r\n' for t, i, v in lines) + '\r\n'
    return (out + 'FITend \r\n').encode('latin-1')


def line_fit(heap, count, colors, bounds=False):
    blocks = [('Main Info', [('st', 'Name', '"beam"'), ('ul', 'HeapSize', heap)]),
              ('States', [('uc', 'NumStates', count)])]
    blocks += [(f'State{i}', [('uc', 'State', i), ('l', 'StartColor', colors + i), ('l', 'EndColor', colors + 2 * i),
                              ('l', 'FadeTable', i), ('l', 'SingleColor', -i)]) for i in range(3)]
    if bounds:
        blocks.append(('Bounds', [('l', 'UpperLeftX', -5), ('l', 'UpperLeftY', -7), ('l', 'LowerRightX', 9),
                                  ('l', 'LowerRightY', 11)]))
    return fit(blocks)


# The test's own sprite file, "made.pak": appearances no object names, read as their classes. Line types (the
# game's data has none): two whole ones, one with 2 states (refused), one with no States block. Then a ground
# vehicle with 5 states and a power-up with 4 (both refused), and an empty FIT file read as a VFX type.
MADE = [(4, line_fit(4095, 3, 40)), (4, line_fit(8191, 3, 200, bounds=True)), (4, line_fit(4095, 2, 1)),
        (4, fit([('Main Info', [('st', 'Name', '"beam"'), ('ul', 'HeapSize', 4095)])])),
        (5, fit([('Main Info', [('ul', 'NumParts', 2), ('f', 'TurretOffset', 1.5)]),
                 ('States', [('uc', 'NumStates', 5)])])),
        (9, fit([('Main Info', []), ('States', [('uc', 'NumStates', 4)])])),
        (2, fit([]))]


def made_pak():
    """MADE as a packet file (docs/packetfile.md): the magic, the table's end, each packet's offset, the packets
    stored as they are."""
    at = 8 + 4 * len(MADE)
    table, body = [], b''
    for _, data in MADE:
        table.append(at + len(body))
        body += data
    return struct.pack(f'<{len(MADE) + 2}I', 0xfeedface, at, *table) + body


def rotations(step, steps_per_circle=()):
    """Rotations from -359 to 719 every `step` degrees, the circle's quarters and halves, and each edge between
    frames for the rotation counts given (the degrees where count * r is a multiple of 360, and one less)."""
    out = set(range(-359, 720, step)) | {-359, -181, -180, -179, -1, 0, 1, 179, 180, 181, 359, 360, 361, 719}
    for n in steps_per_circle:
        if n:
            for r in range(-359, 720):
                if (n * r) % 360 == 0:
                    out |= {r, r - 1}
    return sorted(r for r in out if -359 <= r <= 719)


class HeapDamage(Exception):
    """The original's heap reported damage (ErrorHandler): the game ends there."""


class Appearances(Terrains):
    def __init__(self, use90=1):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o, p = self.o, self.probe
        # The sprite files: the install's, and the test's own (made_pak below), in one folder.
        sprites = self.folder / 'data' / 'sprites'
        sprites.mkdir()
        for f in (ROOT / 'game' / 'install' / 'data' / 'sprites').iterdir():
            os.symlink(f, sprites / f.name)
        (sprites / 'made.pak').write_bytes(made_pak())
        o.uc.mem_map(0x30000000, 0x10000000)  # the plain allocations' room (the files' images), past terrain.py's
        o.heap_next = 0x30000000
        for addr, text in ((SPRITE_PATH, b'data\\sprites\\'), (CD_SPRITE_PATH, b'data\\nowhere\\')):
            o.write(addr, text + b'\0')
        o.u32(USE90, use90)
        o.u32(IN_DEMO, 0)
        p.probe_appr_setup(b'data\\sprites\\', b'data\\nowhere\\', use90, 0)
        # A heap's damage report (ErrorHandler, Fatal in the game) recorded on both sides: the original's teardown
        # can damage the data heap (docs/appearance.md, "Tables naming a frame let go"). The original stops there,
        # as the game would; the port must report the same, in the same call.
        self.orig_errors = []
        self.ended = None  # the call the original's damage report ended

        def heap_error(o):
            self.orig_errors.append(f'ERR {o.arg(0):08X} {self.text(o.arg(1))}' + ('|+' if o.arg(2) else '|'))
            raise HeapDamage()
        o.stub_import(ERROR_HANDLER, heap_error, 0)
        for name in ('probe_heap_hooks', 'probe_heap_output', 'probe_heap_output_clear'):
            fn = getattr(p, name)
            fn.argtypes, fn.restype = HEAP_SIGNATURES[name]
        p.probe_heap_hooks()
        p.probe_heap_output_clear()
        self.heap_errors = 0  # the damage reports matched
        self.orig_eye = o.alloc(0x100)
        self.eye(-1)
        self.rate_o, self.flip_o = o.alloc(4), o.alloc(4)
        self.rate_c, self.flip_c = F(), I32()
        # The original's objects in its heaps, as its allocations go: each block last given to a Shape (the data
        # heap) or to a type (the types' heap), with its size. A Shape the shape heap had no room for stays taken
        # (sprtmgr.cpp's readShape): its block holds what the original left there, compared by neither side.
        self.shape_blocks, self.type_allocs = set(), {}
        o.uc.hook_add(UC_HOOK_CODE, self.data_malloc, begin=MALLOC_DATA_RAM_RET, end=MALLOC_DATA_RAM_RET)
        o.uc.hook_add(UC_HOOK_CODE, self.type_new, begin=TYPE_NEW_RET, end=TYPE_NEW_RET)
        self.sm = self.atl = 0
        self.users_made = []  # every appearance made (their blocks stay)
        self.full_heap_users = 0  # appearances the full list's heap refused (on both sides)
        self.users = []  # (type id, type's original block, port's type, appearance's original block, port's)
        self.types = []  # (id, original's block, port's type)
        self.turn = 0
        self.frames = 0   # calls compared
        self.chosen = {}  # each distinct frame chosen: its block -> (type id, what)

    def data_malloc(self, uc, address, size, data):
        block = uc.reg_read(UC_X86_REG_EAX)
        caller = self.o.r32(uc.reg_read(UC_X86_REG_ESP))
        if caller in SHAPE_NEW_SITES:
            self.shape_blocks.add(block)
        else:
            self.shape_blocks.discard(block)

    def type_new(self, uc, address, size, data):
        block = uc.reg_read(UC_X86_REG_EAX)
        if block:
            self.type_allocs[block] = self.o.r32(uc.reg_read(UC_X86_REG_ESP) + 4)

    def eye(self, scale):
        o = self.o
        if scale < 0:
            o.u32(EYE, 0)
        else:
            o.u32(self.orig_eye + 0xe0, scale)
            o.u32(EYE, self.orig_eye)
        self.probe.probe_appr_eye(scale)

    def set_turn(self, turn):
        self.turn = turn
        self.o.u32(TURN, turn)
        self.probe.probe_ter_turn(turn)

    # Making them.
    def init_manager(self, shape_size, data_size, name='shapes'):
        o, p = self.o, self.probe
        self.sm = o.alloc(0x40)
        o.write(self.sm, bytes(0x40))
        o.u32(SPRITE_MANAGER, self.sm)
        a = self.call(SM_INIT, ecx=self.sm, args=(shape_size, data_size, self.cstr(name)))
        c = p.probe_sm_init(shape_size, data_size, name.encode())
        self.check('SpriteManager::init', a, c)
        self.compare_manager('SpriteManager::init')
        return a

    def init_list(self, heap_size, name='sprites'):
        o, p = self.o, self.probe
        self.atl = o.alloc(0xc)
        o.write(self.atl, bytes(0xc))
        o.u32(TYPE_LIST, self.atl)
        o.u32(APPEARANCE_HEAP, 0)
        a = self.call(ATL_INIT, ecx=self.atl, args=(self.cstr(name), heap_size))
        c = p.probe_atl_init(name.encode(), heap_size)
        self.check('AppearanceTypeList::init', a, c)
        self.compare_list('AppearanceTypeList::init')
        return a

    def get(self, ident, keep):
        """getAppearance(ident, keep) on both sides: (original's block, port's type), or None for none."""
        a = self.call(ATL_GET, ecx=self.atl, args=(ident, keep)) & 0xffffffff
        c = self.probe.probe_atl_get(ident, keep)
        cb = self.probe.probe_appr_block(c) if c else 0
        self.check(f'getAppearance({ident:#x}, {keep})', a, cb)
        if not a:
            return None
        if all(t[1] != a for t in self.types):
            self.types.append((ident, a, c))
        return a, c

    def remove(self, ident, a, c):
        r1 = self.call(ATL_REMOVE, ecx=self.atl, args=(a,))
        r2 = self.probe.probe_atl_remove(c)
        self.check(f'removeAppearance({ident:#x})', r1, r2)
        self.types = [t for t in self.types if self.in_list(t[1])]
        self.users = [u for u in self.users if self.in_list(u[1])]

    def in_list(self, block):
        at = self.o.r32(self.atl)
        while at:
            if at == block:
                return True
            at = self.o.r32(at + 0xc)
        return False

    def compare_errors(self, what):
        """The heaps' damage reports so far, the same on both sides."""
        port = self.probe.probe_heap_output().decode('latin-1')
        orig = ''.join(self.orig_errors)
        if orig != port:
            raise Fail(f'{what}: the heaps\' damage reports: original {orig!r}, port {port!r}')
        self.heap_errors += len(self.orig_errors)
        self.orig_errors = []
        self.probe.probe_heap_output_clear()

    def destroy(self):
        """Both torn down. A damage report ends it (self.ended names the call), the same on both sides: the game
        stops there, and the port's call must have stopped at the same report."""
        for what, addr, ecx, port in (('AppearanceTypeList::destroy', ATL_DESTROY, self.atl,
                                       self.probe.probe_atl_destroy),
                                      ('SpriteManager::destroy', SM_DESTROY, self.sm, self.probe.probe_sm_destroy)):
            try:
                self.call(addr, ecx=ecx)
            except HeapDamage:
                self.ended = what
            stopped = port()
            self.compare_errors(what)
            if bool(stopped) != bool(self.ended):
                raise Fail(f'{what}: stopped by a heap damage report: original {bool(self.ended)}, port '
                           f'{bool(stopped)}')
            if self.ended:
                return
            self.types = []
        self.users, self.users_made, self.shape_blocks, self.type_allocs = [], [], set(), {}

    # The frames.
    def out_args(self):
        self.o.write(self.rate_o, struct.pack('<f', RATE0))
        self.o.u32(self.flip_o, FLIP0)
        self.rate_c.value, self.flip_c.value = RATE0, FLIP0

    def outcome(self, what, ident, a, c, flip=True):
        o = self.o
        got_o = (a & 0xffffffff, o.r32(self.rate_o)) + ((o.r32(self.flip_o),) if flip else ())
        got_c = (c, bits(self.rate_c.value)) + ((self.flip_c.value & 0xffffffff,) if flip else ())
        self.frames += 1
        if got_o != got_c:
            raise Fail(f'{ident:#x} {what}: original (shape {got_o[0]:#x}, rate {got_o[1]:#x}'
                       f'{", flip %d" % got_o[2] if flip else ""}), port (shape {got_c[0]:#x}, rate {got_c[1]:#x}'
                       f'{", flip %d" % got_c[2] if flip else ""})')
        if a:
            self.chosen.setdefault(a, (ident, what))

    def frames_of(self, ident, a, c, step, scales):
        """Every state's (or gesture's) frames of the type at `a` (original) and `c` (port)."""
        o, p = self.o, self.probe
        kind = ident >> 24
        r8, r32 = (lambda at: o.read(at, 1)[0]), o.r32
        rate, flip = ctypes.byref(self.rate_c), ctypes.byref(self.flip_c)
        for scale in scales:
            self.eye(scale)
            if kind == 2:  # VFX: 6 states, a sub-state when there are any
                states, subs = r32(a + 0x2c), r32(a + 0x30)
                for state in range(6):
                    n = r8(states + 0x14 * state + 5)
                    empty = r32(states + 0x14 * state + 8) == 0
                    for sub in ((0xff, 0) if subs else (0xff,)):
                        for rot in ((0,) if empty else rotations(step, (n,))):
                            self.out_args()
                            ra = self.call(VFX_GET, ecx=a, args=(state, sub, rot & 0xffffffff, 0, self.rate_o,
                                                                 self.flip_o))
                            rc = p.probe_vfx_get_shape(c, state, sub, rot, rate, flip)
                            self.outcome(f'getShape({state}, {sub}, {rot}) at scale {scale}', ident, ra, rc)
            elif kind in (5, 9):  # ground vehicles and power-ups: states by parts
                states = r32(a + 0x2c)
                if kind == 5:
                    count, parts, fn, call = (4 if r32(a + 0x40) else 3), r32(a + 0x34) + 1, GV_GET, \
                        p.probe_gv_get_shape
                else:
                    count, parts, fn, call = 6, 3, PU_GET, p.probe_pu_get_shape
                for state in range(count):
                    n = r8(states + 0x14 * state + 4)
                    empty = r32(states + 0x14 * state + 8) == 0
                    for part in range(parts):
                        for rot in ((0,) if empty else rotations(step, (n,))):
                            self.out_args()
                            ra = self.call(fn, ecx=a, args=(state, rot & 0xffffffff, part, self.rate_o))
                            rc = call(c, state, rot, part, rate)
                            self.outcome(f'getShape({state}, {rot}, {part}) at scale {scale}', ident, ra, rc,
                                         flip=False)
            elif kind == 6:  # arms
                n = r8(r32(a + 0x2c)) + 1
                for rot in rotations(step, (n,)):
                    self.out_args()
                    ra = self.call(ARM_GET, ecx=a, args=(rot & 0xffffffff, 0, self.rate_o, self.flip_o))
                    rc = p.probe_arm_get_shape(c, rot, rate, flip)
                    self.outcome(f'getShape({rot}) at scale {scale}', ident, ra, rc)
            elif kind == 7 and scale == -1:  # buildings: every frame and tile, one past each
                for frame in range(r32(a + 0x3c) + 1):
                    for tile in (0, 1):
                        if tile and frame > 10:
                            continue
                        self.out_args()
                        ra = self.call(BLD_TILE if tile else BLD_GET, ecx=a, args=(frame,))
                        rc = p.probe_bld_get_shape(c, frame, tile)
                        self.outcome(f'{"getTileShape" if tile else "getShape"}({frame})', ident, ra, rc,
                                     flip=False)
            elif kind == 1 and scale == -1:  # mechs (the camera isn't looked at): gestures by parts, both sizes
                gestures = r32(a + 0x30)
                for g in range(o.read(r32(a + 0x2c), 1)[0]):
                    counts = [r8(gestures + 0x1d * g + 5 + k) + 1 for k in range(4)]
                    empty = r32(gestures + 0x1d * g + 9) == 0
                    for part in range(4):
                        for rot in ((0,) if empty else rotations(step, (counts[part],))):
                            for use90 in (0, 1):
                                self.out_args()
                                ra = self.call(TREE_GET, ecx=a, args=(g, part, bits(rot), 0, self.flip_o,
                                                                      self.rate_o, 0, use90))
                                rc = p.probe_tree_get_gesture(c, g, part, rot, flip, rate, use90)
                                self.outcome(f'getGesture({g}, {part}, {rot}, use90 {use90}) at scale {scale}',
                                             ident, ra, rc)
                            if scale == -1:
                                self.out_args()
                                self.call(TREE_SET, ecx=a, args=(g, part, bits(rot), 0, self.flip_o, self.rate_o))
                                p.probe_tree_set_gesture(c, g, part, rot, flip, rate)
                                self.outcome(f'setGesture({g}, {part}, {rot})', ident, 0, 0)
            elif kind == 8:  # elementals: each gesture and one past
                gestures = r32(a + 0x2c)
                count = r32(a + 0x30)
                for g in range(-1, count + 1):
                    n = r8(gestures + 0x12 * g + 0x11) + 1 if 0 <= g < count else 0
                    empty = not 0 <= g < count or r32(gestures + 0x12 * g) == 0
                    for rot in ((0,) if empty else rotations(step, (n,))):
                        self.out_args()
                        ra = self.call(ELM_GET, ecx=a, args=(g & 0xffffffff, bits(rot), self.rate_o, 0))
                        rc = p.probe_elm_get_gesture(c, g, rot, rate)
                        self.outcome(f'getGesture({g}, {rot}) at scale {scale}', ident, ra, rc, flip=False)
                        if scale == -1:
                            self.out_args()
                            self.call(ELM_SET, ecx=a, args=(g & 0xffffffff, bits(rot), self.rate_o))
                            p.probe_elm_set_gesture(c, g, rot, rate)
                            self.outcome(f'setGesture({g}, {rot})', ident, 0, 0, flip=False)
        self.eye(-1)

    def add_users(self, ident, a, c, count=2):
        """`count` appearances using the type, each showing the type's newest frame (0 for none)."""
        o, p = self.o, self.probe
        shape, at = 0, o.r32(self.sm + 0x38)
        while at:
            if o.r32(at + 0x10) == a:
                shape = at
            at = o.r32(at + 0xc)
        added = []
        for _ in range(count):
            heap = o.r32(APPEARANCE_HEAP)
            block = self.call(HEAP_MALLOC, ecx=heap, args=(APPEARANCE_SIZE,)) & 0xffffffff
            if block == 0:  # the list's heap is full: none on the port's side either
                self.full_heap_users += 1
                self.check(f'{ident:#x}: an appearance in a full heap', 0,
                           p.probe_appr_user_block(p.probe_appr_user_add(c, shape)))
                continue
            for off in USER_FIELDS[ident >> 24]:
                o.u32(block + off, shape)
            self.call(ADD_USERS, ecx=a, args=(block,))
            cp = p.probe_appr_user_add(c, shape)
            self.check(f'{ident:#x}: an appearance\'s block', block, p.probe_appr_user_block(cp))
            self.users.append((ident, a, c, block, cp))
            self.users_made.append(self.users[-1])
            added.append(self.users[-1])
        return added

    def remove_user(self, user):
        ident, a, c, block, cp = user
        self.call(REMOVE_USERS, ecx=a, args=(block,))
        self.probe.probe_appr_user_remove(c, cp)
        self.users.remove(user)  # off the list: its frames are no longer the type's to clear

    def compare_users(self, what, a=None):
        out = (U32 * 8)()
        for ident, ta, c, block, cp in self.users:
            if a is not None and ta != a:
                continue
            n = self.probe.probe_appr_user_fields(c, cp, out)
            orig = [self.o.r32(block + off) for off in USER_FIELDS[ident >> 24]]
            self.check(f'{what}: {ident:#x}: an appearance\'s frames', orig, list(out)[:n])

    def line_init(self, packet, a, c):
        """LineAppearanceType::init (never called by the game: its vtable has AppearanceType's) on the type's
        packet, both sides."""
        size = (U32 * 1)()
        r2 = self.probe.probe_line_init(c, packet, size)
        f = self.o.r32(self.atl + 8)
        self.call(PAK_SEEK, ecx=f, args=(packet,))
        r1 = self.call(LINE_INIT, ecx=a, args=(f, size[0]))
        self.check(f'LineAppearanceType::init on packet {packet}', r1, r2)

    def preload(self, ident, a, c):
        self.call(TREE_PRELOAD, ecx=a, args=(0, 0))
        self.probe.probe_tree_preload(c)

    # What they hold.
    def compare_manager(self, what):
        o, p = self.o, self.probe
        img, g = ctypes.create_string_buffer(0x40), (U32 * 3)()
        p.probe_sm_image(img, g)
        a = bytearray(o.read(self.sm, 0x40))
        a[0:8] = bytes(8)  # its heaps' objects: plain allocations
        self.check(f'{what}: the manager\'s fields', a.hex(), img.raw.hex())
        self.check(f'{what}: gRestartRender, dumpedRecent, dynamicFrameTiming',
                   [o.r32(RESTART_RENDER), o.r32(DUMPED_RECENT), o.r32(DYNAMIC_TIMING)], list(g))
        self.compare_lru(what)

    def compare_lru(self, what):
        o = self.o
        orig, at = [], o.r32(self.sm + 0x38)
        while at and len(orig) < 200000:
            orig.append([at] + [o.r32(at + k) for k in range(0, 0x14, 4)])
            at = orig[-1][4]
        room = 6 * (len(orig) + 2)
        out = (U32 * room)()
        n = self.probe.probe_sm_lru(out, room)
        port = [list(out[6 * i:6 * i + 6]) for i in range(n)]
        if len(orig) != len(port):
            raise Fail(f'{what}: shapes in the LRU list: original {len(orig)}, port {len(port)}')
        for k, (x, y) in enumerate(zip(orig, port)):
            if x != y:
                raise Fail(f'{what}: LRU shape {k} (block, frameList, stupidHeader, turn, next, owner): original '
                           f'{[hex(v) for v in x]}, port {[hex(v) for v in y]}')
        self.lru = [x[0] for x in orig]

    def compare_list(self, what):
        out = (U32 * 3)()
        self.probe.probe_atl_image(out)
        a = [self.o.r32(self.atl + k) for k in (0, 4, 8)]
        self.check(f'{what}: the list\'s head, tail, file', a, list(out))

    def compare_type(self, ident, a, c):
        img = ctypes.create_string_buffer(0x58)
        kind = self.probe.probe_appr_image(c, img)
        self.check(f'{ident:#x}: class', ident >> 24, kind)
        orig = self.o.read(a, TYPE_SIZES[kind])
        for off, size in COMMON + FIELDS[kind]:
            if orig[off:off + size] != img.raw[off:off + size]:
                raise Fail(f'{ident:#x} ({CLASS_NAMES[kind]}): fields {off:#x}..{off + size:#x}: original '
                           f'{orig[off:off + size].hex()}, port {img.raw[off:off + size].hex()}')

    def compare_types(self, what):
        self.compare_list(what)
        for ident, a, c in self.types:
            self.compare_type(ident, a, c)
        self.compare_users(what)

    def type_blocks(self):
        """(block, size) of each type in the original's list."""
        out, at = [], self.o.r32(self.atl)
        while at:
            out.append((at, TYPE_SIZES[self.o.r32(at + 8) >> 24]))
            at = self.o.r32(at + 0xc)
        return out

    def file_blocks(self):
        o = self.o
        r32 = o.r32
        out = []
        if self.sm:
            # The shape files' tables: the file itself first, then each shape packet opened as a file of its own.
            for table in (r32(self.sm + 0x10), r32(self.sm + 0x14)):
                if table:
                    out += [r32(table + 4 * j) for j in range(r32(self.sm + 8) + 1)]
        for k in range(8):
            t = r32(self.sm + 0x18 + 4 * k) if self.sm else 0
            if t:
                out += [r32(t + 4 * j) for j in range(25)]
        if self.atl:
            out.append(r32(self.atl + 8))
        return [f for f in out if f]

    def taken(self, heap, blocks):
        """(address, size) of each of `blocks` (addresses malloc gave) that is a block in use in `heap` now, all of
        its bytes (as its header says: some are larger than asked). One let go is a free block or inside one now
        (free_blocks has its bytes)."""
        r32 = self.o.r32
        at, end, inuse = r32(heap + 0x1c), r32(heap + 0x20), {}
        while at < end:
            size = r32(at)
            if size & ~1 == 0:
                break
            if size & 1:
                inuse[at + 8] = (size & ~1) - 8
            at += size & ~1
        return [(b, inuse[b]) for b in blocks if b in inuse]

    def heap_memory(self, what, oh, ph, masks=()):
        """terrain.py's, each mask checked to lie inside the heap (one past its end would hide the rest)."""
        base, size = self.o.r32(oh + 4), self.o.r32(oh + 0xc)
        for at, n in masks:
            if not (base <= at and at + n <= base + size and n >= 0):
                raise Fail(f'{what}: a mask outside the heap: {at:#x}, {n:#x} bytes (test bug)')
        super().heap_memory(what, oh, ph, masks)

    def compare_all_heaps(self, what):
        """systemHeap, the shape heap, the data heap, the types' heap and the line types' heaps, byte for byte."""
        self.compare_errors(what)
        o, p, r32 = self.o, self.probe, self.o.r32
        masks = [(f, FILE_OBJECT) for f in self.file_blocks()] + self.free_blocks(self.sys_orig)
        self.compare_user_heap(f'{what}: systemHeap', self.sys_orig, self.sys_port)
        self.heap_memory(f'{what}: systemHeap', self.sys_orig, self.sys_port, masks)
        ph = (P * 2)()
        p.probe_sm_heaps(ph)
        shape_heap, data_heap = r32(self.sm), r32(self.sm + 4)
        self.compare_user_heap(f'{what}: the shape heap', shape_heap, ph[0])
        self.heap_memory(f'{what}: the shape heap', shape_heap, ph[0], self.free_blocks(shape_heap))
        self.compare_user_heap(f'{what}: the data heap', data_heap, ph[1])
        self.heap_memory(f'{what}: the data heap', data_heap, ph[1],
                         self.taken(data_heap, self.shape_blocks) + self.free_blocks(data_heap))
        if self.atl and r32(APPEARANCE_HEAP):
            heap = r32(APPEARANCE_HEAP)
            self.compare_user_heap(f'{what}: the types\' heap', heap, p.probe_atl_heap())
            self.heap_memory(f'{what}: the types\' heap', heap, p.probe_atl_heap(),
                             self.taken(heap, list(self.type_allocs) + [u[3] for u in self.users_made]) +
                             self.free_blocks(heap))
        for ident, a, c in self.types:
            if ident >> 24 == 4:
                heap = r32(a + 0x30)
                self.compare_user_heap(f'{what}: {ident:#x}\'s heap', heap, p.probe_appr_line_heap(c))
                self.heap_memory(f'{what}: {ident:#x}\'s heap', heap, p.probe_appr_line_heap(c))

    # The frames chosen, drawn.
    def draw_chosen(self, limit=0, size=640):
        """Every shape of each frame chosen (or the first `limit`), drawn by VFX_shape_draw at the middle of a
        `size` by `size` window on both sides, pixel for pixel. Returns the shapes drawn."""
        o, p = self.o, self.probe
        for name in ('probe_vfx_window', 'probe_vfx_pane', 'probe_vfx_shape_draw'):
            fn = getattr(p, name)
            fn.argtypes, fn.restype = VFX_SIGNATURES[name]
        window, pane, obuf = o.alloc(20), o.alloc(20), o.alloc(size * size)
        pbuf = ctypes.create_string_buffer(size * size)
        o.write(window, struct.pack('<IiiII', obuf, size - 1, size - 1, 0, 0))
        o.write(pane, struct.pack('<Iiiii', window, 0, 0, size - 1, size - 1))
        p.probe_vfx_window(0, pbuf, size - 1, size - 1)
        p.probe_vfx_pane(0, 0, 0, 0, size - 1, size - 1)
        drawn = 0
        blocks = [b for b in self.lru if b in self.chosen]
        for block in blocks[:limit or None]:
            table = o.r32(block)
            pt = p.probe_sm_shape_table(block)
            if not pt:
                raise Fail(f'frame {block:#x}: no table on the port\'s side')
            for i in range(o.r32(table + 4)):
                o.write(obuf, bytes(size * size))
                ctypes.memset(pbuf, 0, size * size)
                a = self.call(SHAPE_DRAW, args=(pane, table, i, size // 2, size // 2))
                c = p.probe_vfx_shape_draw(0, pt, i, size // 2, size // 2, 0)
                ident, what = self.chosen[block]
                self.check(f'{ident:#x} {what}: shape {i} drawn', a, c)
                if o.read(obuf, size * size) != pbuf.raw:
                    a, c = o.read(obuf, size * size), pbuf.raw
                    k = next(j for j in range(len(a)) if a[j] != c[j])
                    raise Fail(f'{ident:#x} {what}: shape {i}: pixel ({k % size}, {k // size}): original {a[k]}, '
                               f'port {c[k]}')
                drawn += 1
        return drawn

    def sprite_gesture(self):
        """SpriteGesture::init (never called by the game) on a frame's table, both sides, and on one whose count
        doesn't match."""
        o, p = self.o, self.probe
        block = next(b for b in self.lru)
        table = o.read(o.r32(block), 0x40)
        count = struct.unpack_from('<I', table, 4)[0]
        for claimed in (count, count + 1):
            data = struct.pack('<HHH', 0x5a5a, claimed, 0) + table
            ob, gest = o.alloc(len(data)), o.alloc(8)
            o.write(ob, data)
            pb = ctypes.create_string_buffer(data, len(data))
            a = self.call(SPRITE_GESTURE_INIT, ecx=gest, args=(ob, 9))
            outs = (P * 2)()
            for name in ('probe_table_register', 'probe_table_forget'):
                fn = getattr(p, name)
                fn.argtypes, fn.restype = VFX_SIGNATURES[name]
            p.probe_table_register(ctypes.addressof(pb) + 6, len(data) - 6)  # as a loader registers its tables
            c = p.probe_sprite_gesture_init(pb, 9, outs)
            p.probe_table_forget(ctypes.addressof(pb) + 6)
            self.check(f'SpriteGesture::init (count {claimed})', a, c)
            self.check(f'SpriteGesture::init (count {claimed}): its block', o.read(ob, len(data)), pb.raw[:len(data)])
            self.check(f'SpriteGesture::init (count {claimed}): data, shapes',
                       [o.r32(gest) - ob, o.r32(gest + 4) - ob],
                       [outs[0] - ctypes.addressof(pb), outs[1] - ctypes.addressof(pb)])


def run(pick, step, shape_size, data_size, heap_size, draw_limit, heaps_every, scales=(-1, 1, 100)):
    """The test: the manager and the list made, each appearance `pick(ids)` chooses loaded (every fourth kept, every
    fifth asked for twice), its frames asked for every `step` degrees, compared; every third type not kept let go
    after; the heaps compared every `heaps_every` types and at the end; the frames chosen drawn; then all destroyed."""
    import time
    from original import finish
    start = time.time()
    t = Appearances()
    t.probe.probe_set_heaps(None, None)  # the port's packet file for the ids, outside systemHeap
    ids = pick(appearance_ids(t.probe))
    t.probe.probe_set_heaps(t.sys_port, None)
    try:
        if t.init_manager(shape_size, data_size) != 0:
            raise Fail('SpriteManager::init failed on both sides')
        t.compare_all_heaps('SpriteManager::init')
        if t.init_list(heap_size) != 0:
            raise Fail('AppearanceTypeList::init failed on both sides')
        loaded = nulls = 0
        kinds = {}
        for k, ident in enumerate(ids):
            t.set_turn(k + 2)
            got = t.get(ident, 1 if k % 4 == 0 else 0)
            if got is None:
                nulls += 1
                continue
            loaded += 1
            kinds[ident >> 24] = kinds.get(ident >> 24, 0) + 1
            if k % 5 == 0:
                t.get(ident, 0)
            a, c = got
            t.compare_type(ident, a, c)
            if ident >> 24 == 1 and k % 2 == 0:
                t.preload(ident, a, c)
            t.frames_of(ident, a, c, step, scales)
            users = t.add_users(ident, a, c)
            if users:
                t.remove_user(users[(k % 2) % len(users)])
            t.compare_type(ident, a, c)
            t.compare_users(f'{ident:#x}', a)
            t.compare_manager(f'{ident:#x}')
            if k % 3 == 2 and k % 4 != 0:
                t.remove(ident, a, c)
                t.compare_manager(f'{ident:#x} let go')
            if heaps_every and k % heaps_every == heaps_every - 1:
                t.compare_types(f'after {ident:#x}')
                t.compare_all_heaps(f'after {ident:#x}')
        t.compare_types('at the end')
        t.compare_all_heaps('at the end')
        drawn = t.draw_chosen(draw_limit)
        t.sprite_gesture()
        t.destroy()
        if t.ended:
            finish(True, f'PASS: {len(ids)} appearance ids, {loaded} types loaded, {nulls} none; {t.frames} frame '
                         f'choices, {len(t.chosen)} frames; {t.full_heap_users} appearances refused by the full heap; '
                         f'the teardown damaged the data heap on both sides ({t.heap_errors} report(s) matched, '
                         f'in {t.ended}: docs/appearance.md, "Tables naming a frame let go"), where the game '
                         f'stops; made.pak not run; {time.time() - start:.0f}s')
        # The test's own appearances (MADE), in a list of their own.
        if t.init_manager(shape_size, data_size) != 0 or t.init_list(heap_size, 'made') != 0:
            raise Fail('init for made.pak failed on both sides')
        made = []
        for k, (kind, _) in enumerate(MADE):
            got = t.get(kind << 24 | k, 0)
            made.append(got is not None)
            if got:
                kinds[kind] = kinds.get(kind, 0) + 1
                t.compare_type(kind << 24 | k, *got)
                if kind == 4:
                    t.line_init(k, *got)
                    t.compare_type(kind << 24 | k, *got)
                t.add_users(kind << 24 | k, *got, count=1)
        t.compare_types('made.pak')
        t.compare_all_heaps('made.pak')
        t.destroy()
        t.sm = t.atl = 0
        t.compare_system_heap('after destroy')
    except Fail as e:
        finish(False, f'FAIL: {e}')
    summary = ', '.join(f'{CLASS_NAMES[k]} {n}' for k, n in sorted(kinds.items()))
    finish(True, f'PASS: {len(ids)} appearance ids, {loaded} types loaded ({summary}), {nulls} none; '
                 f'{t.frames} frame choices, {len(t.chosen)} frames, {drawn} shapes drawn; made.pak loaded {made}; '
                 f'{t.full_heap_users} appearances refused by the full heap; {t.heap_errors} heap damage reports '
                 f'matched; {time.time() - start:.0f}s')
