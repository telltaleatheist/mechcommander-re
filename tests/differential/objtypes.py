"""The object types on both sides, as the game reads them (docs/objects.md): the sprite manager and the appearance
list made as appearance.py makes them, then ObjectTypeManager::init with OBJECT2.PAK and load for each packet the
test picks (every fourth kept, which also reads its appearance and explosion), some let go again with remove.
Compared after each load: its result (the type's block), the Fatal reports, the type's fields (its class from the
vtable, then every byte of the original's object the port keeps, its unit's dynamics too); at checkpoints and at the
end: the list of types in order, every type again, and the heaps byte for byte (systemHeap, the shape and data
heaps, the appearances' heap, the types' heap and the objects' heap), less the original's objects (the types, their
dynamics, the object file: the port's live beside their blocks). Then destroy, systemHeap compared, and one packet
of kind 13 loaded, which the original crashes on (docs/fixes.md) and the port refuses.
"""
import ctypes
import re
import time

from unicorn import UC_HOOK_CODE, UcError

from appearance import Appearances
from fastfiles import FAST_FILES, FF_INIT, MAX_FAST_FILES, archives
from original import ROOT, finish
from terrain import HEAP_CTOR, HEAP_INIT, Fail

OTM_INIT, OTM_DESTROY, OTM_REMOVE_TYPE, OTM_LOAD = 0x0068f6f0, 0x0068f850, 0x0068f9d0, 0x0068fb50
FATAL = 0x00644180
TYPE_DELETE, DYNAMICS_DELETE = 0x0068f490, 0x0065a3c0  # ObjectType's and DynamicsType's operator delete
OBJECT_FILE, TYPE_CACHE, OBJECT_CACHE, OBJECT_TYPE_MANAGER = 0x007e3730, 0x007e3734, 0x007e3738, 0x007e373c
OBJECT_PATH, SHAPES_PATH, SMOKE_MANAGER, TERRAIN_TILES = 0x007942ec, 0x007944cc, 0x007e3fcc, 0x00809ee8
OTM_VTABLE = 0x0077f2b0
# The heaps' sizes: the types' heap holds every type at once here (the game's mission says its own); the sprite
# manager's and the appearance list's are test_appearance_all.py's (every appearance at once).
TYPE_HEAP, OBJECT_HEAP = 0x1000000, 0x10000
SMALL_TYPE_HEAP, SMOKE_HEAP = 0x100000, 0x100000  # the one-packet managers after (their reservations add up)
SHAPE_HEAP, DATA_HEAP, LIST_HEAP = (2097151 + 1572863 + 2097151 + 786431 + 786431) * 2, 0x400000, 0x3fffff

# load's cases: the class, the original's size, where its dynamics are (unit types).
KINDS = {0: ('TreeType', 0x44), 1: ('BuildingType', 0x7c), 2: ('BattleMechType', 0xac),
         3: ('GroundVehicleType', 0x98), 4: ('ExplosionType', 0x44), 5: ('FireType', 0x6c), 6: ('LaserType', 0x74),
         7: ('SmokeType', 0x6c), 8: ('BulletType', 0x4c), 9: ('DebrisType', 0x44), 0xb: ('TerrainObjectType', 0x58),
         0xc: ('ArtilleryType', 0x94), 0xe: ('ElementalType', 0x50), 0xf: ('MiscTerrainObjectType', 0x60),
         0x10: ('JetType', 0x3c), 0x11: ('ProjectileLaserType', 0x60), 0x12: ('TreeBuildingType', 0x7c),
         0x13: ('CameraDroneType', 0x3c), 0x14: ('TrainCarType', 0x50), 0x15: ('TurretType', 0x80),
         0x16: ('GateType', 100), 0x17: ('LightType', 0x38)}
DYNAMICS_AT = {2: 0x58, 3: 0x5c, 0xe: 0x44}
# Packets of a load case whose reader fails, so load calls Fatal (the game would stop): tested apart, each must stop
# at the same Fatal in both. Found by loading every packet alone in the port; the main run fails on any other.
FATAL_PACKETS = {55: 'the Puma: its hot spot files (pu.hsp and the rest) are on no disc file',
                 66: 'dsmoke: no SmokeShape', 399: 'kind 14 (elemental) with only its ObjectClass block'}
DYNAMICS = {'DynamicsType': (0, 4), 'MechDynamicsType': (1, 0x28), 'GroundVehicleDynamicsType': (2, 0x1c),
            'ElementalDynamicsType': (3, 0x10)}

