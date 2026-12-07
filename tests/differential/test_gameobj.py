"""The objects' base classes (docs/objects.md, "The objects"), against the original x86: BaseObject, GameObject and
BigGameObject called through their vtables, the watchers and ObjectEvent.

    .venv/bin/python tests/differential/test_gameobj.py [rounds]

Objects of both classes with random fields (the original's image beside the port's object), then random calls of
their virtual functions by slot, with random arguments: after each, the answer (ints, floats within a tolerance,
pointers by which object they name, vectors and frames) and every field compared. What the functions reach of the
world is stood in for on both sides and what they ask of it compared in order: the object map, the scenario map's lines of sight and fire (both points, and whether each object was out of
the way meanwhile), createObject and the object list (kill), the salvage let go (destroy), the file written (write). The contacts are the real PotentialContactManager on both sides
(contacts.py: 32 records in objectCache, made afresh each round), compared after each call field by field and record
by record; a contact's updateStatus is given no team here (test_teams.py's, with the teams).
Then the functions on a mission's map (Achilles, loaded on both sides as test_terrain.py loads it): the block and
vertex under an object, relativePosition's walk to a point, clearLineOfFire and restoreLineOfFire on the tile's
bits; onScreen against a camera; getCaptureBlocker on both sides' mech lists. Last the watchers (random watches,
frees, removes and restarts on a list of 200) and ObjectEvent's init and initCombat.

Not compared: GameObject::destroy's ObjectTypeManager::remove (MC1-53's, tested there) and a kill whose type is none
(the original reads two uninitialized words: docs/fixes.md).
"""
import ctypes
import math
import os
import random
import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32  # noqa: E402
from original import finish  # noqa: E402
from contacts import Contacts  # noqa: E402
from objtypes import OBJECT_CACHE  # noqa: E402
from terrain import GAME_MAP, HEAP_CTOR, HEAP_INIT, TURN, Fail, Terrains, bits, f32  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402

VT_GAME, VT_BIG = 0x0077c6f0, 0x0077c520
BIG_INIT = 0x0064eaa0
MAP_REMOVE, MAP_LOS, MAP_LOF, CREATE_OBJECT, DELETE = 0x006bb900, 0x006bac10, 0x006bae00, 0x0068dea0, 0x007602b2
FIND_CAMERA, FILE_WRITE, FILE_WRITE_BYTE, FILE_WRITE_LONG = 0x006b12f0, 0x006467a0, 0x006464a0, 0x006465b0
OW_WATCH, OW_REMOVE_ANY, OW_REMOVE, OW_RESTART = 0x00690c20, 0x00690c60, 0x00690cd0, 0x00690d20
WATCHER_FREE, WATCHER_SET = 0x00690d50, 0x00690d70
EVENT_INIT, EVENT_COMBAT = 0x0068e420, 0x0068e480
OBJECT_MAP, OBJECT_LIST = 0x00807fe0, 0x007e3718
CLAN_LIST, IS_LIST, CAPTURE_RANGE, CELL_ARRAY = 0x007e371c, 0x007e3720, 0x007dfe90, 0x007dd0dc
CAMERA_LIST, OBJECT_WATCHERS, MPWU, WUPM, UNIT_X = 0x007f0948, 0x007e3740, 0x007a1c20, 0x007a1c1c, 0x007d8f30

# The types' wrecks and explosions (kill's createObject: a type of each number in the port's type manager).
WRECKS, BLASTS = (3, 17), (5, 22)
CACHE_SIZE, CONTACTS = 0x100000, 32  # objectCache and its contact manager's records

I32, U32, U64, F, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_uint64, ctypes.c_float, ctypes.c_void_p, \
    ctypes.c_char_p
PU64, PU8 = ctypes.POINTER(U64), ctypes.POINTER(ctypes.c_uint8)
SIGNATURES = {
    'probe_go_new': ([I32, U32], P), 'probe_go_free': ([P], None), 'probe_go_set': ([P, S, PU64], None),
    'probe_go_get': ([P, ctypes.c_char_p, PU64], None), 'probe_go_call': ([P, I32, PU64, PU64], I32),
    'probe_go_type_new': ([I32, I32, F, I32], P), 'probe_go_type_extent': ([P], F),
    'probe_go_salvage_new': ([I32], P), 'probe_go_hooks': ([I32], None), 'probe_go_los_objects': ([P, P], None),
    'probe_go_log': ([PU64, I32], I32), 'probe_go_made': ([ctypes.POINTER(P), I32], I32),
    'probe_go_unhook': ([], None), 'probe_go_freed': ([ctypes.POINTER(P), I32], I32), 'probe_go_world': ([F, F, F, I32], None),
    'probe_go_kill_world': ([I32, ctypes.POINTER(I32), I32], None), 'probe_go_listed': ([ctypes.POINTER(P), I32], I32),
    'probe_go_mech_lists': ([P, P], None), 'probe_go_can_block': ([P, I32], None),
    'probe_go_can_block_clear': ([], None), 'probe_go_range': ([ctypes.c_float], None), 'probe_go_camera': ([I32, S], None),
    'probe_go_tile_word': ([I32, I32], U32), 'probe_go_set_tile_word': ([I32, I32, U32], None),
    'probe_go_cells': ([ctypes.POINTER(I32)], None), 'probe_go_set_cells': ([ctypes.POINTER(I32)], None),
    'probe_go_write': ([P, S], I32), 'probe_ow_reset': ([], None), 'probe_ow_op': ([I32, I32, P], I32),
    'probe_ow_state': ([ctypes.POINTER(ctypes.c_int64)], None),
    'probe_oe_run': ([I32, ctypes.c_char_p, I32, S, P, P], None),
}

