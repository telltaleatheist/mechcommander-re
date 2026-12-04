"""The collision system (docs/collision.md) against the original x86: CollisionSystem, CollisionGrid and
GlobalCollisionAlert, on missions' maps and small made-up ones. test_collision_all.py does every map.

    .venv/bin/python tests/differential/test_collision.py [rounds]

Each map is loaded on both sides as test_move.py loads it (a made-up map, the editor's init with random cells, in
its place after it). On each, a world stood in for on both sides: an object map, types (an extent, what their
handleCollision and handleDestruction answer), objects (BigGameObjects with a class, a side, a velocity, a type, a
place on the object map, gathered round a few points so they share squares and cells) and objectList's lists (the
mech lists its second and third). The system is made as Scenario::init makes it and read from a FIT file with a
mission's CollisionSystem block (the disc's: 24, 36 or 48 squares of 200 or 640 units; a made-up map's random), after
one with a key missing. Then `rounds` rounds: the world changed (objects moved on the object map, the lists dealt
again), then random calls: checkObjects most, detectCollision, detectStaticCollision, checkCollisionAlerts,
timeToImpact, checkExtents, checkAlarums, processCollisions and removeCollisions on a pending list made up, the
pending stubs, the alerts' addRecord, findAlert and purgeRecords, the grid's add (by square and by object),
createGrid, init and checkGrid, numCollisions and the grid's node count set.

After each: the answer, every handleStaticCollision, handleCollision, handleDestruction, getStopInfo and delete in
order, the asserts and Fatals, objectList's lists, the system's, grid's and alerts' fields, the alerts' records, the
statics, collisionHeap byte for byte (the squares, the nodes, the records); systemHeap byte for byte every 25 calls
and after the teardown.

Not compared (each a FIX (A) guard, checked on the port alone by collision_guards in mcgtests): no objectList, an
object with no place on the object map or off the map, no systemHeap, a grid past 32 bits. An object with no type
in objectList loops for ever on both sides (as written), so every object has one.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

from unicorn.x86_const import UC_X86_REG_FP0, UC_X86_REG_FPSW

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32  # noqa: E402
from original import finish  # noqa: E402
from packfiles import FIT_CLOSE, FIT_CTOR, FIT_OPEN  # noqa: E402
from terrain import GAME_MAP, HEAP_FREE, HEAP_MALLOC, SMAP_DESTROY, SMAP_TO_MAP, Fail, bits, f32  # noqa: E402
from test_move import (CLAN_LIST, FILE_DELETE, FILE_NEW, IS_LIST, OBJECT_MAP, OM_ADD, OM_DELETE, OM_DESTROY,  # noqa: E402
                       OM_INIT, OM_NEW, OM_UPDATE, SMAP_EDITOR_INIT, VT_BIG, WUPM, Moves, u)

# object\Collsn.cpp.
ALERT_ADD, ALERT_FIND, ALERT_PURGE = 0x00656b30, 0x00656b90, 0x00656c00
GRID_INIT, GRID_ADD_AT, GRID_ADD, GRID_CREATE, GRID_CHECK = 0x00656c80, 0x00656e30, 0x00656e90, 0x00656fc0, 0x006570f0
CS_NEW, CS_DELETE, CS_INIT, CS_CHECK_OBJECTS, CS_ALARUMS, CS_DETECT, CS_STATIC, CS_ALERTS = 0x00657190, 0x006571c0, \
    0x006571e0, 0x00657430, 0x00657530, 0x00657680, 0x006577e0, 0x00657910
CS_EXTENTS, CS_PROCESS, CS_REMOVE, CS_FIND_PENDING, CS_ADD_PENDING, CS_IMPACT, CS_DESTROY = 0x00657d50, 0x00657e00, \
    0x00657f10, 0x00657f40, 0x00657f50, 0x00657f60, 0x00658290
COLLISION_SYSTEM, COLLISION_HEAP, STATICS, GLOBAL_ALERT = 0x007dd05c, 0x007dd060, 0x007dd064, 0x007dd084
OBJECT_LIST, FRAME_LENGTH = 0x007e3718, 0x00794730
# A stand-in object's image: BigGameObject's fields, then what the stubs read.
OBJ_SIZE, OBJ_VELOCITY, OBJ_STOP = 0x800, 0x700, 0x70c
TYPE_SIZE, TYPE_HIT, TYPE_DESTROYED = 0x40, 0x30, 0x34
NUM_LISTS, NUM_OBJECTS, NUM_TYPES = 5, 28, 6
CLASSES = (2, 2, 3, 3, 4, 1, 0, 5, 5, 8, 9, 0x15, 0x18, 0x1c, 0x1d, 0x1d, 0x1e, 0x1f)
KEYS = (('ul', 'XGridSize'), ('ul', 'YGridSize'), ('ul', 'GridRadius'), ('ul', 'MaxObjects'), ('ul', 'MaxCollisions'),
        ('ul', 'MaxPending'), ('f', 'WarningDist'), ('f', 'AlertTime'), ('ul', 'NumAlerts'),
        ('ul', 'CollisionHeapSize'))
# The disc's missions' blocks (MISSION.FST: 55, 1 and 1 of them).
REAL = {'Achilles': (24, 24, 200, 300, 100, 40, 250.0, 2.5, 20, 16383),
        'Bakwoods': (36, 36, 640, 300, 15, 40, 250.0, 2.5, 20, 16383),
        'm0506': (48, 48, 200, 300, 100, 40, 250.0, 2.5, 20, 16383)}

I32, U32, I64, F, P = ctypes.c_int32, ctypes.c_uint32, ctypes.c_int64, ctypes.c_float, ctypes.c_void_p
PI32, PU32, PF = ctypes.POINTER(I32), ctypes.POINTER(U32), ctypes.POINTER(F)
SIGNATURES = {
    'probe_co_setup': ([F, F], None), 'probe_co_type': ([U32], P), 'probe_co_type_set': ([P, I32, F, I32, I32], None),
    'probe_co_object': ([U32], P), 'probe_co_object_remake': ([P], None),
    'probe_co_object_set': ([P, PI32, PF], None), 'probe_co_object_record_address': ([P], U32),
    'probe_co_objmap': ([I32, P], I32), 'probe_co_lists': ([I32, PI32, PI32], None),
    'probe_co_lists_get': ([PU32], I32), 'probe_co_clear': ([], None), 'probe_co_new': ([], U32),
    'probe_co_init': ([P], I32), 'probe_co_destroy': ([], None), 'probe_co_heap': ([], P),
    'probe_co_statics': ([PU32], None), 'probe_co_set_num_collisions': ([U32], None),
    'probe_co_fields': ([PU32, PU32, PU32], None), 'probe_co_alerts': ([PU32], I32),
    'probe_co_record': ([I32, P, P, F, I32], None), 'probe_co_main_list': ([I32], None),
    'probe_co_grid_max': ([U32], None), 'probe_co_call': ([I32, P, P, I32, F, F, PU32], I32),
    'probe_co_log': ([ctypes.POINTER(I64), I32], I32),
}


def fbits(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


class Collisions(Moves):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o = self.o
        self.log = []
        # The objects' vtable: BigGameObject's, with the destructor, handleStaticCollision, getVelocity and
        # Mover::getStopInfo stood in for.
        self.obj_vt = o.alloc(0x210)
        o.write(self.obj_vt, o.read(VT_BIG, 0x1d0))

        def dtor(o):
            self.log.append((1, o.ecx, 0, 0))
            return o.ecx

        def velocity(o):
            out = o.arg(0)
            o.write(out, o.read(o.ecx + OBJ_VELOCITY, 12))
            return out

        def stop(o):
            self.log.append((5, o.ecx, 0, 0))
            o.write(o.arg(0), o.read(o.ecx + OBJ_STOP, 4))
            o.write(o.arg(1), o.read(o.ecx + OBJ_STOP + 4, 4))
        o.stub_import(self.obj_vt + 0x0c, dtor, 4)
        o.stub_import(self.obj_vt + 0x40, lambda o: self.log.append((2, o.ecx, 0, 0)), 0)
        o.stub_import(self.obj_vt + 0xa0, velocity, 4)
        o.stub_import(self.obj_vt + 0x208, stop, 8)
        # getExtentRadius logged (each pair the grid checks asks it), then GameObject's own: a stub called from a
        # thunk that goes on to the real one.
        slot = o.alloc(4)
        o.stub_import(slot, lambda o: self.log.append((6, o.ecx, 0, 0)), 0)
        o.u32(self.obj_vt + 0x108, o.code(b'\xb8' + struct.pack('<I', o.r32(slot)) + b'\xff\xd0' +  # call the stub
                                          b'\xb8' + struct.pack('<I', o.r32(VT_BIG + 0x108)) + b'\xff\xe0'))
        # The types' vtable: handleCollision and handleDestruction.
        self.type_vt = o.alloc(0x40)

        def answer(kind, off):
            def fn(o):
                self.log.append((kind, o.ecx, o.arg(0), o.arg(1)))
                return o.r32(o.ecx + off)
            return fn
        o.stub_import(self.type_vt + 0x10, answer(3, TYPE_HIT), 8)
        o.stub_import(self.type_vt + 0x14, answer(4, TYPE_DESTROYED), 8)
        self.seen = {}
        self.tmp = o.alloc(16)

    def count(self, what, n=1):
        self.seen[what] = self.seen.get(what, 0) + n


class Session:
    """A map's world and collision system on both sides."""

    def __init__(self, b, rng, name, config):
        self.b, self.rng, self.name, self.config = b, rng, name, config
        o, p = b.o, b.probe
        self.gm = o.r32(GAME_MAP)
        self.height, self.width = s32(o.r32(self.gm + 4)), s32(o.r32(self.gm + 8))
        self.h, self.m = b.half(), b.mpv()
        self.made_up = 'made-up' in name
        self.ops = 0
        # The world's numbers.
        wupm = struct.unpack('<f', o.read(WUPM, 4))[0] or 0.2
        frame = f32(rng.choice((0.05, 0.1, 1 / 30, rng.uniform(0.01, 0.2))))
        o.write(WUPM, struct.pack('<f', wupm))
        o.write(FRAME_LENGTH, struct.pack('<f', frame))
        p.probe_co_setup(wupm, frame)
        # The object map.
        a = b.call(OM_NEW, args=(0x10,))
        c = p.probe_mv_objmap(0, None, 0, 0)
        b.check(f'{name}: ObjectMap\'s block', hex(a), hex(u(c)))
        b.call(OM_INIT, ecx=a, args=(self.gm,))
        o.u32(OBJECT_MAP, a)
        self.objmap = a
        # Types and objects.
        self.types = []
        for k in range(NUM_TYPES):
            t = o.alloc(TYPE_SIZE)
            o.write(t, bytes(TYPE_SIZE))
            o.u32(t, b.type_vt)
            self.types.append((t, p.probe_co_type(t)))
        self.set_types()
        self.objects, self.state = [], []
        for k in range(NUM_OBJECTS):
            a = o.alloc(OBJ_SIZE)
            o.write(a, bytes(OBJ_SIZE))
            o.u32(a, b.obj_vt)
            self.objects.append((a, p.probe_co_object(a)))
            self.state.append(None)
        self.centers = [self.point() for _ in range(4)]
        for k in range(NUM_OBJECTS):
            self.set_object(k)
            a, c = self.objects[k]
            b.call(OM_ADD, ecx=self.objmap, args=(a,))
            p.probe_co_objmap(1, c)
            b.fresh.add(o.r32(a + 0x3c))
        # objectList's lists (each node 0x18 bytes) and the queue.
        self.nodes = []
        for k in range(NUM_LISTS):
            n = o.alloc(0x18)
            o.write(n, bytes(0x18))
            self.nodes.append(n)
        self.queue = o.alloc(8)
        self.deal()
        # The system, as Scenario::init makes it.
        a = b.call(CS_NEW, args=(0x24,))
        o.u32(a, 0)
        o.u32(a + 0xc, 0)
        c = p.probe_co_new()
        b.check(f'{name}: CollisionSystem\'s block', hex(a), hex(c))
        o.u32(COLLISION_SYSTEM, a)
        self.sys = a
        b.extra_masks = list(b.extra_masks) + [(a, 0x24)]
        b.live = self.live_objects
        self.grid_made = False
        self.records = 0
        if rng.randrange(2):
            missing = rng.randrange(len(KEYS) + 1)  # past the keys: the block's name wrong
            self.init(missing)
        self.init(None)
        self.compare('init', heaps=True)

    # The FIT file and init.
    def init(self, missing):
        b, o, p = self.b, self.b.o, self.b.probe
        lines = ['FITini', '[CollisionSystem]' if missing != len(KEYS) else '[CollisionSystm]']
        for k, ((kind, key), v) in enumerate(zip(KEYS, self.config)):
            if k != missing:
                lines.append(f'{kind} {key}={v:.6g}' if kind == 'f' else f'{kind} {key}={v}')
        lines.append('FITend')
        Path('collision.fit').write_bytes(('\r\n'.join(lines) + '\r\n').encode())
        f = b.call(FILE_NEW, args=(0x60,))  # in systemHeap, as the port's
        b.call(FIT_CTOR, ecx=f)
        pf = p.probe_fit_new()
        b.check(f'{self.name}: open', s32(b.call(FIT_OPEN, ecx=f, args=(b.cstr('collision.fit'), 1, 50))),
                p.probe_fit_open(pf, b'collision.fit', 1))
        a = s32(b.call(CS_INIT, ecx=self.sys, args=(f,)))
        c = p.probe_co_init(pf)
        what = f'{self.name}: init' + (f' (key {missing} missing)' if missing is not None else '')
        b.check(what, hex(u(a)), hex(u(c)))
        b.call(FIT_CLOSE, ecx=f)
        b.call(FILE_DELETE, args=(f,))
        p.probe_fit_close(pf)
        p.probe_fit_delete(pf)
        self.statics(what)
        if missing is not None:
            b.count('inits failed')

    def live_objects(self):
        r32 = self.b.o.r32
        out = []
        om = r32(OBJECT_MAP)
        if om:
            out += [(om, 0x10), (r32(om + 0xc), r32(om + 4) * 4)]
        out += [(r32(a + 0x3c), 0x24) for a, _ in self.objects if r32(a + 0x3c)]
        out.append((self.sys, 0x24))
        alert = r32(GLOBAL_ALERT)
        if alert and r32(alert):
            out.append((r32(alert), r32(alert + 4) * 16))
        return [x for x in out if x[0]]

    # The world.
    def point(self):
        left, top = -self.h, self.h
        cut = self.m if self.made_up else 0.0
        w, hh = self.width * self.m - cut, self.height * self.m - cut
        return (f32(self.rng.uniform(left + 1.0, left + w - 1.0)), f32(self.rng.uniform(top - hh + 1.0, top - 1.0)),
                f32(self.rng.uniform(0, 200)))

    def on_map(self, x, y, z):
        b, o = self.b, self.b.o
        r = b.tmp
        b.call(SMAP_TO_MAP, ecx=self.gm, args=(bits(x), bits(y), bits(z), r, r + 4, r + 8, r + 12))
        return 0 <= s32(o.r32(r)) < self.height and 0 <= s32(o.r32(r + 4)) < self.width

    def near(self):
        """A point round one of the centers (spread a little or a lot), on the map."""
        rng = self.rng
        for _ in range(20):
            cx, cy, _ = rng.choice(self.centers)
            spread = rng.choice((2.0, 12.0, 40.0, 150.0))
            x, y = f32(cx + rng.uniform(-spread, spread)), f32(cy + rng.uniform(-spread, spread))
            z = f32(rng.uniform(0, 200))
            if self.on_map(x, y, z):
                return x, y, z
        return self.point()

    def set_types(self):
        o, p, rng = self.b.o, self.b.probe, self.rng
        radius = self.config[2]
        for t, c in self.types:
            num = rng.randrange(1000)
            extent = f32(rng.choice((rng.uniform(0, 12), rng.uniform(0, 40), 0.0, radius * rng.uniform(0.9, 2.0))))
            hit = int(rng.random() < 0.35)
            destroyed = int(rng.random() < 0.2)
            o.u32(t + 4, num)
            o.write(t + 0x20, struct.pack('<f', extent))
            o.u32(t + TYPE_HIT, hit)
            o.u32(t + TYPE_DESTROYED, destroyed)
            p.probe_co_type_set(c, num, extent, hit, destroyed)

    def set_object(self, k, place=True):
        rng = self.rng
        cls = rng.choice(CLASSES)
        field24 = int(rng.random() < 0.9)
        align = rng.choice((0, 1, -1))
        type_k = rng.randrange(NUM_TYPES)
        pos = self.near() if place or self.state[k] is None else self.state[k][1][:3]
        vel = tuple(f32(rng.choice((0.0, rng.uniform(-3, 3), rng.uniform(-25, 25)))) for _ in range(3))
        stop = (f32(rng.choice((0.0, 0.5, 5.0, 100.0))), f32(rng.uniform(0, 50)))
        self.state[k] = ((cls, field24, align, type_k), pos + vel + stop)
        self.write_object(k)

    def write_object(self, k):
        o, p = self.b.o, self.b.probe
        a, c = self.objects[k]
        (cls, field24, align, type_k), f = self.state[k]
        o.u32(a + 4, cls)
        o.u32(a + 0x14, self.types[type_k][0])
        o.write(a + 0x18, struct.pack('<3f', *f[:3]))
        o.u32(a + 0x24, field24)
        o.u32(a + 0x34, u(align))
        o.write(a + OBJ_VELOCITY, struct.pack('<3f', *f[3:6]))
        o.write(a + OBJ_STOP, struct.pack('<2f', *f[6:8]))
        p.probe_co_object_set(c, (I32 * 4)(cls, field24, align, type_k), (F * 8)(*f))

    def move(self, k, pos=None):
        """An object moved (changed, or only put at pos) and its place on the object map brought up to date."""
        b, o, p = self.b, self.b.o, self.b.probe
        a, c = self.objects[k]
        if pos is None:
            self.set_object(k)
        else:
            ints, f = self.state[k]
            self.state[k] = (ints, tuple(pos) + f[3:])
            self.write_object(k)
        rec = o.r32(a + 0x3c)
        b.fresh.discard(rec)
        x = s32(b.call(OM_UPDATE, ecx=self.objmap, args=(a, 7)))
        b.check(f'{self.name}: updateObject {k}', x, p.probe_co_objmap(2, c))

    def deal(self):
        """objectList's lists dealt again: some objects, in a random order, across the lists."""
        o, p, rng = self.b.o, self.b.probe, self.rng
        order = list(range(NUM_OBJECTS))
        rng.shuffle(order)
        order = order[:rng.randrange(NUM_OBJECTS + 1)]
        counts = [0] * NUM_LISTS
        for _ in order:
            counts[rng.randrange(NUM_LISTS)] += 1
        for a, _ in self.objects:
            o.u32(a + 0x10, 0)
        at = 0
        for k, n in enumerate(self.nodes):
            o.u32(n + 8, self.nodes[k + 1] if k + 1 < NUM_LISTS else 0)
            members = [self.objects[i][0] for i in order[at:at + counts[k]]]
            at += counts[k]
            for x, y in zip(members, members[1:]):
                o.u32(x + 0x10, y)
            o.u32(n + 0xc, members[0] if members else 0)
            o.u32(n + 0x10, members[-1] if members else 0)
        o.u32(self.queue, self.nodes[0])
        o.u32(self.queue + 4, self.nodes[-1])
        o.u32(OBJECT_LIST, self.queue)
        o.u32(CLAN_LIST, self.nodes[1])
        o.u32(IS_LIST, self.nodes[2])
        order_ = (I32 * NUM_OBJECTS)(*(order + [0] * (NUM_OBJECTS - len(order))))
        p.probe_co_lists(NUM_LISTS, (I32 * NUM_LISTS)(*counts), order_)

    # Comparing.
    def statics(self, what):
        out = (U32 * 8)()
        self.b.probe.probe_co_statics(out)
        self.b.check(f'{what}: the statics', [hex(v) for v in self.b.words(STATICS, 8)],
                     [hex(v) for v in out])

    def take_log(self, what):
        b = self.b
        out = (I64 * (4 * 32768))()
        n = b.probe.probe_co_log(out, 32768)
        b.check(f'{what}: the port\'s log fits', n <= 32768, True)
        port = [tuple(out[4 * k:4 * k + 4]) for k in range(n)]
        orig = [tuple(u(v) for v in e) for e in b.log]
        b.log = []
        # A delete comes when the pass ends on the port (FIX (A)): the deletes compared apart.
        b.check(f'{what}: the calls', [e for e in orig if e[0] != 1], [e for e in port if e[0] != 1])
        deleted = sorted(e[1] for e in orig if e[0] == 1)
        b.check(f'{what}: the deletes', [hex(v) for v in deleted], [hex(e[1]) for e in sorted(port) if e[0] == 1])
        for e in orig:
            b.count({1: 'deletes', 2: 'handleStaticCollisions', 3: 'handleCollisions', 4: 'handleDestructions',
                     5: 'getStopInfos', 6: 'getExtentRadii'}[e[0]])
        # Each deleted object made again (the original's stand-in was never let go), its fields as they were.
        for addr in deleted:
            k = next(i for i, (a, _) in enumerate(self.objects) if a == addr)
            b.probe.probe_co_object_remake(self.objects[k][1])
            self.write_object(k)

    def compare(self, what, heaps=False):
        b, o, p = self.b, self.b.o, self.b.probe
        what = f'{self.name}: {what}'
        self.take_log(what)
        b.take(what)
        # The lists.
        out = (U32 * 64)()
        n = p.probe_co_lists_get(out)
        orig = []
        for node in self.nodes:
            orig += [o.r32(node + 0xc), o.r32(node + 0x10)]
        orig += [o.r32(a + 0x10) for a, _ in self.objects]
        b.check(f'{what}: the lists', [hex(v) for v in orig], [hex(v) for v in out[:n]])
        # The fields.
        sys_, grid, alert = (U32 * 8)(), (U32 * 0x12)(), (U32 * 3)()
        p.probe_co_fields(sys_, grid, alert)
        s = self.sys
        # +0x10 is set by the first checkObjects (before it, what the block held).
        offs = (0, 4, 8, 0xc, 0x10, 0x14, 0x1c) if self.grid_made else (0, 4, 8, 0xc, 0x14, 0x1c)
        port = list(sys_[:7]) if self.grid_made else list(sys_[:4]) + list(sys_[5:7])
        b.check(f'{what}: the system\'s fields', [hex(o.r32(s + k)) for k in offs], [hex(v) for v in port])
        g = o.r32(s)
        # The grid's constructor (inline in init) leaves maxObjects and +0x30 on to its first init.
        keep = range(0x12) if self.grid_made else [k for k in range(12) if k != 3]
        orig = b.words(g, 0x12) if g else [0] * 0x12
        b.check(f'{what}: the grid\'s fields', [hex(orig[k]) for k in keep], [hex(grid[k]) for k in keep])
        al = o.r32(GLOBAL_ALERT)
        b.check(f'{what}: the alerts\' fields', [hex(v) for v in (b.words(al, 3) if al else [0] * 3)],
                [hex(v) for v in alert])
        if al and o.r32(al):
            recs = (U32 * (4 * max(o.r32(al + 4), 1)))()
            m = p.probe_co_alerts(recs)
            b.check(f'{what}: the alerts', [hex(v) for v in b.words(o.r32(al), 4 * m)], [hex(v) for v in recs[:4 * m]])
            b.count('alerts', o.r32(al + 8))
        self.statics(what)
        # collisionHeap.
        heap = o.r32(COLLISION_HEAP)
        if heap:
            masks = [(g, 0x48)] if g else []
            masks += b.free_blocks(heap)
            b.compare_user_heap(f'{what}: collisionHeap', heap, p.probe_co_heap())
            b.heap_memory(f'{what}: collisionHeap', heap, p.probe_co_heap(), masks)
        if heaps:
            b.compare_system_heap(what)

    # The calls.
    def pair(self):
        rng = self.rng
        k1 = rng.randrange(NUM_OBJECTS)
        k2 = rng.randrange(NUM_OBJECTS) if rng.random() < 0.3 else self.neighbor(k1)
        return self.objects[k1], self.objects[k2]

    def closing(self):
        """Two mechs or vehicles a few units apart (the alerts' case), moved on the object map."""
        rng = self.rng
        k1 = rng.randrange(NUM_OBJECTS)
        k2 = (k1 + rng.randrange(1, NUM_OBJECTS)) % NUM_OBJECTS
        for k in (k1, k2):
            ints, f = self.state[k]
            self.state[k] = ((rng.choice((2, 3)),) + ints[1:], f)
        x, y, z = self.state[k1][1][:3]
        near = (f32(x + rng.uniform(-12, 12)), f32(y + rng.uniform(-12, 12)), z)
        if self.on_map(*near):
            self.move(k2, near)
        self.write_object(k1)
        self.write_object(k2)
        return self.objects[k1], self.objects[k2]

    def neighbor(self, k):
        """An object near k (the nearest of a few tries)."""
        x, y = self.state[k][1][:2]
        best = min((i for i in range(NUM_OBJECTS) if i != k),
                   key=lambda i: (self.state[i][1][0] - x) ** 2 + (self.state[i][1][1] - y) ** 2)
        return best if self.rng.random() < 0.7 else self.rng.randrange(NUM_OBJECTS)

    def float_answer(self, what, out):
        o = self.b.o
        a = fbits(f32(o.st0()))
        if a == 0:  # st0's Fraction drops a zero's sign: the register's
            top = (o.uc.reg_read(UC_X86_REG_FPSW) >> 11) & 7
            a = 0x80000000 if o.uc.reg_read(UC_X86_REG_FP0 + top)[1] & 0x8000 else 0
        self.b.check(f'{what}: the answer', hex(a), hex(out[0]))

    def op(self):
        b, o, p, rng = self.b, self.b.o, self.b.probe, self.rng
        out = (U32 * 4)()
        (a1, c1), (a2, c2) = self.pair()
        s = self.sys
        roll = rng.random()
        grid = o.r32(s)
        cfg = self.config
        squares = (cfg[0] * cfg[0]) & 0xffffffff
        if roll < 0.35 or not self.grid_made:
            b.call(CS_CHECK_OBJECTS, ecx=s)
            p.probe_co_call(0, None, None, 0, 0, 0, out)
            self.grid_made = True
            what = 'checkObjects'
        elif roll < 0.45:
            b.call(CS_DETECT, ecx=s, args=(a1, a2))
            p.probe_co_call(1, c1, c2, 0, 0, 0, out)
            what = 'detectCollision'
        elif roll < 0.55:
            b.call(CS_STATIC, ecx=s, args=(a1, a2))
            p.probe_co_call(2, c1, c2, 0, 0, 0, out)
            what = 'detectStaticCollision'
        elif roll < 0.63:
            if rng.random() < 0.6:
                (a1, c1), (a2, c2) = self.closing()
            add = rng.randrange(2)
            b.call(CS_ALERTS, ecx=s, args=(a1, a2, add))
            p.probe_co_call(3, c1, c2, add, 0, 0, out)
            what = f'checkCollisionAlerts({add})'
            self.float_answer(what, out)
        elif roll < 0.68:
            b.call(CS_IMPACT, ecx=s, args=(a1, a2))
            p.probe_co_call(4, c1, c2, 0, 0, 0, out)
            what = 'timeToImpact'
            self.float_answer(what, out)
        elif roll < 0.72:
            t = f32(rng.uniform(0, 5))
            b.call(CS_EXTENTS, ecx=s, args=(a1, a2, bits(t)))
            p.probe_co_call(5, c1, c2, 0, t, 0, out)
            what = 'checkExtents'
        elif roll < 0.75:
            b.call(CS_ALARUMS, ecx=s)
            p.probe_co_call(6, None, None, 0, 0, 0, out)
            what = 'checkAlarums'
        elif roll < 0.79:
            what = self.pending()
        elif roll < 0.80:
            a = b.call(CS_FIND_PENDING, ecx=s)
            c = p.probe_co_call(9, None, None, 0, 0, 0, out)
            t = f32(rng.uniform(0, 5))
            a2_ = s32(b.call(CS_ADD_PENDING, ecx=s, args=(a1, a2, bits(t))))
            c2_ = p.probe_co_call(10, c1, c2, 0, t, 0, out)
            b.check('the pending stubs', (a, a2_), (c, c2_))
            what = 'pending: findNextPending, addPendingCollision'
        elif roll < 0.84:
            dist, t = f32(rng.uniform(0, 300)), f32(rng.uniform(-1, 20))
            al = o.r32(GLOBAL_ALERT)
            a = s32(b.call(ALERT_ADD, ecx=al, args=(a1, a2, bits(dist), bits(t))))
            c = p.probe_co_call(11, c1, c2, 0, dist, t, out)
            what = 'addRecord'
            b.check(what, hex(u(a)), hex(u(c)))
        elif roll < 0.88:
            al = o.r32(GLOBAL_ALERT)
            n = o.r32(al + 4)
            start = rng.randrange(-1, n) if n else -1
            records = o.r32(al)
            ap = records + 16 * start if start >= 0 else 0
            # The object: one an alert names, most times.
            used = [o.r32(records + 16 * k + rng.randrange(2) * 4) for k in range(o.r32(al + 8))]
            pick = rng.choice(used) if used and rng.random() < 0.7 else a1
            k = next(i for i, (a, _) in enumerate(self.objects) if a == pick) if pick else 0
            a, c = self.objects[k]
            r = b.call(ALERT_FIND, ecx=al, args=(a, ap))
            got = p.probe_co_call(12, c, None, start, 0, 0, out)
            what = f'findAlert(start {start})'
            b.check(what, (r - records) // 16 if r else -1, got)
        elif roll < 0.89:
            b.call(ALERT_PURGE, ecx=o.r32(GLOBAL_ALERT))
            p.probe_co_call(13, None, None, 0, 0, 0, out)
            what = 'purgeRecords'
        elif roll < 0.92:
            index = rng.choice((rng.randrange(max(squares, 1)), squares, squares + rng.randrange(4)))
            a = s32(b.call(GRID_ADD_AT, ecx=grid, args=(index, a1)))
            c = p.probe_co_call(14, c1, None, index, 0, 0, out)
            what = f'add({index})'
            b.check(what, hex(u(a)), hex(u(c)))
        elif roll < 0.94:
            a = s32(b.call(GRID_ADD, ecx=grid, args=(a1,)))
            c = p.probe_co_call(15, c1, None, 0, 0, 0, out)
            what = 'add(object)'
            b.check(what, hex(u(a)), hex(u(c)))
        elif roll < 0.95:
            b.call(GRID_CREATE, ecx=grid)
            p.probe_co_call(16, None, None, 0, 0, 0, out)
            what = 'createGrid'
        elif roll < 0.96:
            x, y, z = f32(rng.uniform(-1e3, 1e3)), f32(rng.uniform(-1e3, 1e3)), rng.randrange(-50, 50)
            v = b.vec(x, y, float(z))
            a = s32(b.call(GRID_INIT, ecx=grid, args=(v,)))
            c = p.probe_co_call(17, None, None, z, x, y, out)
            what = 'init: the grid\'s'
            b.check(what, a, c)
        elif roll < 0.98:
            i = rng.randrange(max(squares, 1))
            b.call(GRID_CHECK, ecx=grid, args=(a1, o.r32(o.r32(grid + 0x14) + 4 * i)))
            p.probe_co_call(18, c1, None, i, 0, 0, out)
            what = f'checkGrid(square {i})'
        elif roll < 0.99:
            mc = cfg[4]
            n = rng.choice((0, 0, mc, max(mc - 1, 0), mc + 3))
            o.u32(STATICS + 0x14, n)
            p.probe_co_set_num_collisions(n)
            what = f'numCollisions: {n}'
        else:
            n = rng.choice((0x4b0, 0x4b0, rng.randrange(0, 40)))
            o.u32(grid + 0xc, n)
            p.probe_co_grid_max(n)
            what = f'maxObjects: the grid\'s, {n}'
        self.ops += 1
        b.count(what.split('(')[0].split(' ')[0].rstrip(':'))
        self.compare(what, heaps=self.ops % 25 == 0)

    def pending(self):
        """A pending list made up in the records, then processCollisions or removeCollisions on it."""
        b, o, p, rng = self.b, self.b.o, self.b.probe, self.rng
        mc = self.config[4]
        records = o.r32(self.sys + 4)
        chain = list(range(mc))
        rng.shuffle(chain)
        chain = chain[:rng.randrange(1, min(mc, 8) + 1)]
        for j, k in enumerate(chain):
            (x1, y1), (x2, y2) = self.pair()
            if rng.random() < 0.1:
                x1, y1 = 0, None
            if rng.random() < 0.1:
                x2, y2 = 0, None
            t = f32(rng.uniform(0, 3))
            nxt = chain[j + 1] if j + 1 < len(chain) else -1
            o.write(records + 16 * k, struct.pack('<IIfI', x1, x2, t, records + 16 * nxt if nxt >= 0 else 0))
            p.probe_co_record(k, y1, y2, t, nxt)
        o.u32(self.sys + 0xc, records + 16 * chain[0])
        p.probe_co_main_list(chain[0])
        if rng.random() < 0.7:
            b.call(CS_PROCESS, ecx=self.sys)
            p.probe_co_call(7, None, None, 0, 0, 0, (U32 * 4)())
            what = f'processCollisions ({len(chain)} records)'
        else:
            (a, c), _ = self.pair()
            k = rng.choice(chain)
            b.call(CS_REMOVE, ecx=self.sys, args=(a, records + 16 * k))
            p.probe_co_call(8, c, None, k, 0, 0, (U32 * 4)())
            what = f'removeCollisions (record {k})'
        # mainList set back to none, as the game leaves it (checkObjects clears it too).
        o.u32(self.sys + 0xc, 0)
        p.probe_co_main_list(-1)
        return what

    def round(self):
        rng = self.rng
        if rng.random() < 0.1:
            self.centers = [self.point() for _ in range(4)]
        if rng.random() < 0.15:
            self.set_types()
        for k in range(NUM_OBJECTS):
            if rng.random() < 0.5:
                self.move(k)
        self.deal()
        self.compare('the world changed')
        for _ in range(rng.randrange(1, 6)):
            self.op()

    def run(self, rounds):
        for _ in range(rounds):
            self.round()

    def teardown(self):
        b, o, p = self.b, self.b.o, self.b.probe
        b.call(CS_DESTROY, ecx=self.sys)
        b.call(CS_DELETE, args=(self.sys,))
        p.probe_co_destroy()
        o.u32(COLLISION_SYSTEM, 0)
        self.take_log(f'{self.name}: destroy')
        b.check(f'{self.name}: destroyed: collisionHeap and the alerts', (o.r32(COLLISION_HEAP), o.r32(GLOBAL_ALERT)),
                (0, 0))
        b.live = None
        b.extra_masks = [m for m in b.extra_masks if m[0] != self.sys]
        b.fresh.clear()
        b.call(OM_DESTROY, ecx=self.objmap)
        b.call(OM_DELETE, args=(self.objmap,))
        p.probe_mv_objmap(6, None, 0, 0)
        o.u32(OBJECT_MAP, 0)
        p.probe_co_clear()
        for addr in (OBJECT_LIST, CLAN_LIST, IS_LIST):
            o.u32(addr, 0)
        b.take(f'{self.name}: teardown')
        b.compare_system_heap(f'{self.name}: after teardown')


def made_up_config(rng):
    side = rng.randrange(1, 50)
    return (side, rng.randrange(1, 60), rng.choice((50, 128, 200, 333, 640, 1000)), rng.randrange(0, 2000),
            rng.randrange(1, 120), rng.randrange(0, 60), f32(rng.choice((250.0, 2000.0, 40000.0))),
            f32(rng.uniform(0, 5)), rng.randrange(0, 40), rng.randrange(0, 1 << 20))


def made_up_map(b, rng, name, rounds):
    """A made-up map in GameMap's place (the editor's init), its cells random, a session on it."""
    o, p = b.o, b.probe
    cols, rows = rng.randrange(2, 41), rng.randrange(2, 41)
    real = b.gamemap
    block = b.call(HEAP_MALLOC, ecx=b.sys_orig, args=(0x978,))
    b.call(SMAP_EDITOR_INIT, ecx=block, args=(cols, rows))
    c = p.probe_mv_editor_map(cols, rows)
    b.check(f'{name}: the made-up map\'s block', hex(block), hex(c))
    o.u32(GAME_MAP, block)
    # pathMap's block past its cols * rows bytes: what was there before (on the two sides, different).
    b.extra_masks = [(real, 0x978), (o.r32(block + 0x974) + cols * rows, -(cols * rows) % 4)]
    b.gamemap = block
    n = cols * rows
    cells = b''.join(struct.pack('<2I', rng.choice((0xffffc000, rng.randrange(1 << 32), 0x55554000 |
                                                    rng.randrange(1 << 14))) & ~0x2000, rng.randrange(1 << 32))
                     for _ in range(n))
    o.write(o.r32(block), cells)
    ctypes.memmove(p.probe_smap_cells(), cells, len(cells))
    s = Session(b, rng, f'{name} made-up {cols}x{rows}', made_up_config(rng))
    s.run(rounds)
    s.teardown()
    b.call(SMAP_DESTROY, ecx=block)
    b.call(HEAP_FREE, ecx=b.sys_orig, args=(block,))
    p.probe_mv_editor_map(0, 0)
    o.u32(GAME_MAP, real)
    b.gamemap = real
    b.extra_masks = []
    b.compare_system_heap(f'{name}: after the made-up map')


def run(names, rounds, seed):
    b = Collisions()
    rng = random.Random(seed)
    done = 0
    try:
        for name in names:
            r = b.load(name)
            if r == 0:
                config = REAL.get(name) or rng.choice(list(REAL.values()))
                s = Session(b, rng, name, config)
                s.run(rounds)
                s.teardown()
                made_up_map(b, rng, name, rounds // 2)
            b.unload(name, r == 0)
            done += 1
    except Fail as e:
        finish(False, f'FAIL: {e}')
    return b, done


MAPS = ('Achilles', 'Bakwoods', 'm0506')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    b, done = run(MAPS, rounds, 7301)
    seen = ', '.join(f'{k} {v}' for k, v in sorted(b.seen.items()))
    finish(True, f'{done} maps and their made-up ones, {rounds} rounds each ({seen}), {b.calls} calls into the '
                 f'original: the port matched the original')


if __name__ == '__main__':
    main()