I32, U32, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_char_p
SIGNATURES = {
    'probe_ot_setup': ([S, S, I32], None), 'probe_otm_init': ([S, I32, I32], I32),
    'probe_otm_load': ([I32, I32], P), 'probe_otm_remove': ([P], None), 'probe_otm_destroy': ([], None),
    'probe_otm_file_block': ([], U32), 'probe_otm_type_heap': ([], P), 'probe_otm_object_heap': ([], P),
    'probe_otm_list': ([ctypes.POINTER(U32), I32], I32), 'probe_ot_block': ([P], U32),
    'probe_ot_image': ([P, S, S, U32, ctypes.POINTER(P)], I32),
    'probe_dyn_image': ([P, S, ctypes.POINTER(U32)], I32),
    'probe_ar_fatal_hooks': ([], None), 'probe_ot_smoke_heap': ([P], None), 'probe_ot_fastfile_slot': ([], None), 'probe_ar_fatals': ([S], I32),
}


def vtables():
    """Each class's vtable address (the exe's ??_7 symbols): address -> class name."""
    out = {}
    for line in open(ROOT / 'analysis-output' / 'debug-symbols.tsv', encoding='latin-1'):
        f = line.split('\t')
        m = re.fullmatch(r'\?\?_7(\w+)@@6B@', f[2]) if len(f) > 2 else None
        if m:
            out[int(f[0], 16)] = m.group(1)
    return out


def packet_kinds(probe):
    """Each packet of OBJECT2.PAK's [ObjectClass] ObjectTypeNum (None when it has none, 'empty' for an empty
    packet), by packet number."""
    buf = ctypes.create_string_buffer(1 << 20)
    pk = probe.probe_pak_new()
    path = ROOT / 'game' / 'install' / 'data' / 'objects' / 'OBJECT2.PAK'
    if probe.probe_pak_open(pk, str(path).encode(), 1) != 0:
        raise SystemExit(f'objtypes.py: cannot open {path}')
    fields = (I32 * 13)()
    probe.probe_pak_fields(pk, fields)
    kinds = {}
    for i in range(fields[0]):
        kinds[i] = 'empty'
        if probe.probe_pak_seek(pk, i) != 0:
            continue
        n = probe.probe_pak_read(pk, -1, buf)
        if n > 0:
            kinds[i] = None
        for line in buf.raw[:max(n, 0)].decode('latin-1').splitlines():
            words = line.replace('=', ' ').split()
            if len(words) >= 3 and words[1] == 'ObjectTypeNum':
                kinds[i] = int(words[2], 0)
    probe.probe_pak_close(pk)
    probe.probe_pak_delete(pk)
    return kinds


class GameEnded(Exception):
    """The original called Fatal."""