# Each slot: its arguments (i int, f float, p pointer, v a vector by value, V by reference, F a frame by reference,
# 2 a vector_2d by reference, r an int by reference) and its answer (i, f, p, v3, v2 and fr by a hidden pointer).
SPEC = {
    0x00: ('p', 'i'), 0x04: ('', None), 0x08: ('', None), 0x10: ('', 'p'), 0x14: ('', 'i'), 0x18: ('', 'i'),
    0x1c: ('', None), 0x20: ('', 'p'), 0x24: ('p', 'i'), 0x28: ('i', 'v3'), 0x2c: ('', 'i'), 0x30: ('', 'i'),
    0x34: ('', 'i'), 0x38: ('i', None), 0x3c: ('i', None), 0x40: ('', None), 0x44: ('rr', None), 0x48: ('p', 'i'),
    0x4c: ('', 'i'), 0x50: ('piii', 'i'), 0x54: ('i', None), 0x58: ('ir', 'i'), 0x5c: ('pi', 'i'),
    0x60: ('iii', 'i'), 0x64: ('', None), 0x68: ('', 'p'), 0x6c: ('', 'v3'), 0x70: ('ffi', 'v3'),
    0x74: ('V', None), 0x78: ('22', None), 0x7c: ('', 'i'), 0x80: ('i', None), 0x84: ('', 'p'),
    0x88: ('p', None), 0x8c: ('i', 'i'), 0x90: ('ii', None), 0x94: ('i', 'i'), 0x98: ('i', 'i'),
    0x9c: ('ir', 'i'), 0xa0: ('', 'v3'), 0xa4: ('i', 'v2'), 0xa8: ('V', None), 0xac: ('', 'fr'),
    0xb0: ('F', None), 0xb4: ('', 'i'), 0xb8: ('', 'i'), 0xbc: ('', 'i'), 0xc0: ('', 'f'), 0xc4: ('f', None),
    0xc8: ('i', None), 0xcc: ('i', None), 0xd0: ('', 'i'), 0xd4: ('p', 'i'), 0xd8: ('V', 'f'), 0xdc: ('p', 'i'),
    0xe0: ('v', 'i'), 0xe4: ('p', 'i'), 0xe8: ('vi', 'f'), 0xec: ('v', 'f'), 0xf0: ('iiii', 'i'),
    0xf4: ('', 'i'), 0xf8: ('', 'i'), 0xfc: ('i', None), 0x100: ('', None), 0x104: ('', 'i'), 0x108: ('', 'f'),
    0x10c: ('f', None), 0x110: ('', 'p'), 0x114: ('', 'i'), 0x118: ('', 'i'), 0x11c: ('', 'i'),
    0x120: ('', 'i'), 0x124: ('', 'i'), 0x128: ('', 'i'), 0x12c: ('', 'i'), 0x130: ('', 'i'), 0x134: ('i', None),
    0x138: ('i', None), 0x13c: ('', None), 0x140: ('', None), 0x144: ('', 'i'), 0x148: ('f', None),
    0x14c: ('', 'f'), 0x150: ('f', None), 0x154: ('', 'f'), 0x158: ('p', None), 0x15c: ('', 'p'),
    0x160: ('f', None), 0x164: ('', 'f'), 0x168: ('p', None), 0x16c: ('', 'p'), 0x170: ('f', None),
    0x174: ('', 'i'), 0x178: ('f', None), 0x17c: ('f', None), 0x180: ('', 'f'), 0x184: ('p', None),
    0x188: ('', 'p'), 0x18c: ('', 'i'), 0x190: ('', 'i'), 0x194: ('i', 'p'), 0x198: ('', None),
    0x19c: ('', None), 0x1a0: ('', 'i'), 0x1a4: ('', 'i'), 0x1a8: ('i', None), 0x1ac: ('', 'i'),
    0x1b0: ('', 'f'), 0x1b4: ('f', 'i'), 0x1b8: ('', None), 0x1bc: ('', None), 0x1c0: ('', 'i'),
    0x1c4: ('p', 'i'), 0x1c8: ('i', 'i'), 0x1cc: ('p', 'i'),
}
BIG_ONLY = (0x1c4, 0x1c8, 0x1cc)
# The slots that reach the world (tested on their own below); the rest run at random.
WORLD = (0x08, 0x14, 0x44, 0x4c, 0x70, 0xd4, 0xdc, 0xe0, 0xe4, 0x194, 0x198, 0x19c)
TEAM_SLOTS = (0x8c, 0x90, 0x94, 0x98, 0x9c, 0x1c8)  # a team id, which asserts when negative
# The image: the pointer fields (port order) and the float fields.
POINTERS = (0x14, 0x3c, 0x40, 0x44, 0x4c, 0x6c, 0x10)
FLOATS = (0x18, 0x1c, 0x20, 0x38, 0x48, 0x50, 0x54, 0x58, 0x64, 0x68, 0x7c)


def close(a, c, rel=1e-5):
    return a == c or (math.isnan(a) and math.isnan(c)) or abs(a - c) <= rel * max(1.0, abs(a))


class Objects(Terrains):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o, p = self.o, self.probe
        self.spec, self.slot_call = SPEC, p.probe_go_call  # a subclass's slots (test_mover.py's) replace them
        self.o2p, self.p2o, self.big, self.fakes = {0: 0}, {0: 0}, {}, 0
        self.lazy_pairs = set()  # the originals port_image paired as the call made them
        self.freed = set()  # the port's blocks given back since they were paired
        self.log, self.made_orig, self.deleted, self.written = [], [], [], bytearray()
        self.line_answer, self.los_objects, self.camera = 1, (None, None), 0
        self.found = self.shown = 0  # capture blockers found, objects on the screen
        # The world's globals the functions read: the unit vectors, the object map (stood in for), the object list.
        o.write(UNIT_X, struct.pack('<12f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0))
        o.u32(OBJECT_MAP, 0x0e000100)
        self.queue = o.alloc(0x10)
        self.node = o.alloc(0x20)
        o.u32(self.queue, self.node)
        o.u32(OBJECT_LIST, self.queue)
        o.u32(CAMERA_LIST, 0x0e000200)

        o.stub_function(MAP_REMOVE, lambda o: self.log.append((5, o.arg(0))), 4)
        o.stub_function(MAP_LOS, lambda o: self.line(o, 6), 24)
        o.stub_function(MAP_LOF, lambda o: self.line(o, 7), 24)
        o.stub_function(CREATE_OBJECT, self.create)
        # Global delete is stubbed already (Terrains): its stand-in replaced, not hooked twice.
        delete_was = o.stubs[DELETE][0]
        o.stubs[DELETE] = (lambda o: self.deleted.append(o.arg(0)) or delete_was(o), 0)
        o.stub_function(FIND_CAMERA, lambda o: self.camera if s32(o.arg(0)) == 1 else 0, 4)
        o.stub_function(FILE_WRITE, lambda o: self.written.extend(o.read(o.arg(0), o.arg(1))) or o.arg(1), 8)
        o.stub_function(FILE_WRITE_BYTE, lambda o: self.written.append(o.arg(0) & 0xff) or 1, 4)
        o.stub_function(FILE_WRITE_LONG, lambda o: self.written.extend(struct.pack('<I', o.arg(0))) or 4, 4)
        # objectCache after systemHeap on both sides, and the contact manager in it (the map's heaps come after).
        self.cache_orig = o.alloc(0x40)
        self.call(HEAP_CTOR, ecx=self.cache_orig)
        address = self.next_reserve
        a = self.call(HEAP_INIT, ecx=self.cache_orig, args=(CACHE_SIZE, 0))
        self.cache_port = p.probe_heap_new()
        self.check('objectCache init', a, p.probe_heap_init(self.cache_port, address, CACHE_SIZE, None))
        o.u32(OBJECT_CACHE, self.cache_orig)
        p.probe_set_heaps(self.sys_port, self.cache_port)
        self.contacts = Contacts(self, CONTACTS, owner_of=lambda a: self.o2p.get(a))
        self.pair_contacts()
        self.after_setup = (self.next_reserve,)
        self.system_heaps = self.system_heap_fields()

    # Stand-ins.
    def line(self, o, kind):
        a, b = self.los_objects
        self.log.append((kind,) + tuple(o.arg(k) for k in range(6)) + (self.use_me(a), self.use_me(b)))
        return self.line_answer

    def use_me(self, addr):
        if addr is None:
            return -1
        return (self.o.read(addr + 0x5c, 1)[0] & 4) >> 2 if self.big[addr] else 0

    def create(self, o):
        made = self.made_orig.pop(0)
        self.log.append((9, s32(o.arg(0)), made))
        return made

    # Pointers: each original address beside the port's.
    def drain_freed(self):
        """The addresses the port gave back since the last look (the probe's heapObjectFreed log)."""
        out = (P * 4096)()
        n = self.probe.probe_go_freed(out, 4096)
        self.freed.update(out[i] or 0 for i in range(min(n, 4096)))

    def pair(self, orig, port):
        self.o2p[orig], self.p2o[port] = port, orig

    def unpair_lazy(self, orig):
        port = self.o2p.pop(orig, None)
        if port is not None:
            self.p2o.pop(port, None)
        self.lazy_pairs.discard(orig)

    def fake(self):
        self.fakes += 1
        orig, port = 0x0f000000 + 16 * self.fakes, 0x500000000000 + 16 * self.fakes
        self.pair(orig, port)
        return orig

    def to_orig(self, port, what):
        if port not in self.p2o:
            raise Fail(f'{what}: the port names {port:#x}, no object of the test\'s')
        return self.p2o[port]

    # Objects.
    def new_object(self, big):
        o, p = self.o, self.probe
        addr = o.alloc(0x200)
        o.write(addr, bytes(0x200))
        o.u32(addr, VT_BIG if big else VT_GAME)
        port = p.probe_go_new(big if big == 2 else (1 if big else 0), addr)
        self.pair(addr, port)
        self.big[addr] = big
        o.write(addr + 4, self.port_image(addr)[4:])
        return addr

    def new_type(self, rng):
        o, p = self.o, self.probe
        destroyed, explosion = rng.choice((-1,) + WRECKS), rng.choice((-1,) + BLASTS)
        extent, alignment = f32(rng.uniform(0, 200)), rng.choice((-1, 0, 1, 2))
        addr = o.alloc(0x80)
        o.write(addr, bytes(0x80))
        o.write(addr + 0x10, struct.pack('<iif', destroyed, explosion, 0) + struct.pack('<f', extent))
        o.write(addr + 0x10, struct.pack('<ii', destroyed, explosion))
        o.write(addr + 0x20, struct.pack('<f', extent))
        o.write(addr + 0x2c, struct.pack('<i', alignment))
        self.pair(addr, p.probe_go_type_new(destroyed, explosion, extent, alignment))
        return addr

    # Contacts: the manager's records (each original's paired with the port's), one added (owned by an object or no
    # one) and its teams' views (+0x08 to +0x10) set at random.
    def pair_contacts(self):
        for i in range(self.contacts.count):
            self.pair(*self.contacts.record(i))

    def reset_contacts(self, what):
        self.contacts.reset(what)
        self.pair_contacts()

    def new_contact(self, rng, owner=0):
        a, c = self.contacts.add(rng.randrange(3), owner, self.o2p[owner] or None, rng.choice((1, 2, 3)))
        if self.o2p.get(a) != c:
            raise Fail(f'new contact: the original added {a:#x}, the port {c}')
        self.contacts.write(a, 8, bytes(rng.randrange(3) for _ in range(9)))
        return a

    def size(self, addr):
        return 0x84 if self.big[addr] else 0x38

    def set_image(self, addr, img, ptrs):
        """The object's fields (img: its 0x84 bytes, the pointers apart, in POINTERS' order) on both sides."""
        o, p = self.o, self.probe
        img = bytearray(img[:self.size(addr)])
        for off, v in zip(POINTERS, ptrs):
            if off < len(img):
                struct.pack_into('<I', img, off, v)
        o.write(addr + 4, img[4:])
        port = (U64 * 7)(*[self.o2p[v] for v in ptrs])
        p.probe_go_set(self.o2p[addr], bytes(img).ljust(0x84, b'\0'), port)

    def port_image(self, addr):
        buf = ctypes.create_string_buffer(0x84)
        ptrs = (U64 * 7)()
        self.probe.probe_go_get(self.o2p[addr], buf, ptrs)
        img = bytearray(buf.raw)
        self.drain_freed()
        for off, v in zip(POINTERS, ptrs):
            if off < 0x84:
                orig = self.p2o.get(v)
                if orig is not None and orig in self.lazy_pairs and v in self.freed and self.o.r32(addr + off) != orig:
                    # (a block the port freed and made again at this address: its old pairing is not this one's)
                    self.unpair_lazy(orig)
                    orig = None
                if orig is None:  # one the call just made (a contact): paired with the original's new one
                    orig = self.o.r32(addr + off)
                    if orig in self.o2p:
                        raise Fail(f'+{off:#x}: the port made {v:#x}, the original names {orig:#x}')
                    self.pair(orig, v)
                    self.lazy_pairs.add(orig)
                    self.freed.discard(v)
                struct.pack_into('<I', img, off, orig)
        return bytes(img[:self.size(addr)])

    def compare_image(self, addr, what, masks=()):
        orig = bytearray(self.o.read(addr, self.size(addr)))
        port = bytearray(self.port_image(addr))
        for off in range(4, self.size(addr), 4):
            if off in masks:
                continue
            a, c = orig[off:off + 4], port[off:off + 4]
            if off in FLOATS:
                fa, fc = struct.unpack('<f', a)[0], struct.unpack('<f', c)[0]
                if not close(fa, fc):
                    raise Fail(f'{what}: +{off:#x} original {fa!r}, port {fc!r}')
            elif off == 0x5c and self.big[addr]:
                if a[0] != c[0]:
                    raise Fail(f'{what}: the flags +0x5c original {a[0]:#x}, port {c[0]:#x}')
            elif a != c:
                raise Fail(f'{what}: +{off:#x} original {a.hex()}, port {c.hex()}')

    def random_image(self, rng, addr, pool, types, contacts):
        img = bytearray(0x84)
        cls = rng.choice((2, 2, 3, 4, 8, 9, 10, 0x10, 0x1b, rng.randrange(-5, 40)))
        struct.pack_into('<iii', img, 4, cls, rng.randrange(-3, 9), rng.randrange(-1, 500))
        for off in FLOATS:
            struct.pack_into('<f', img, off, f32(rng.uniform(-3000, 3000)))
        struct.pack_into('<f', img, 0x38, f32(rng.choice((35, 55, 75, rng.uniform(5, 110)))))
        struct.pack_into('<f', img, 0x48, f32(rng.uniform(0, 100)))
        struct.pack_into('<iii', img, 0x24, rng.randrange(-5, 5), rng.randrange(2), rng.randrange(-5, 5))
        struct.pack_into('<ii', img, 0x30, rng.randrange(4), rng.choice((-1, 0, 1, 2)))
        img[0x5c] = rng.randrange(256)
        struct.pack_into('<i', img, 0x60, rng.randrange(-10, 1000))
        struct.pack_into('<iii', img, 0x70, rng.randrange(-50, 500), rng.randrange(-50, 500), rng.randrange(-9, 9))
        struct.pack_into('<i', img, 0x80, rng.randrange(0, 6))
        ptrs = [rng.choice(types), rng.choice(pool), rng.choice(pool), rng.choice(contacts), rng.choice(pool), 0,
                rng.choice(pool)]
        self.set_image(addr, img, ptrs)

    # Calls.
    def vcall(self, addr, slot, args, what):
        """The slot's function on both sides with these arguments (python values: ints, floats, original
        pointers, tuples for vectors); compared: its answer, what a reference argument got."""
        o, p = self.o, self.probe
        kinds, ret = self.spec[slot]
        stack, words, refs = [], [], []
        for k, a in zip(kinds, args):
            if k == 'i':
                stack.append(a & 0xffffffff), words.append(a & 0xffffffff)
            elif k == 'f':
                stack.append(bits(a)), words.append(bits(a))
            elif k == 'p':
                stack.append(a), words.append(self.o2p[a])
            elif k == 'v':
                stack += [bits(x) for x in a]
                words += [bits(x) for x in a]
            elif k in 'VF2':
                m = o.alloc(4 * len(a))
                o.write(m, struct.pack(f'<{len(a)}f', *a))
                stack.append(m)
                words += [bits(x) for x in a]
            elif k == 'r':
                m = o.alloc(4)
                o.u32(m, a)
                stack.append(m), words.append(a & 0xffffffff), refs.append(m)
        hidden = {'v3': 12, 'v2': 8, 'fr': 36}.get(ret)
        if hidden:
            h = o.alloc(hidden)
            o.write(h, b'\xcd' * hidden)
            stack.insert(0, h)
        func = o.r32(o.r32(addr) + slot)
        try:
            eax = o.call(func, ecx=addr, stack_args=tuple(stack))
        except Exception as e:
            eip = o.uc.reg_read(UC_X86_REG_EIP)
            raise Fail(f'{what}: slot {slot:#x}{tuple(args)}: the original stopped at {eip:#x}: {e}') from e
        st0 = f32(o.st0()) if ret == 'f' else None
        out = (U64 * 16)()
        if not self.slot_call(self.o2p[addr], slot, (U64 * 16)(*words), out):
            raise Fail(f'{what}: the probe has no slot {slot:#x}')
        where = f'{what}: slot {slot:#x}{tuple(args)}'
        first = 0
        if ret == 'i':
            if s32(eax) != s32(out[0]):
                raise Fail(f'{where}: original {s32(eax)}, port {s32(out[0])}')
            first = 1
        elif ret == 'f':
            c = struct.unpack('<f', struct.pack('<I', out[0] & 0xffffffff))[0]
            if not close(st0, c, 1e-4):
                raise Fail(f'{where}: original {st0!r}, port {c!r}')
            first = 1
        elif ret == 'p':
            if eax != self.to_orig(out[0], where):
                raise Fail(f'{where}: original {eax:#x}, port names {self.to_orig(out[0], where):#x}')
            first = 1
        elif ret == 'o':  # a field's address: its offset in the object
            if eax - addr != out[0]:
                raise Fail(f'{where}: original +{eax - addr:#x}, port +{out[0]:#x}')
            first = 1
        elif ret == 's':  # a text: its first 8 bytes
            a, c = o.read(eax, 8).split(b'\0')[0], struct.pack('<Q', out[0]).split(b'\0')[0]
            if a != c:
                raise Fail(f'{where}: original {a!r}, port {c!r}')
            first = 1
        elif hidden:
            n = hidden // 4
            a = struct.unpack(f'<{n}f', o.read(h, hidden))
            c = [struct.unpack('<f', struct.pack('<I', w & 0xffffffff))[0] for w in out[:n]]
            if not all(close(x, y, 1e-4) for x, y in zip(a, c)):
                raise Fail(f'{where}: original {a}, port {tuple(c)}')
        for k, m in enumerate(refs):
            a, c = s32(o.r32(m)), s32(out[first + k])
            if a != c:
                raise Fail(f'{where}: reference {k} original {a}, port {c}')
        return eax, st0

    def port_log(self):
        out = (U64 * 4096)()
        n = self.probe.probe_go_log(out, 4096)
        words, entries, i = list(out[:n]), [], 0
        while i < n:
            k = words[i]
            entries.append(words[i + 1:i + 1 + k])
            i += 1 + k
        return entries

    def compare_log(self, what):
        orig, port = self.log, self.port_log()
        self.log = []
        if len(orig) != len(port):
            raise Fail(f'{what}: the world asked {[e[0] for e in orig]} (original), {[e[0] for e in port]} (port)')
        for a, c in zip(orig, port):
            kind = a[0]
            c = self.port_entry(a, c, what)
            if kind == 5:
                c = (5, self.to_orig(c[1], what))
            elif kind in (6, 7):
                fa = [struct.unpack('<f', struct.pack('<I', x))[0] for x in a[1:7]]
                fc = [struct.unpack('<f', struct.pack('<I', x & 0xffffffff))[0] for x in c[1:7]]
                if not all(close(x, y) for x, y in zip(fa, fc)) or list(a[7:]) != [s32(x) for x in c[7:]]:
                    raise Fail(f'{what}: line {kind}: original {fa} {a[7:]}, port {fc} {[s32(x) for x in c[7:]]}')
                continue
            elif kind == 9:
                if c[2] not in self.p2o:
                    self.pair(a[2], c[2])
                    self.big[a[2]] = True
                c = (9, s32(c[1]), self.to_orig(c[2], what))
            if tuple(a) != tuple(c):
                raise Fail(f'{what}: the world asked {a} (original), {c} (port)')

    def port_entry(self, a, c, what):
        """A subclass's own log entries, the port's turned to the original's terms (here: none)."""
        return c

    # The parts.
    def random_args(self, rng, slot, addr, pool, types, contacts, objects):
        kinds = self.spec[slot][0]
        args = []
        for k in kinds:
            if k == 'i':
                args.append(rng.randrange(3) if slot in TEAM_SLOTS else rng.choice(
                    (0, 1, 2, -1, rng.randrange(-100, 100), rng.randrange(1 << 31))))
            elif k == 'f':
                args.append(f32(rng.uniform(-500, 500)))
            elif k == 'p':
                if slot == 0x00:
                    args.append(rng.choice(types))
                elif slot == 0x184:
                    args.append(0)  # salvage: let go only by destroy, tested apart
                elif slot in (0x158,):
                    args.append(rng.choice(objects + [0]))
                elif slot == 0x88:
                    args.append(0)  # updateContactStatus: no team (the teams are test_teams.py's)
                else:
                    args.append(rng.choice(pool))
            elif k == 'v':
                args.append(tuple(f32(rng.uniform(-3000, 3000)) for _ in range(3)))
            elif k == 'V':
                args.append(tuple(f32(rng.uniform(-3000, 3000)) for _ in range(3)))
            elif k == 'F':
                args.append(tuple(f32(rng.uniform(-1, 1)) for _ in range(9)))
            elif k == '2':
                args.append(tuple(f32(rng.uniform(-3000, 3000)) for _ in range(2)))
            elif k == 'r':
                args.append(rng.randrange(-5, 50))
        # relFacingTo: sometimes straight along an axis or onto the object itself.
        if slot in (0xe8, 0xec) and rng.random() < 0.2:
            x, y = struct.unpack('<2f', self.o.read(addr + 0x18, 8))
            dx, dy = rng.choice(((0, 0), (0, 100), (100, 0), (0, -100), (-100, 0), (50, 50)))
            args[0] = (f32(x + dx), f32(y + dy), f32(0))
        if slot in (0xe8, 0xec) and rng.random() < 0.15:  # (a NaN goal: x87 unordered compares, MC1-180)
            g = list(args[0])
            g[rng.randrange(2)] = float('nan')
            args[0] = tuple(g)
        return args

    def random_calls(self, rng, rounds):
        o, p = self.o, self.probe
        p.probe_go_hooks(1)
        pool = [0] + [self.fake() for _ in range(6)]
        count = 0
        for r in range(rounds):
            for big in (False, True):
                self.reset_contacts(f'round {r}')
                types = [self.new_type(rng) for _ in range(2)]
                contacts = [0, self.new_contact(rng)]
                addr = self.new_object(big)
                objects = [addr, self.new_object(True)]
                for a in objects:
                    self.random_image(rng, a, pool, types, contacts)
                mpwu = f32(rng.choice((1.0, 0.5, rng.uniform(0.1, 4))))
                o.write(MPWU, struct.pack('<f', mpwu))
                p.probe_go_world(mpwu, f32(1 / mpwu), 0.0, 0)
                slots = [s for s in SPEC if s not in WORLD and (big or s not in BIG_ONLY)]
                for step in range(40):
                    slot = rng.choice(slots)
                    if slot in (0x108, 0x10c) and o.r32(addr + 0x14) == 0:
                        continue  # the extent radius is the type's: none after init() (both read through null)
                    if big and slot == 0x1bc and s32(o.r32(addr + 0x80)) <= 0:
                        continue  # asserts
                    if big and slot == 0x90 and o.r32(addr + 0x44) == 0:
                        continue  # asserts
                    what = f'round {r} {"BigGameObject" if big else "GameObject"} step {step}'
                    self.vcall(addr, slot, self.random_args(rng, slot, addr, pool, types, contacts, objects), what)
                    self.compare_image(addr, f'{what} after slot {slot:#x}')
                    self.compare_log(f'{what} slot {slot:#x}')
                    self.contacts.compare(f'{what} after slot {slot:#x}')
                    if self.asserts:
                        raise Fail(f'{what}: the original asserted {self.asserts}')
                    for t in types:
                        a = struct.unpack('<f', o.read(t + 0x20, 4))[0]
                        if not close(a, p.probe_go_type_extent(self.o2p[t])):
                            raise Fail(f'{what}: the type\'s extent radius')
                    count += 1
        return count

    def lines(self, rng, rounds):
        """lineOfSight (to an object, to a point) and lineOfFire: the map's question and the objects' flags."""
        o, p = self.o, self.probe
        count = 0
        for r in range(rounds):
            a, b = self.new_object(rng.random() < 0.8), self.new_object(rng.random() < 0.8)
            for x in (a, b):
                self.random_image(rng, x, [0], [self.new_type(rng)], [0])
            wupm = f32(rng.choice((1.0, 2.0, rng.uniform(0.1, 4))))
            o.write(WUPM, struct.pack('<f', wupm))
            p.probe_go_world(f32(1 / wupm), wupm, 0.0, 0)
            self.line_answer = rng.randrange(2)
            p.probe_go_hooks(self.line_answer)
            for slot, arg in ((0xdc, b), (0xe4, b), (0xe0, tuple(f32(rng.uniform(-2000, 2000)) for _ in range(3)))):
                pair = (a, b) if slot != 0xe0 else (a, None)
                self.los_objects = pair
                p.probe_go_los_objects(self.o2p[a], self.o2p[b] if pair[1] else None)
                self.vcall(a, slot, [arg], f'line round {r}')
                self.compare_log(f'line round {r} slot {slot:#x}')
                for x in (a, b):
                    self.compare_image(x, f'line round {r} slot {slot:#x}')
                count += 1
        return count

    def kills(self, rng, rounds):
        """kill: the explosion and the destroyed object made (the real createObject on the port's side, its
        types' createInstance stood in for), placed, moving and facing, put on objectList's first list."""
        o, p = self.o, self.probe
        count = 0
        p.probe_go_hooks(1)
        numbers = WRECKS + BLASTS
        p.probe_go_kill_world(1, (I32 * len(numbers))(*numbers), len(numbers))
        try:
            count = self.kill_rounds(rng, rounds)
        finally:
            p.probe_go_kill_world(0, None, 0)
        return count

    def kill_rounds(self, rng, rounds):
        o, p = self.o, self.probe
        count = 0
        for r in range(rounds):
            addr = self.new_object(True)
            self.random_image(rng, addr, [0], [self.new_type(rng)], [0])
            # The objects createObject gives the original, made and init()ed beforehand.
            self.made_orig = []
            for _ in range(2):
                m = o.alloc(0x200)
                o.write(m, bytes(0x200))
                o.u32(m, VT_BIG)
                o.call(BIG_INIT, ecx=m)
                self.made_orig.append(m)
            o.write(self.node, bytes(0x20))
            self.vcall(addr, 0x14, [], f'kill {r}')
            made = [e[2] for e in self.log if e[0] == 9]
            self.compare_log(f'kill {r}')
            out = (P * 8)()
            listed_port = [out[i] or 0 for i in range(min(p.probe_go_listed(out, 8), 8))]
            listed, x = [], o.r32(self.node + 0xc)
            while x:
                listed.append(x)
                x = o.r32(x + 0x10)
            if listed != made or [self.to_orig(x, f'kill {r}') for x in listed_port] != listed:
                raise Fail(f'kill {r}: the original listed {listed} (made {made}), the port {listed_port}')
            for m in made:
                self.compare_image(m, f'kill {r}: a made object', masks=(0x10,))
            count += 1
        return count

    def destroys(self, rng, rounds):
        """BigGameObject::destroy: the salvage let go, the contact and the map's place taken away."""
        o, p = self.o, self.probe
        p.probe_go_hooks(1)
        for r in range(rounds):
            self.reset_contacts(f'destroy {r}')
            addr = self.new_object(True)
            self.random_image(rng, addr, [0, self.fake()], [self.new_type(rng)], [0, self.new_contact(rng, addr)])
            n = rng.randrange(4)
            first = 0
            for _ in range(n):
                item = o.alloc(8)
                o.write(item, struct.pack('<II', 0, first))
                first = item
            port = p.probe_go_salvage_new(n)
            self.pair(first, port or 0) if first else None
            o.u32(addr + 0x6c, first)
            img = bytearray(self.port_image(addr))
            ptrs = (U64 * 7)()
            buf = ctypes.create_string_buffer(0x84)
            p.probe_go_get(self.o2p[addr], buf, ptrs)
            ptrs[5] = port or 0
            p.probe_go_set(self.o2p[addr], buf.raw, ptrs)
            self.deleted = []
            self.vcall(addr, 0x08, [], f'destroy {r}')
            if len(self.deleted) != n:
                raise Fail(f'destroy {r}: the original let go {len(self.deleted)} of {n} salvage items')
            self.compare_log(f'destroy {r}')
            self.compare_image(addr, f'destroy {r}')
            self.contacts.compare(f'destroy {r}')
        return rounds

    def writes(self, rng, rounds):
        o, p = self.o, self.probe
        folder = Path(tempfile.mkdtemp(prefix='mcg-gameobj-'))
        try:
            for r in range(rounds):
                addr = self.new_object(True)
                self.random_image(rng, addr, [0], [self.new_type(rng)], [0])
                self.written = bytearray()
                f = self.fake()
                func = o.r32(o.r32(addr) + 0xd4)
                a = s32(o.call(func, ecx=addr, stack_args=(f,)))
                path = folder / f'w{r}.bin'
                c = p.probe_go_write(self.o2p[addr], str(path).encode())
                if a != c or bytes(self.written) != path.read_bytes():
                    raise Fail(f'write {r}: original {a} {bytes(self.written).hex()}, port {c} '
                               f'{path.read_bytes().hex()}')
                path.unlink()
        finally:
            for f in folder.iterdir():
                f.unlink()
            folder.rmdir()
        return rounds

    def capture(self, rng, rounds):
        """getCaptureBlocker on both mech lists: classes, Marines, the +0x119 byte, range and state."""
        o, p = self.o, self.probe
        count = 0
        for r in range(rounds):
            heads = []
            p.probe_go_can_block_clear()
            for lst in (CLAN_LIST, IS_LIST):
                movers = [self.new_object(2) for _ in range(rng.randrange(0, 6))]
                for m in movers:
                    self.random_image(rng, m, [0], [self.new_type(rng)], [0])
                    x, y = (f32(rng.uniform(-300, 300)) for _ in range(2))
                    o.write(m + 0x18, struct.pack('<2f', x, y))
                    o.write(m + 0x5c, bytes([rng.randrange(16)]))
                    o.u32(m + 0x30, rng.choice((0, 0, 1, 2)))
                    can = rng.choice((0, 1, 1, 7))
                    o.write(m + 0x119, bytes([can]))
                    p.probe_go_can_block(self.o2p[m], can)
                for k, m in enumerate(movers):
                    o.u32(m + 0x10, movers[k + 1] if k + 1 < len(movers) else 0)
                for m in movers:  # the port's from the original's image
                    buf = (ctypes.c_char * 0x84).from_buffer_copy(o.read(m, 0x84))
                    ptrs = (U64 * 7)(*[self.o2p[o.r32(m + off)] for off in POINTERS])
                    p.probe_go_set(self.o2p[m], bytes(buf), ptrs)
                node = o.alloc(0x20)
                o.write(node, bytes(0x20))
                o.u32(node + 0xc, movers[0] if movers else 0)
                o.u32(lst, node)
                heads.append(self.o2p[movers[0]] if movers else None)
            p.probe_go_mech_lists(*heads)
            rng_range = f32(rng.uniform(0, 400))
            mpwu = f32(rng.choice((1.0, 0.5)))
            o.write(CAPTURE_RANGE, struct.pack('<f', rng_range))
            o.write(MPWU, struct.pack('<f', mpwu))
            p.probe_go_world(mpwu, f32(1 / mpwu), rng_range, 0)
            me = self.new_object(rng.random() < 0.8)
            self.random_image(rng, me, [0], [self.new_type(rng)], [0])
            o.write(me + 0x18, struct.pack('<2f', *(f32(rng.uniform(-200, 200)) for _ in range(2))))
            p.probe_go_set(self.o2p[me], o.read(me, 0x84).ljust(0x84, b'\0'),
                           (U64 * 7)(*[self.o2p[o.r32(me + off)] if off < self.size(me) else 0 for off in POINTERS]))
            for side in (1, 0, 2):
                found, _ = self.vcall(me, 0x194, [side], f'capture {r}')
                self.found += found != 0
                count += 1
        return count

    def screens(self, rng, rounds):
        o, p = self.o, self.probe
        cam = o.alloc(0x100)
        for r in range(rounds):
            w = bytearray(0x100)
            struct.pack_into('<6f', w, 0x0c, f32(math.sin(0.5236)), f32(math.cos(0.5236)), 640, 480, 320, 240)
            if rng.random() < 0.5:
                struct.pack_into('<6f', w, 0x0c, *(f32(rng.uniform(-1, 1)) for _ in range(2)),
                                 *(f32(rng.uniform(1, 1000)) for _ in range(4)))
            struct.pack_into('<3f', w, 0xbc, *(f32(rng.uniform(-2000, 2000)) for _ in range(3)))
            struct.pack_into('<i', w, 0xd8, rng.choice((0, 1, 1, 1)))
            struct.pack_into('<i', w, 0xe0, rng.choice((1, 100)))
            o.write(cam, w)
            present = rng.random() < 0.9
            self.camera = cam if present else 0
            p.probe_go_camera(1 if present else 0, bytes(w))
            turn = rng.randrange(1, 100000)
            o.u32(TURN, turn)
            p.probe_go_world(1.0, 1.0, 0.0, turn)
            addr = self.new_object(rng.random() < 0.9)
            self.random_image(rng, addr, [0], [self.new_type(rng)], [0])
            # Near the camera, so many are on the screen.
            cx, cy = struct.unpack('<2f', bytes(w[0xbc:0xc4]))
            pos = (f32(cx + rng.uniform(-900, 900)), f32(cy + rng.uniform(-900, 900)), f32(rng.uniform(-100, 300)))
            img = bytearray(o.read(addr, 0x84).ljust(0x84, b'\0'))
            struct.pack_into('<3f', img, 0x18, *pos)
            self.set_image(addr, img, [o.r32(addr + off) if off < self.size(addr) else 0 for off in POINTERS])
            on, _ = self.vcall(addr, 0x4c, [], f'onScreen {r}')
            self.shown += on != 0
            self.compare_image(addr, f'onScreen {r}')
        return rounds

    def on_map(self, rng, name, rounds):
        """The block and vertex, relativePosition's walk, the line-of-fire bits: at points on the loaded map."""
        o, p = self.o, self.probe
        h, m = self.half(), self.mpv()
        gamemap = o.r32(GAME_MAP)
        tiles, width = o.r32(gamemap), s32(o.r32(gamemap + 8))
        count = 0
        for r in range(rounds):
            addr = self.new_object(True)
            self.random_image(rng, addr, [0], [self.new_type(rng)], [0])
            wupm = f32(rng.choice((1.0, 0.5, 2.0)))
            o.write(WUPM, struct.pack('<f', wupm))
            p.probe_go_world(f32(1 / wupm), wupm, 0.0, 0)
            x, y = f32(rng.uniform(-h * 0.8, h * 0.8)), f32(rng.uniform(-h * 0.8, h * 0.8))
            o.write(addr + 0x18, struct.pack('<3f', x, y, 0))
            img = bytearray(o.read(addr, 0x84))
            self.set_image(addr, img, [o.r32(addr + off) for off in POINTERS])
            where = f'{name} at ({x!r}, {y!r})'
            self.vcall(addr, 0x44, [rng.randrange(9), rng.randrange(9)], f'{where}: getBlockAndVertexNumber')
            # relativePosition: its end on the map.
            for _ in range(4):
                angle, dist = f32(rng.uniform(-math.pi, math.pi)), f32(rng.uniform(0, h * 0.15 / wupm))
                flags = rng.choice((0, 2, 1, 3))
                self.vcall(addr, 0x70, [angle, dist, flags], f'{where}: relativePosition')
                count += 1
            # The line-of-fire bits: the tile's word set at random first (then put back), cleared and restored.
            pos = (I32 * 8)()
            p.probe_smap_positions(x, y, 0.0, pos)
            row, col = pos[0], pos[1]
            tile = tiles + 8 * (width * row + col)
            saved = o.r32(tile)
            word = rng.randrange(1 << 32)
            o.u32(tile, word)
            p.probe_go_set_tile_word(row, col, word)
            cells = [rng.randrange(4) for _ in range(9)]
            o.write(CELL_ARRAY, struct.pack('<9i', *cells))
            p.probe_go_set_cells((I32 * 9)(*cells))
            for slot in (0x198, 0x19c, 0x198):
                self.vcall(addr, slot, [], f'{where}')
                a, c = o.r32(tile), p.probe_go_tile_word(row, col)
                ca, cc = list(struct.unpack('<9i', o.read(CELL_ARRAY, 36))), (I32 * 9)()
                p.probe_go_cells(cc)
                if a != c or ca != list(cc):
                    raise Fail(f'{where}: slot {slot:#x}: the tile word original {a:#x} port {c:#x}, the cells '
                               f'original {ca} port {list(cc)}')
                if word != a and slot == 0x19c and o.r32(tile) != word and False:
                    pass
            o.u32(tile, saved)
            p.probe_go_set_tile_word(row, col, saved)
            if self.asserts:
                raise Fail(f'{where}: the original asserted {self.asserts}')
        return count

    def watchers(self, rng, rounds):
        """The watcher list: watches set and freed, an object's watches removed, one watch removed, restarts."""
        o, p = self.o, self.probe
        lst, arr, slots = o.alloc(0x10), o.alloc(800), o.alloc(64 * 4)
        objects = [self.fake() for _ in range(8)]
        count = 0
        for r in range(rounds):
            o.write(lst, struct.pack('<iiI', 0, 200, arr))
            o.write(arr, bytes(800))
            o.write(slots, bytes(256))
            o.u32(OBJECT_WATCHERS, lst)
            p.probe_ow_reset()
            for step in range(rng.randrange(10, 300)):
                op = rng.choice((0, 0, 0, 1, 2, 3, 4) if step % 97 else (4,))
                slot, obj = rng.randrange(64), rng.choice(objects + [0])
                if op == 0:
                    if s32(o.r32(lst)) >= 199:
                        op = 4  # the 201st watch is Fatal
                    else:
                        o.call(WATCHER_SET, ecx=slots + 4 * slot, stack_args=(obj,))
                if op == 1:
                    o.call(WATCHER_FREE, ecx=slots + 4 * slot)
                a = 0
                if op == 2:
                    a = s32(o.call(OW_REMOVE_ANY, ecx=lst, stack_args=(obj,)))
                elif op == 3:
                    a = s32(o.call(OW_REMOVE, ecx=lst, stack_args=(slots + 4 * slot,)))
                elif op == 4:
                    o.call(OW_RESTART, ecx=lst)
                c = p.probe_ow_op(op, slot, self.o2p[obj])
                if a != c:
                    raise Fail(f'watchers {r} step {step} op {op}: original {a}, port {c}')
                state = (ctypes.c_int64 * 265)()
                p.probe_ow_state(state)
                n = s32(o.r32(lst))
                entries = []
                for i in range(200):
                    w = o.r32(arr + 4 * i)
                    entries.append(-2 if w == 0 else (w - slots) // 4 if slots <= w < slots + 256 else -1)
                held = [self.o2p[o.r32(slots + 4 * s)] for s in range(64)]
                if n != state[0] or entries[:n] != list(state[1:1 + n]) or held != [v & (2 ** 64 - 1) for v in
                                                                                     state[201:265]]:
                    raise Fail(f'watchers {r} step {step} op {op}: original {n} {entries[:n]}, port {state[0]} '
                               f'{list(state[1:1 + state[0]])}')
                count += 1
        return count

    def events(self, rng, rounds):
        o, p = self.o, self.probe
        a, b = self.new_object(True), self.new_object(False)
        for x in (a, b):
            self.random_image(rng, x, [0], [self.new_type(rng)], [0])
        for r in range(rounds):
            img = bytes(rng.randrange(256) for _ in range(0x58))
            ev = bytearray(rng.randrange(256) for _ in range(0x28))
            ev[0xf] = 0  # padding (the port's aEvent keeps none)
            op = rng.randrange(2)
            e = o.alloc(0x60)
            o.write(e, img)
            value = rng.randrange(-1000, 1000)
            have = rng.random() < 0.7
            if op == 0:
                evp = o.alloc(0x28) if have else 0
                if have:
                    o.write(evp, ev)
                o.call(EVENT_INIT, ecx=e, stack_args=(value & 0xffffffff, evp))
            else:
                att, tgt = rng.choice((a, b, 0)), rng.choice((a, b, 0))
                o.call(EVENT_COMBAT, ecx=e, stack_args=(value & 0xffffffff, att, tgt))
            buf = ctypes.create_string_buffer(img, 0x58)
            if op == 0:
                p.probe_oe_run(0, buf, value, bytes(ev) if have else None, None, None)
            else:
                p.probe_oe_run(1, buf, value, None, self.o2p[att] or None, self.o2p[tgt] or None)
            orig, port = bytearray(o.read(e, 0x58)), bytearray(buf.raw[:0x58])
            orig[0x1f] = port[0x1f] = 0  # aEvent's padding byte
            if orig != port:
                raise Fail(f'ObjectEvent {r} op {op}: original {orig.hex()}, port {port.hex()}')
        return rounds


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 200
    rng = random.Random(5601)
    b = Objects()
    try:
        calls = b.random_calls(rng, rounds)
        lines = b.lines(rng, rounds)
        kills = b.kills(rng, rounds)
        destroys = b.destroys(rng, rounds)
        writes = b.writes(rng, rounds)
        caps = b.capture(rng, rounds)
        screens = b.screens(rng, rounds * 4)
        watches = b.watchers(rng, max(4, rounds // 4))
        events = b.events(rng, rounds * 4)
        name = 'Achilles'
        if b.load(name) != 0:
            raise Fail(f'{name}: the map did not load')
        mapped = b.on_map(rng, name, rounds * 2)
        b.unload(name)
        b.probe.probe_go_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    finish(True, f'ok: {calls} random calls, {lines} lines of sight and fire, {kills} kills, {destroys} destroys, '
                 f'{writes} writes, {caps} capture blockers ({b.found} found), {screens} onScreens ({b.shown} on the screen), {watches} watcher steps, {events} '
                 f'events, {mapped} walks on {name}: as the original')


if __name__ == '__main__':
    main()