class ObjectTypes(Appearances):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o, p = self.o, self.probe
        objects = self.folder / 'data' / 'objects'
        objects.mkdir()
        (objects / 'object2.pak').symlink_to(ROOT / 'game' / 'install' / 'data' / 'objects' / 'OBJECT2.PAK')
        o.write(OBJECT_PATH, b'data\\objects\\\0')
        o.write(SHAPES_PATH, b'data\\sprites\\\0')
        # SHAPES.FST registered after terrain.py's TERRAIN.FST, in a slot added on both sides: the mechs' hot spot
        # files and the types' shapes are there.
        slots = o.alloc(8)
        o.u32(slots, o.r32(o.r32(FAST_FILES)))
        o.u32(slots + 4, 0)
        o.u32(FAST_FILES, slots)
        o.u32(MAX_FAST_FILES, 2)
        p.probe_ot_fastfile_slot()
        fst = str(archives()['SHAPES.FST'])
        a, c = self.call(FF_INIT, args=(self.cstr(fst),)), p.probe_fastfile_init(fst.encode())
        if a != c:
            raise SystemExit(f'FAIL: FastFileInit SHAPES.FST: original {a}, port {c}')
        # The smoke manager: only its heap (+0x1c), where the smoke types' shapes go, first after systemHeap.
        smoke = o.alloc(0x40)
        o.write(smoke, bytes(0x40))
        self.smoke_orig = o.alloc(0x40)
        self.call(HEAP_CTOR, ecx=self.smoke_orig)
        at = self.next_reserve
        a = self.call(HEAP_INIT, ecx=self.smoke_orig, args=(SMOKE_HEAP, 0))
        self.smoke_port = p.probe_heap_new()
        c = p.probe_heap_init(self.smoke_port, at, SMOKE_HEAP, None)
        if a != c or a != 0:
            raise SystemExit(f'FAIL: the smoke heap\'s init: original {a}, port {c}')
        o.u32(smoke + 0x1c, self.smoke_orig)
        o.u32(SMOKE_MANAGER, smoke)
        p.probe_ot_smoke_heap(self.smoke_port)
        tiles = o.alloc(0x40)
        o.write(tiles, bytes(0x40))
        o.u32(TERRAIN_TILES, tiles)
        p.probe_ot_setup(b'data\\objects\\', b'data\\sprites\\', 0)
        self.orig_fatals = []

        def fatal(o):
            self.orig_fatals.append(o.arg(0))
            raise GameEnded()  # the game ends there; the port's Fatal returns and the port goes on safely
        o.stubs[FATAL] = (fatal, 0)  # packfiles.py hooks Fatal (to stop there): its stand-in replaced
        p.probe_ar_fatal_hooks()
        self.vtables = vtables()
        # A type or dynamics let go: the original's object leaves its fields in its block, the port's (beside it)
        # nothing. Nothing reads those bytes again; given the port's, a block given again to an array compares
        # (the bytes an array doesn't write are the block's old ones).
        for addr in (TYPE_DELETE, DYNAMICS_DELETE):
            o.uc.hook_add(UC_HOOK_CODE, self.let_go, begin=addr, end=addr)
        self.otm = 0
        self.fatals = 0
        self.compared = 0

    def let_go(self, uc, address, size, data):
        block = self.o.arg(0)
        th = self.o.r32(TYPE_CACHE)
        if not block or not th:
            return
        n = (self.o.r32(block - 8) & ~1) - 8
        users = self.o.r32(block + 8)
        out = (U32 * 4)()
        self.probe.probe_heapmanager_fields(self.probe.probe_otm_type_heap(), out)
        self.o.write(block, ctypes.string_at(self.probe.probe_heapmanager_memory(self.probe.probe_otm_type_heap()) +
                                             block - out[0], n))
        if address == TYPE_DELETE:
            # (ObjectType's delete gives the block back only with numUsers below 1: the original's count decides,
            # not what the port's block holds there)
            self.o.u32(block + 8, users)

    def file_blocks(self):
        out = super().file_blocks()
        if self.otm and self.o.r32(OBJECT_FILE):
            out.append(self.o.r32(OBJECT_FILE))
        return out

    def init_types(self, blocks=True, type_heap=TYPE_HEAP):
        o, p = self.o, self.probe
        self.otm = o.alloc(0xc)
        o.write(self.otm, bytes(0xc))
        o.u32(self.otm, OTM_VTABLE)
        o.u32(OBJECT_TYPE_MANAGER, self.otm)
        a = self.call(OTM_INIT, ecx=self.otm, args=(self.cstr('object2'), type_heap, OBJECT_HEAP))
        c = p.probe_otm_init(b'object2', type_heap, OBJECT_HEAP)
        self.check('ObjectTypeManager::init', a, c)
        if blocks:  # (after a Fatal the original's heaps hold what its ended call left: not compared)
            self.check('objectFile\'s block', self.o.r32(OBJECT_FILE), p.probe_otm_file_block())
        return a

    def compare_fatals(self, what, first=False):
        """The Fatal reports since the last call, the same on both sides (`first`: the first only, where the
        original's call ended at it: the port's goes on, and may report more)."""
        text = ctypes.create_string_buffer(512)
        n = self.probe.probe_ar_fatals(text)
        port = [int(m, 16) for m in re.findall(r'([0-9A-F]{8})', text.value.decode('latin-1'))[:1]] * n
        orig, self.orig_fatals = self.orig_fatals, []
        if first:
            port = port[:1]
        if [f & 0xffffffff for f in orig] != port:
            raise Fail(f'{what}: Fatal reports: original {[hex(f) for f in orig]}, port {[hex(f) for f in port]}')
        self.fatals += len(orig)

    def ot_load(self, ident, keep, fatal_ok=False):
        """load on both sides: (original's block, port's type), or None. A Fatal ends the original's call: the
        port must report the same one (and return nothing); outside fatal_ok it fails the test."""
        try:
            a = self.call(OTM_LOAD, ecx=self.otm, args=(ident, keep)) & 0xffffffff
        except GameEnded:
            a = None
        c = self.probe.probe_otm_load(ident, keep)
        if a is None:
            codes = [hex(f & 0xffffffff) for f in self.orig_fatals]
            self.compare_fatals(f'load({ident}, {keep})', first=True)
            if not fatal_ok:
                raise Fail(f'load({ident}, {keep}): Fatal {codes} on both sides')
            # (what the port does after it, the game never reaches: it goes on without leaving its memory)
            return codes
        self.check(f'load({ident}, {keep})', a, self.probe.probe_ot_block(c) if c else 0)
        self.compare_fatals(f'load({ident}, {keep})')
        return (a, c) if a else None

    def ot_remove(self, ident, a, c):
        self.call(OTM_REMOVE_TYPE, ecx=self.otm, args=(a,))
        self.probe.probe_otm_remove(c)
        self.compare_fatals(f'remove({ident})')

    def orig_list(self):
        out, at = [], self.o.r32(self.otm + 4)
        while at:
            out.append(self.o.r32(at + 8))
            at = self.o.r32(at + 4)
        return out

    def ot_compare_list(self, what):
        orig = self.orig_list()
        room = len(orig) + 8
        buf = (U32 * room)()
        n = self.probe.probe_otm_list(buf, room)
        port = list(buf[:min(n, room)])
        if orig != port:
            raise Fail(f'{what}: the types in the list: original {len(orig)} {[hex(b) for b in orig[:8]]}..., '
                       f'port {n} {[hex(b) for b in port[:8]]}...')
        return orig

    def kind_of(self, block):
        name = self.vtables.get(self.o.r32(block))
        for k, (n, _) in KINDS.items():
            if n == name:
                return k
        raise Fail(f'type at {block:#x}: vtable {self.o.r32(block):#x} ({name}) is no load case\'s class')

    def ot_compare(self, ident, a, c):
        kind = self.kind_of(a)
        name, size = KINDS[kind]
        img, mask, dyn = ctypes.create_string_buffer(size), ctypes.create_string_buffer(size), P()
        got = self.probe.probe_ot_image(c, img, mask, size, ctypes.byref(dyn))
        self.check(f'{ident}: class', name, KINDS.get(got, ('none',))[0])
        orig, m = self.o.read(a, size), mask.raw
        for off in range(4, size):
            if m[off] and orig[off] != img.raw[off]:
                at = off & ~3
                raise Fail(f'{ident} ({name}): +{off:#x}: original {orig[at:at + 4].hex()}, port '
                           f'{img.raw[at:at + 4].hex()} (whole: original {orig.hex()}, port {img.raw.hex()})')
        if kind in DYNAMICS_AT:
            d = self.o.r32(a + DYNAMICS_AT[kind])
            dname = self.vtables.get(self.o.r32(d)) if d else None
            dimg, block = ctypes.create_string_buffer(0x28), U32()
            dclass = self.probe.probe_dyn_image(dyn, dimg, ctypes.byref(block)) if dyn.value else -1
            self.check(f'{ident}: dynamics\' block', d, block.value if dyn.value else 0)
            if d:
                cls, dsize = DYNAMICS[dname]
                self.check(f'{ident}: dynamics\' class', cls, dclass)
                self.check(f'{ident}: {dname}', self.o.read(d + 4, dsize - 4).hex(), dimg.raw[4:dsize].hex())
        self.compared += 1
        return kind

    def ot_compare_all(self, what, loaded):
        blocks = self.ot_compare_list(what)
        for a, (ident, c) in loaded.items():
            if a in blocks:
                self.ot_compare(ident, a, c)

    def object_blocks(self):
        """The original's objects in the types' heap: each type and its dynamics."""
        out = []
        for b in self.orig_list():
            out.append(b)
            kind = self.kind_of(b)
            if kind in DYNAMICS_AT and self.o.r32(b + DYNAMICS_AT[kind]):
                out.append(self.o.r32(b + DYNAMICS_AT[kind]))
        return out

    def compare_type_heaps(self, what):
        self.compare_all_heaps(what)
        p = self.probe
        th, oh = self.o.r32(TYPE_CACHE), self.o.r32(OBJECT_CACHE)
        self.compare_user_heap(f'{what}: the types\' heap', th, p.probe_otm_type_heap())
        self.heap_memory(f'{what}: the types\' heap', th, p.probe_otm_type_heap(),
                         self.taken(th, self.object_blocks()) + self.free_blocks(th))
        self.compare_user_heap(f'{what}: the smoke heap', self.smoke_orig, self.smoke_port)
        self.heap_memory(f'{what}: the smoke heap', self.smoke_orig, self.smoke_port, self.free_blocks(self.smoke_orig))
        self.compare_user_heap(f'{what}: the objects\' heap', oh, p.probe_otm_object_heap())
        self.heap_memory(f'{what}: the objects\' heap', oh, p.probe_otm_object_heap(), self.free_blocks(oh))


def run(pick, heaps_every):
    """The test: the packets `pick(ids)` chooses loaded in order (every fourth kept; every third of the others let
    go after), compared; the heaps every `heaps_every` loads and at the end; then destroyed, and kind 13."""
    start = time.time()
    t = ObjectTypes()
    p = t.probe
    p.probe_set_heaps(None, None)  # the port's packet file for the kinds, outside systemHeap
    kinds = packet_kinds(p)
    p.probe_set_heaps(t.sys_port, None)
    ids = pick([i for i in sorted(kinds) if kinds[i] in KINDS and i not in FATAL_PACKETS], kinds)
    # One packet of each kind load has no class for (and one with no ObjectClass): Fatal in the original.
    fatal_ids = [min(i for i in kinds if kinds[i] == k) for k in sorted(set(kinds.values()) - set(KINDS) - {13, None, 'empty'}, key=str)]
    fatal_ids += [min(i for i in kinds if kinds[i] == 'empty' and i >= 1)]  # (an empty packet: Fatal or nothing)
    fatal_ids += sorted(FATAL_PACKETS)
    try:
        if t.init_manager(SHAPE_HEAP, DATA_HEAP) != 0 or t.init_list(LIST_HEAP) != 0:
            raise Fail('the sprite manager or the appearance list failed on both sides')
        if t.init_types() != 0:
            raise Fail('ObjectTypeManager::init failed on both sides')
        t.compare_type_heaps('ObjectTypeManager::init')
        loaded, nulls, removed, classes = {}, 0, 0, {}  # loaded: each type by its block (one let go drops out)
        for k, ident in enumerate(ids):
            keep = 1 if k % 4 == 0 else 0
            got = t.ot_load(ident, keep)
            if got is None:
                nulls += 1
                continue
            a, c = got
            kind = t.ot_compare(ident, *got)
            classes[KINDS[kind][0]] = classes.get(KINDS[kind][0], 0) + 1
            loaded[a] = (ident, c)
            if not keep and k % 3 == 2:
                t.ot_remove(ident, a, c)
                if a not in t.orig_list():
                    del loaded[a]
                removed += 1
            if heaps_every and k % heaps_every == heaps_every - 1:
                t.ot_compare_all(f'after {ident}', loaded)
                t.compare_manager(f'after {ident}')
                t.compare_type_heaps(f'after {ident}')
        t.ot_compare_all('at the end', loaded)
        t.compare_manager('at the end')
        t.compare_type_heaps('at the end')
        total = len(t.orig_list())
        t.call(OTM_DESTROY, ecx=t.otm)
        p.probe_otm_destroy()
        t.compare_fatals('destroy')
        t.otm = 0
        t.compare_all_heaps('after ObjectTypeManager::destroy')
        # The Fatal kinds, each in a manager of its own (the original's call ends at Fatal, its state left there).
        fatal_codes = []
        for ident in fatal_ids:
            p.probe_ot_setup(b'data\\objects\\', b'data\\sprites\\', 0)
            if t.init_types(blocks=False, type_heap=SMALL_TYPE_HEAP) != 0:
                raise Fail('ObjectTypeManager::init (again) failed on both sides')
            got = t.ot_load(ident, 1, fatal_ok=True)
            if not isinstance(got, list) and kinds[ident] != 'empty':
                raise Fail(f'load({ident}) (kind {kinds[ident]}): no Fatal on either side')
            fatal_codes.append(f'{ident} kind {kinds[ident]}: {got[0] if isinstance(got, list) else "none, no Fatal"}')
            p.probe_otm_destroy()
        # Kind 13 (docs/fixes.md): the original writes through its id as a pointer and crashes; the port refuses.
        thirteen = min(i for i in kinds if kinds[i] == 13)
        p.probe_ot_setup(b'data\\objects\\', b'data\\sprites\\', 0)
        if t.init_types(blocks=False, type_heap=SMALL_TYPE_HEAP) != 0:
            raise Fail('ObjectTypeManager::init (again) failed on both sides')
        c = p.probe_otm_load(thirteen, 1)
        try:
            t.call(OTM_LOAD, ecx=t.otm, args=(thirteen, 1))
            crashed = False
        except UcError:
            crashed = True
        if not crashed or c:
            raise Fail(f'load({thirteen}) (kind 13): original crashed {crashed}, port returned {c}')
    except Fail as e:
        finish(False, f'FAIL: {e}')
    summary = ', '.join(f'{n} {v}' for n, v in sorted(classes.items()))
    finish(True, f'PASS: {len(ids)} packets loaded, {total} types in the list at the end ({summary}), {nulls} none, '
                 f'{removed} let go; {t.compared} type comparisons, Fatal as the original on {", ".join(fatal_codes)}; kind 13 '
                 f'(packet {thirteen}) crashes the original, refused by the port; {time.time() - start:.0f}s')
