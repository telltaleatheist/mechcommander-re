"""The object lists and the block manager (docs/objects.md, "The object queue" and "The object blocks"), against the
original x86: ObjectQueueNode, ObjectQueue, IDString and the free functions, then ObjectBlockManager on the maps.

    .venv/bin/python tests/differential/test_objque.py [rounds] [how many maps, or all (the default)]

Stand-in objects (a vtable of stubs on the original's side, tests/probe_objque.cpp's QObj on the port's) log each
virtual call and answer what the test set. First random lists of them (block lists, the mech lists, others) in an
ObjectQueue, then random calls of every function with random arguments: after each, the answer (pointers by which
object they name), the calls logged in order, every list's name, block, links, first and last, every live object's
link and objectsInList compared. The world they read is set on both sides: the blocks on screen, the turn, the
switches, the home team, the event's window and camera, the terrain's vertex screen positions.
Then each map (loaded on both sides as test_terrain.py loads it): ObjectBlockManager::init with createObject stood in
for (a class for each type, as the test picks), then updateAllObjects, update(1) and destroy. Compared: the answers,
the calls (createObject, setPartId, setTerrainPosition, setDamage, SensorSystem::disable, the appearance's state,
Gate::destroyGate, the turret roster, update, the deleting destructor) in order, the lists and their objects, each
object's fields (part id, the class fields the block manager writes), vertexList, the heap's fields and memory.
Last Object.cpp: startObjects (once or twice; objectTypeManager already there, its init being test_objtypes'),
objects added to its lists, destroyObject on some (kill answering 0xbeaddead or not), endObjects. Compared: the
answers, the calls, the lists, objectList and the named lists (weaponList left dangling), the watchers, systemHeap.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32  # noqa: E402
from original import finish  # noqa: E402
from terrain import OBJECT_BLOCKS_DESTROY, OBJECT_BLOCKS_INIT, Fail, Terrains, bits, f32, maps  # noqa: E402

# The functions.
NODE_CTOR, NODE_INIT, ADD_NODE, TRAVERSE_NODE, REMOVE_NODE = 0x0068e220, 0x0068e1f0, 0x00674550, 0x006c2ae0, 0x00737b50
NODE_DESTROY, NODE_REMOVE, NODE_RENDER, NODE_UPDATE = 0x0068ea90, 0x0068ead0, 0x0068eb40, 0x0068ec10
NODE_FROM_EVENT, NODE_HANDLE, NODE_FIND, NODE_DATA = 0x0068ed00, 0x0068f2b0, 0x0068f2e0, 0x0068f380
ADD_LIST, FIND_LIST, TRAVERSE, Q_RENDER, Q_UPDATE = 0x0068e260, 0x0068e290, 0x00737b90, 0x0068e520, 0x0068e550
Q_FROM_EVENT, Q_HANDLE, Q_HANDLE_PART, Q_FIND = 0x0068e580, 0x0068e5f0, 0x0068e620, 0x0068e650
Q_FIND_ID, Q_FROM_PART, Q_IN_GROUP = 0x0068e6c0, 0x0068e720, 0x0068e890
BLOCK_IN_LIST, MOVER_IN_LIST, FROM_POS, ID_INIT, ID_EQUAL = 0x0068e4c0, 0x0068e4f0, 0x0068ea80, 0x007367b0, 0x00660050
OB_INIT, OB_UPDATE, OB_UPDATE_ALL, OB_DESTROY = OBJECT_BLOCKS_INIT, 0x0068dbc0, 0x0068dc90, OBJECT_BLOCKS_DESTROY
CREATE_OBJECT, SENSOR_DISABLE, DESTROY_GATE, TURRET_ROSTER = 0x0068dea0, 0x00659010, 0x006672b0, 0x00605aa0
# The globals.
OBJECT_LIST, CLAN_LIST, IS_LIST, MOVER_ROSTER, OBJECTS_IN_LIST = 0x007e3718, 0x007e371c, 0x007e3720, 0x007dfec0, \
    0x007e3714
TURN, RESTART_RENDER, MAX_DRAWN, EYE, HOME_TEAM = 0x007f09c0, 0x007d8714, 0x007f0954, 0x007f0918, 0x007e4944
SWITCHES = (0x007a1c38, 0x007a1c3c, 0x007a1c40, 0x00809418)  # update, renderTerrain, render, updateTerrain objects
USED_BLOCKS, MOVER_BLOCKS = 0x00809498, 0x008099cc
TOTAL_BLOCKS, TOTAL_VERTICES, BLOCK_OFFSETS, SCREEN_X, SCREEN_Y = 0x00809f18, 0x00809f1c, 0x00809f60, 0x00809f58, \
    0x00809f5c
VERTEX_LIST, MPLAYER = 0x007e3708, 0x007a9e2c
# Object.cpp: startObjects, endObjects, destroyObject; iconList, weaponList, objectTypeManager, objectWatchers.
START_OBJECTS, END_OBJECTS, DESTROY_OBJECT = 0x0068df00, 0x0068e320, 0x0068dec0
ICON_LIST, WEAPON_LIST, TYPE_MANAGER, WATCHERS = 0x007e3724, 0x007e3728, 0x007e373c, 0x007e3740
GONE = 0xbeaddead  # what kill answers when the object is gone

I32, I64, U64, F, P, S = ctypes.c_int32, ctypes.c_int64, ctypes.c_uint64, ctypes.c_float, ctypes.c_void_p, \
    ctypes.c_char_p
PI32, PI64, PU8 = ctypes.POINTER(I32), ctypes.POINTER(I64), ctypes.POINTER(ctypes.c_uint8)
SIGNATURES = {
    'probe_oq_reset': ([], None), 'probe_oq_unhook': ([], None), 'probe_oq_log': ([PI64, I32], I32),
    'probe_oq_obj_new': ([I32, I32, I32], P), 'probe_oq_obj_answers': ([P, PI32, F, F, P, P], None),
    'probe_oq_obj_image': ([P, S], None), 'probe_oq_obj_get': ([P, S, PI32, ctypes.POINTER(P)], None),
    'probe_oq_made': ([ctypes.POINTER(P), I32], I32), 'probe_oq_classes': ([PI32], None),
    'probe_oq_next_id': ([I32], None), 'probe_oq_template': ([I32, S, P], None),
    'probe_oq_type_new': ([I32, F, ctypes.POINTER(ctypes.c_uint32)], P), 'probe_oq_apptype_new': ([PI32], P),
    'probe_oq_app_new': ([I32, I32, ctypes.POINTER(F), F, F, P], P), 'probe_oq_camera_new': ([I32], P),
    'probe_oq_win_new': ([I32, I32, I32, P], P), 'probe_oq_event_new': ([I32, I32, P], P),
    'probe_oq_node_new': ([S], P), 'probe_oq_node_init': ([P, S, I32], None),
    'probe_oq_node_set': ([P, P, P, P, I32], None), 'probe_oq_node_get': ([P, S, ctypes.POINTER(P), PI32], None),
    'probe_oq_queue_new': ([], P), 'probe_oq_queue_set': ([P, P, P], None),
    'probe_oq_queue_get': ([P, ctypes.POINTER(P)], None), 'probe_oq_lists': ([P, P, P], None),
    'probe_oq_world': ([PI32, P], None), 'probe_oq_block_lists': ([PI32, PI32], None),
    'probe_oq_roster': ([I32, P], None), 'probe_oq_vertices': ([I32, I32, PI32, PI32, PI32], None),
    'probe_oq_objects_in_list': ([], I32), 'probe_oq_set_objects_in_list': ([I32], None),
    'probe_oq_call': ([I32, P, PI64, P], I64),
    'probe_ob_new': ([], P), 'probe_ob_init': ([P, S], I32), 'probe_ob_update': ([P, I32], I32),
    'probe_ob_update_all': ([P], None), 'probe_ob_destroy_all': ([P], None), 'probe_ob_destroy': ([P], None),
    'probe_ob_fields': ([P, ctypes.POINTER(U64)], None), 'probe_ob_list': ([P, I32], P),
    'probe_ob_vertex_list': ([], P),
    'probe_oq_obj_kill': ([P, I32], None), 'probe_oq_objects_reset': ([P], None),
    'probe_oq_start': ([I32, I32, I32], I32), 'probe_oq_end': ([], None), 'probe_oq_destroy_object': ([P], None),
    'probe_oq_objects': ([ctypes.POINTER(P), PI32], None),
}
M64 = (1 << 64) - 1
# The log's codes beyond the vtable slots: SensorSystem::disable, the appearance's +0x34, Gate::destroyGate, the
# turret roster, createObject.
SENSOR, APP_STATE, GATE, ROSTER, CREATE = 0x1001, 0x1002, 0x1003, 0x1004, 0x2000
APP_IDS, WIN_IDS = 1000000, 2000000  # the appearances' and windows' ids in the log (the objects' are below)
CLASSES = (0x10, 0x10, 0x15, 0x16, 0x1b, 0x1e, 0x1f, 0x18, 9, 0x14)


def s64(v):
    v &= M64
    return v - (1 << 64) if v >> 63 else v


class Queues(Terrains):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o, p = self.o, self.probe
        p.probe_oq_reset()
        self.o2p, self.p2o = {0: 0}, {0: 0}
        self.ids = {}       # the original's object (and appearance, window) address: its id in the log
        self.answers = {}   # the original's object: what its virtual functions answer
        self.log = []
        self.keep = []      # ctypes buffers the port holds pointers into
        self.tried, self.found = {}, {}  # each function's calls, and those that found an object
        self.float_slot = o.alloc(4)
        self.cell = o.alloc(8)

        def entry(ident, slot, a=0, b=0, c=0):
            self.log.append(tuple(v & M64 for v in (ident, slot, a, b, c)))
        self.entry = entry

        # The objects' vtable: each slot logs (object, slot, arguments) and answers.
        vt = self.obj_vtable = o.alloc(0x200)
        for slot in range(0, 0x200, 4):
            o.u32(vt + slot, 0x0e0f0000 + slot)  # a slot the test doesn't stand in for faults

        def obj(slot, fn, pops=0):
            o.stub_import(vt + slot, fn, pops)

        def ans(key):
            return lambda o: (entry(self.ids[o.ecx], SLOT[key]) or self.answers[o.ecx][key])
        SLOT = {'type': 0x10, 'update': 0x18, 'app': 0x20, 'control': 0x2c, 'group': 0x30, 'disabled': 0xb8,
                'destroyed': 0xbc, 'transport': 0x11c, 'visible': 0x18c}
        for key, slot in SLOT.items():
            obj(slot, ans(key))
        obj(0x0c, lambda o: entry(self.ids[o.ecx], 0x0c) or o.ecx, 4)
        obj(0x14, lambda o: entry(self.ids[o.ecx], 0x14) or self.answers[o.ecx].get('kill', 0) & 0xffffffff)
        obj(0x1c, lambda o: entry(self.ids[o.ecx], 0x1c), 0)
        obj(0x24, lambda o: entry(self.ids[o.ecx], 0x24, o.arg(0)), 4)

        def set_part(o):
            entry(self.ids[o.ecx], 0x3c, s32(o.arg(0)))
            o.u32(o.ecx + 0xc, o.arg(0))
        obj(0x3c, set_part, 4)

        def terrain_position(o):
            px, py = struct.unpack('<II', o.read(o.arg(0), 8))
            qx, qy = struct.unpack('<II', o.read(o.arg(1), 8))
            entry(self.ids[o.ecx], 0x78, px, py, s64(qx << 32 | qy))
        obj(0x78, terrain_position, 8)
        obj(0xc4, lambda o: entry(self.ids[o.ecx], 0xc4, o.arg(0)), 4)

        def damage(o, a):
            entry(self.ids[o.ecx], 0xc0)
            return self.answers[o.ecx]['damage']

        def distance(o, a):
            entry(self.ids[o.ecx], 0xd8, *struct.unpack('<III', o.read(a(0), 12)))
            return self.answers[o.ecx]['distance']
        o.u32(vt + 0xc0, self.float_stub(damage, 0))
        o.u32(vt + 0xd8, self.float_stub(distance, 4))

        # The appearances' vtable: getAppearanceType (+0x14), recalcBounds (+0x1c), the state (+0x34).
        avt = self.app_vtable = o.alloc(0x40)
        for slot in range(0, 0x40, 4):
            o.u32(avt + slot, 0x0e0e0000 + slot)
        o.stub_import(avt + 0x14, lambda o: entry(self.ids[o.ecx], 0x14) or self.answers[o.ecx]['type'], 0)
        o.stub_import(avt + 0x1c, lambda o: entry(self.ids[o.ecx], 0x1c, o.arg(0)), 4)
        o.stub_import(avt + 0x34, lambda o: entry(o.ecx, APP_STATE, o.arg(0), o.arg(1)), 8)
        # The windows': globalX (+0x38), globalY (+0x3c), the camera (+0x100).
        wvt = self.win_vtable = o.alloc(0x110)
        for slot in range(0, 0x110, 4):
            o.u32(wvt + slot, 0x0e0d0000 + slot)
        for slot, key in ((0x38, 'gx'), (0x3c, 'gy'), (0x100, 'camera')):
            o.stub_import(wvt + slot, (lambda s, k: lambda o: entry(self.ids[o.ecx], s) or self.answers[o.ecx][k])(
                slot, key), 0)
        # What the block manager reaches.
        o.stub_function(SENSOR_DISABLE, lambda o: entry(o.ecx, SENSOR))
        o.stub_function(DESTROY_GATE, lambda o: entry(self.ids[o.ecx], GATE, s32(o.arg(0))), 4)
        o.stub_function(TURRET_ROSTER, lambda o: entry(self.ids[o.arg(0)], ROSTER), 4)
        o.stub_function(CREATE_OBJECT, self.create)
        o.u32(MPLAYER, 0x0e0c0000)
        self.classes, self.templates, self.next_id = [9] * 0x1000, {}, 100000
        self.team = o.alloc(0x40)
        o.write(self.team, bytes(0x40))
        o.u32(HOME_TEAM, self.team)

    # Stand-ins.
    def float_stub(self, fn, pops):
        """A vtable slot answering a float: code calling a Python stub (fn(o, a), a(n) its stack argument n) that
        leaves the answer in a slot, then fld from it."""
        o = self.o
        cell = o.alloc(4)

        def run(o):
            value = fn(o, lambda n: o.arg(n + 1))
            o.write(self.float_slot, struct.pack('<f', value))
        o.stub_import(cell, run, 0)
        code = b'\xb8' + struct.pack('<I', o.r32(cell)) + b'\xff\xd0' + b'\xd9\x05' + struct.pack('<I', self.float_slot)
        code += (b'\xc2' + struct.pack('<H', pops)) if pops else b'\xc3'
        return o.code(code)

    def pair(self, orig, port):
        self.o2p[orig], self.p2o[port] = port, orig

    def name_of(self, port, what):
        if port not in self.p2o:
            raise Fail(f'{what}: the port names {port:#x}, nothing of the test\'s')
        return self.p2o[port]

    def new_object(self, ident, cls, part, image, answers, type_orig=0, app_orig=0):
        o, p = self.o, self.probe
        addr = o.alloc(0x200)
        img = bytearray(image)
        o.write(addr, img)
        o.u32(addr, self.obj_vtable)
        o.write(addr + 4, struct.pack('<i', cls))
        o.u32(addr + 8, 0)
        o.write(addr + 0xc, struct.pack('<i', part))
        o.u32(addr + 0x10, 0)
        o.u32(addr + 0x14, type_orig)
        for off in (0x18, 0x1c, 0x20, 0x24, 0x28, 0x2c, 0x30, 0x34):  # GameObject's own fields: 0 on both sides
            o.u32(addr + off, 0)
        port = p.probe_oq_obj_new(ident, cls, part)
        p.probe_oq_obj_image(port, bytes(img))
        self.ids[addr] = ident
        self.pair(addr, port)
        self.set_answers(addr, answers, type_orig, app_orig)
        return addr

    def set_answers(self, addr, a, type_orig, app_orig):
        a = dict(a, type=type_orig, app=app_orig)
        self.answers[addr] = a
        ints = (I32 * 7)(*[a[k] for k in ('update', 'control', 'group', 'disabled', 'destroyed', 'transport',
                                          'visible')])
        self.probe.probe_oq_obj_answers(self.o2p[addr], ints, a['damage'], a['distance'], self.o2p[type_orig] or None,
                                        self.o2p[app_orig] or None)

    def new_type(self, num, extent, levels):
        o = self.o
        addr = o.alloc(0x48)
        o.write(addr, bytes(0x48))
        o.write(addr + 4, struct.pack('<i', num))
        o.write(addr + 0x20, struct.pack('<f', extent))
        o.write(addr + 0x30, struct.pack('<5I', *levels))
        self.pair(addr, self.probe.probe_oq_type_new(num, extent, (ctypes.c_uint32 * 5)(*levels)))
        return addr

    def new_node(self, name):
        o = self.o
        addr = o.alloc(0x20)
        o.write(addr, b'\xcd' * 0x20)
        self.call(NODE_CTOR, ecx=addr, args=(self.cstr(name),))
        self.pair(addr, self.probe.probe_oq_node_new(name.encode()))
        return addr

    def new_queue(self):
        addr = self.o.alloc(8)
        self.o.write(addr, bytes(8))
        self.pair(addr, self.probe.probe_oq_queue_new())
        return addr

    def create(self, o):
        """createObject on the original's side: an object of the type's class from the class's template."""
        num = s32(o.arg(0))
        cls = self.classes[num] if 0 <= num < 0x1000 else 9
        image, type_orig = self.templates.get(cls, (bytes(0x200), 0))
        addr = o.alloc(0x200)
        o.write(addr, image)
        o.u32(addr, self.obj_vtable)
        o.write(addr + 4, struct.pack('<i', cls))
        for off in (8, 0xc, 0x10, 0x24, 0x30):
            o.u32(addr + off, 0)
        o.u32(addr + 0x14, type_orig)
        self.ids[addr] = self.next_id
        self.answers[addr] = dict(update=1, control=0, group=0, disabled=0, destroyed=0, transport=0, visible=0,
                                  damage=0.0, distance=0.0, type=type_orig, app=0)
        self.entry(self.next_id, CREATE, num)
        self.made_orig.append(addr)
        self.next_id += 1
        return addr

    # The logs.
    def port_log(self):
        room = 1 << 18
        out = (I64 * (5 * room))()
        n = self.probe.probe_oq_log(out, room)
        if n > room:
            raise Fail(f'the port logged {n} calls, past the test\'s room')
        rows = []
        for i in range(n):
            ident, slot, a, b, c = (v & M64 for v in out[5 * i:5 * i + 5])
            # Pointers in the port's log named by the original's: an event (handleEvent), a camera (recalcBounds).
            if (slot == 0x24 and ident < APP_IDS) or (slot == 0x1c and APP_IDS <= ident < WIN_IDS):
                a = self.name_of(a, f'log {ident} {slot:#x}') & M64
            rows.append((ident, slot, a, b, c))
        return rows

    def compare_logs(self, what):
        a, c = self.log, self.port_log()
        self.log = []
        if a != c:
            k = next((i for i in range(min(len(a), len(c))) if a[i] != c[i]), min(len(a), len(c)))
            show = lambda rows: [tuple(hex(v) for v in r) for r in rows[k:k + 4]]  # noqa: E731
            raise Fail(f'{what}: the calls differ at {k} ({len(a)} original, {len(c)} port): original {show(a)}, '
                       f'port {show(c)}')
        return len(a)

    # The state.
    def orig_node(self, addr):
        o = self.o
        return o.read(addr, 8), o.r32(addr + 8), o.r32(addr + 0xc), o.r32(addr + 0x10), s32(o.r32(addr + 0x14))

    def port_node(self, addr):
        name = ctypes.create_string_buffer(8)
        ptrs, block = (P * 3)(), I32()
        self.probe.probe_oq_node_get(self.o2p[addr], name, ptrs, ctypes.byref(block))
        return (name.raw, *[self.name_of(v or 0, f'node {addr:#x}') for v in ptrs], block.value)

    def port_object(self, addr):
        img, fields, nxt = ctypes.create_string_buffer(0x200), (I32 * 5)(), P()
        self.probe.probe_oq_obj_get(self.o2p[addr], img, fields, ctypes.byref(nxt))
        return img.raw, list(fields), self.name_of(nxt.value or 0, f'object {self.ids[addr]}: its next')

    def compare_object(self, addr, what, image=False):
        o = self.o
        img, fields, nxt = self.port_object(addr)
        orig = [s32(o.r32(addr + off)) for off in (4, 0xc, 0x24, 0x30)] + [self.ids[addr]]
        self.check(f'{what}: object {self.ids[addr]} class, part id, +0x24, status', orig, fields)
        self.check(f'{what}: object {self.ids[addr]} next', hex(o.r32(addr + 0x10)), hex(nxt))
        if image:
            a, c = o.read(addr + 0x38, 0x200 - 0x38), img[0x38:]
            if a != c:
                k = next(i for i in range(len(a)) if a[i] != c[i])
                raise Fail(f'{what}: object {self.ids[addr]} +{0x38 + k:#x}: original {a[k:k + 8].hex()}, port '
                           f'{c[k:k + 8].hex()}')

    def compare_state(self, what, queue, nodes, objects):
        for n in nodes:
            self.check(f'{what}: list {n:#x}', [self.orig_node(n)], [self.port_node(n)])
        ptrs = (P * 2)()
        self.probe.probe_oq_queue_get(self.o2p[queue], ptrs)
        self.check(f'{what}: the queue', [self.o.r32(queue), self.o.r32(queue + 4)],
                   [self.name_of(v or 0, 'the queue') for v in ptrs])
        for a in objects:
            self.compare_object(a, what)
        self.check(f'{what}: objectsInList', s32(self.o.r32(OBJECTS_IN_LIST)), self.probe.probe_oq_objects_in_list())

    def chain(self, head, limit=2000):
        out, at = [], head
        while at and len(out) < limit:
            out.append(at)
            at = self.o.r32(at + 0x10)
        return out

    # ---- The lists, at random.
    def random_lists(self, rng, rounds):
        o, p = self.o, self.probe
        calls = 0
        for world in range(max(1, rounds // 100)):
            self.log, _ = [], self.port_log()
            # Types, appearance types, appearances, cameras, windows, events.
            types = [0] + [self.new_type(rng.randrange(-2, 40), f32(rng.uniform(0, 300)),
                                         [rng.randrange(0, 50) for _ in range(5)]) for _ in range(6)]
            apptypes = [0]
            for _ in range(4):
                bounds = [rng.randrange(-60, 0), rng.randrange(-60, 0), rng.randrange(0, 60), rng.randrange(0, 60)]
                if rng.random() < 0.3:
                    bounds = [0, 0, 0, 0]
                addr = o.alloc(0x30)
                o.write(addr, bytes(0x1c) + struct.pack('<4i', *bounds))
                self.pair(addr, p.probe_oq_apptype_new((I32 * 4)(*bounds)))
                apptypes.append(addr)
            apps = [0]
            for k in range(12):
                field08 = rng.choice((0, 1, 1, 1))
                bx, by = rng.randrange(0, 160), rng.randrange(0, 120)
                bounds = [f32(v) for v in (bx, by, bx + rng.randrange(0, 80), by + rng.randrange(0, 80))]
                sx, sy = f32(rng.randrange(0, 200) + rng.choice((0, 0.5))), f32(rng.randrange(0, 160))
                t = rng.choice(apptypes)
                addr = o.alloc(0x40)
                o.write(addr, bytes(0x40))
                o.u32(addr, self.app_vtable)
                o.u32(addr + 8, field08)
                o.write(addr + 0x14, struct.pack('<2f', sx, sy))
                o.write(addr + 0x28, struct.pack('<4f', *bounds))
                ident = APP_IDS + 100 * world + k
                port = p.probe_oq_app_new(ident, field08, (F * 4)(*bounds), sx, sy, self.o2p[t] or None)
                self.ids[addr] = ident
                self.answers[addr] = {'type': t}
                self.pair(addr, port)
                apps.append(addr)
            cameras = []
            for scale in (1, 100):
                addr = o.alloc(0x100)
                o.write(addr, bytes(0x100))
                o.u32(addr + 0xe0, scale)
                self.pair(addr, p.probe_oq_camera_new(scale))
                cameras.append(addr)
            windows = []
            for k in range(3):
                gx, gy, cam = rng.randrange(0, 40), rng.randrange(0, 40), rng.choice(cameras + [0])
                addr = o.alloc(0x40)
                o.write(addr, bytes(0x40))
                o.u32(addr, self.win_vtable)
                ident = WIN_IDS + 10 * world + k
                self.ids[addr] = ident
                self.answers[addr] = {'gx': gx, 'gy': gy, 'camera': cam}
                self.pair(addr, p.probe_oq_win_new(ident, gx, gy, self.o2p[cam] or None))
                windows.append(addr)
            events = []
            for _ in range(10):
                x, y, w = rng.randrange(0, 220), rng.randrange(0, 180), rng.choice(windows)
                addr = o.alloc(0x60)
                o.write(addr, bytes(0x60))
                o.write(addr + 0x24, struct.pack('<ii', x, y))
                o.u32(addr + 0x38, w)
                self.pair(addr, p.probe_oq_event_new(x, y, self.o2p[w]))
                events.append(addr)
            # The terrain's vertices: 6 blocks of 16, some off screen.
            blocks, verts = 6, 16
            offsets = [b * verts for b in range(blocks)]
            sxs = [rng.choice((0x11111111, rng.randrange(0, 200))) for _ in range(blocks * verts)]
            sys_ = [rng.randrange(0, 100) for _ in range(blocks * verts)]
            arrays = []
            for values in (offsets, sxs, sys_):
                a = o.alloc(4 * len(values))
                o.write(a, struct.pack(f'<{len(values)}i', *values))
                arrays.append(a)
            o.u32(TOTAL_BLOCKS, blocks)
            o.u32(TOTAL_VERTICES, verts)
            for g, a in zip((BLOCK_OFFSETS, SCREEN_X, SCREEN_Y), arrays):
                o.u32(g, a)
            port_arrays = [(I32 * len(v))(*v) for v in (offsets, sxs, sys_)]
            self.keep.append(port_arrays)
            p.probe_oq_vertices(blocks, verts, *port_arrays)
            # The objects.
            objects = []
            for k in range(60):
                cls = rng.choice((0x10, 0x10, 0x14, 0x18, 0x18, 9, 2, 0, -1, 0x1b))
                block = rng.randrange(0, 5)
                part = rng.choice((0, 0x100, 0x200 + rng.randrange(0, 40), 0x1000 + block * 3200 + rng.randrange(0, 3200),
                                   0x1000 + block * 3200 + rng.randrange(0, 8)))
                image = bytearray(rng.randrange(256) for _ in range(0x200))
                bx, by = rng.randrange(0, 160), rng.randrange(0, 120)
                struct.pack_into('<4f', image, 0x94, bx, by, bx + rng.randrange(0, 100), by + rng.randrange(0, 100))
                struct.pack_into('<ii', image, 0x3c, rng.randrange(-2, verts + 2), rng.randrange(-2, blocks + 2))
                struct.pack_into('<i', image, 0x4c, rng.choice((5, 5, 6, 0)))
                answers = dict(update=rng.choice((0, 1, 1, 1)), control=rng.choice((0, 1)), group=rng.randrange(-1, 33),
                               disabled=rng.choice((0, 0, 1)), destroyed=rng.choice((0, 0, 1)),
                               transport=rng.choice((0, 0, 0, 1)), visible=rng.randrange(-5, 25),
                               damage=f32(rng.choice((0, 1.5, 7.99, 255, 300.25, -3))),
                               distance=f32(rng.uniform(0, 500)))
                addr = self.new_object(1000 * world + k + 1, cls, part, bytes(image), answers, rng.choice(types),
                                       rng.choice(apps))
                objects.append(addr)
            # MoverRoster cleared (a port object an earlier world deleted may share a new one's address).
            o.write(MOVER_ROSTER, bytes(4 * 0xe00))
            for k in range(0xe00):
                p.probe_oq_roster(k, None)
            roster = {}
            for a in rng.sample(objects, 10):  # some movers by part id
                part = s32(o.r32(a + 0xc))
                if 0x200 <= part < 0x1000:
                    o.u32(MOVER_ROSTER + 4 * (part - 0x200), a)
                    p.probe_oq_roster(part - 0x200, self.o2p[a])
                    roster[part - 0x200] = a
            # The lists: block lists and others, objects shared out among them.
            names = [f'{k}Blk{b}' for b in range(5) for k in 'TR'] + ['DEFAULT', 'misc', 'CLANMECH', 'ISMECH']
            nodes = []
            for k in range(14):
                name = rng.choice(names)
                n = self.new_node(name)
                block = int(name[4:]) if name[1:4] == 'Blk' else rng.randrange(-1, 5)
                o.write(n + 0x14, struct.pack('<i', block))
                p.probe_oq_node_set(self.o2p[n], None, None, None, block)
                nodes.append(n)
            free = list(objects)
            rng.shuffle(free)
            for n in nodes:
                for _ in range(rng.randrange(0, 8)):
                    if free:
                        self.both(0, n, (free.pop(),))
            queue = self.new_queue()
            clan, inner = nodes[-2], nodes[-1]
            for n in nodes[:-4]:
                self.both(11, queue, (n,))
            o.u32(OBJECT_LIST, queue)
            o.u32(CLAN_LIST, clan)
            o.u32(IS_LIST, inner)
            p.probe_oq_lists(self.o2p[queue], self.o2p[clan], self.o2p[inner])
            self.world(rng, cameras)
            self.compare_logs(f'world {world}: the lists made')
            self.compare_state(f'world {world}: the lists made', queue, nodes, objects)
            dead = set()
            for r in range(rounds if world == 0 else 100):
                if rng.random() < 0.05:
                    self.world(rng, cameras)
                what = f'world {world} round {r}'
                fn = self.random_call(rng, queue, nodes, objects, dead, events, clan, inner)
                calls += 1
                for row in self.log:
                    if row[1] == 0x0c and row[0] < APP_IDS:
                        dead.add(row[0])
                # A mover deleted leaves the roster (as the game's does; the port would call into freed memory).
                for k, a in list(roster.items()):
                    if self.ids[a] in dead:
                        o.u32(MOVER_ROSTER + 4 * k, 0)
                        p.probe_oq_roster(k, None)
                        del roster[k]
                self.compare_logs(f'{what} (call {fn})')
                self.compare_state(f'{what} (call {fn})', queue, nodes, [a for a in objects if self.ids[a] not in dead])
            # The vertex tables taken back (the maps' set their own).
            for g in (TOTAL_BLOCKS, TOTAL_VERTICES, BLOCK_OFFSETS, SCREEN_X, SCREEN_Y, OBJECT_LIST, CLAN_LIST,
                      IS_LIST):
                o.u32(g, 0)
            p.probe_oq_vertices(0, 0, None, None, None)
            p.probe_oq_lists(None, None, None)
        return calls

    def world(self, rng, cameras):
        o, p = self.o, self.probe
        w = [rng.randrange(0, 12), rng.choice((0, 0, 0, 0, 1)), rng.choice((0, 0, 0, 0, 1))] + \
            [rng.choice((0, 1, 1)) for _ in range(4)] + [rng.choice((-1, 0, 1))]
        for addr, v in zip((TURN, RESTART_RENDER, MAX_DRAWN) + SWITCHES, w):
            o.write(addr, struct.pack('<i', v))
        o.write(self.team + 8, struct.pack('<i', w[7]))
        eye = rng.choice(cameras)
        o.u32(EYE, eye)
        p.probe_oq_world((I32 * 8)(*w), self.o2p[eye])
        used = rng.sample(range(-1, 6), rng.randrange(0, 8)) if rng.random() < 0.3 else rng.sample(range(6), rng.randrange(3, 7))
        if rng.random() < 0.9:
            used.append(-1)
        used = (used + [rng.randrange(0, 6) for _ in range(0x144)])[:0x144]
        mover = (sorted(rng.sample(range(6), 3)) + [-1] + [0] * 0x144)[:0x144]
        o.write(USED_BLOCKS, struct.pack('<324i', *used))
        o.write(MOVER_BLOCKS, struct.pack('<324i', *mover))
        p.probe_oq_block_lists((I32 * 0x144)(*used), (I32 * 0x144)(*mover))
        n = rng.randrange(0, 50)
        o.u32(OBJECTS_IN_LIST, n)
        p.probe_oq_set_objects_in_list(n)

    def membership(self, queue, nodes):
        """What is on a list (from any node's first, or a node's last) and which nodes are on the queue."""
        o = self.o
        held = set()
        for n in nodes:
            held.update(self.chain(o.r32(n + 0xc)))
            held.add(o.r32(n + 0x10))
        listed, at = set(), o.r32(queue)
        while at and at not in listed:
            listed.add(at)
            at = o.r32(at + 8)
        listed.add(o.r32(queue + 4))
        return held, listed

    def random_call(self, rng, queue, nodes, objects, dead, events, clan, inner):
        o = self.o
        held, listed = self.membership(queue, nodes)
        alive = [a for a in objects if self.ids[a] not in dead]
        free = [a for a in alive if a not in held]
        on_list = [a for a in alive if a in held]
        node = rng.choice(nodes)
        ev = rng.choice(events)
        fn = rng.choice(range(28))
        if fn == 16 and (o.r32(queue) == 0):
            fn = 17
        if fn == 3 and rng.random() < 0.7:
            fn = 5
        args = ()
        if fn == 0:
            args = (rng.choice(free) if free and rng.random() < 0.9 else 0,)
        elif fn in (1, 13):
            args = (rng.choice(on_list) if on_list and rng.random() < 0.85 else 0,)
        elif fn == 2:
            members = self.chain(o.r32(node + 0xc))
            if not members:
                fn, args = 6, ()
            else:
                k = rng.randrange(len(members))
                prev = members[k - 1] if k else 0
                if rng.random() < 0.05:
                    prev = 0
                args = (prev, members[k])
        elif fn == 4:
            members = self.chain(o.r32(node + 0xc))
            args = (rng.choice(members) if members and rng.random() < 0.7 else rng.choice(alive + [0]),)
        elif fn in (7, 8):
            args = (ev, rng.choice((0, 1)))
        elif fn in (9, 19):
            args = tuple(bits(f32(rng.uniform(-500, 500))) for _ in range(3)) + (bits(f32(rng.choice((100000.0, rng.uniform(0, 400))))),)
        elif fn == 11:
            spare = [n for n in nodes if n not in listed]
            args = (rng.choice(spare) if spare and rng.random() < 0.9 else 0,)
        elif fn == 12:
            args = (rng.choice([f'{k}Blk{b}' for b in range(6) for k in 'TR'] + ['DEFAULT', 'misc', 'nope', '', 'DEFAULTX']),)
        elif fn in (16, 17):
            args = (ev,)
        elif fn == 18:
            args = (rng.choice([s32(o.r32(a + 0xc)) for a in alive] + [0, 0x150, 0x9999]), ev)
        elif fn == 20:
            args = (rng.randrange(-2, 40),)
        elif fn == 21:
            args = (rng.choice([s32(o.r32(a + 0xc)) for a in alive] + [0, 0x1ff, 0x200, 0x1000 + 3200 * 7]),)
        elif fn == 22:
            group = rng.choice((0, 500, 501, 502, rng.randrange(1, 0x21), rng.randrange(0x149, 0x169),
                                rng.randrange(0xa5, 0xc5), 0x21, 0x200))
            lst = clan if (0xa5 <= group < 0xc5 or group == 501) else inner
            members = self.chain(o.r32(lst + 0xc))
            args = (rng.choice(members) if members and rng.random() < 0.5 else 0, group)
        elif fn in (23, 24):
            args = (rng.randrange(-2, 8),)
        elif fn == 25:
            args = (bits(f32(rng.uniform(-9, 9))), bits(f32(rng.uniform(-9, 9))))
        elif fn in (26, 27):
            alphabet = 'TBlkR01DEF'
            args = (bytes(rng.choice(b'TBlkR01\0') for _ in range(8)),
                    ''.join(rng.choice(alphabet) for _ in range(rng.randrange(0, 11))))
        self.both(fn, queue if 11 <= fn <= 22 else node, args)
        return fn

    def hit(self, fn, r):
        if r:
            self.found[fn] = self.found.get(fn, 0) + 1

    def both(self, fn, self_addr, args):
        """Function fn (probe_oq_call's numbers) on both sides; the answers compared."""
        o, p = self.o, self.probe
        port_args = [0] * 6
        port_self = self.o2p.get(self_addr)
        cell = self.cell
        f = (I64 * 2)()
        self.tried[fn] = self.tried.get(fn, 0) + 1
        what = f'call {fn} {[hex(a) if isinstance(a, int) else a for a in args]}'
        if fn in (0, 4, 11, 20, 21, 23, 24):
            a = s32(args[0]) if fn in (20, 21, 23, 24) else args[0]
            addr = {0: ADD_NODE, 4: NODE_REMOVE, 11: ADD_LIST, 20: Q_FIND_ID, 21: Q_FROM_PART, 23: BLOCK_IN_LIST,
                    24: MOVER_IN_LIST}[fn]
            r = self.call(addr, ecx=self_addr if fn < 23 else 0, args=(a & 0xffffffff,))
            port_args[0] = a if fn in (20, 21, 23, 24) else self.o2p[a]
            c = p.probe_oq_call(fn, port_self, (I64 * 6)(*port_args), f)
            if fn in (4, 23, 24):
                self.check(what, s32(r), c)
            elif fn == 11:
                pass  # void
            else:
                self.check(what, hex(r), hex(self.name_of(c & M64, what) if fn != 0 or c else 0))
                self.hit(fn, r)
        elif fn in (1, 13):
            o.u32(cell, args[0])
            r = self.call(TRAVERSE_NODE if fn == 1 else TRAVERSE, ecx=self_addr, args=(cell,))
            port_args[0] = self.o2p[args[0]]
            c = p.probe_oq_call(fn, port_self, (I64 * 6)(*port_args), f)
            self.check(what, [hex(r), hex(o.r32(cell))],
                       [hex(self.name_of(c & M64, what)), hex(self.name_of(f[0] & M64, what))])
        elif fn == 2:
            self.call(REMOVE_NODE, ecx=self_addr, args=args)
            port_args[:2] = [self.o2p[args[0]], self.o2p[args[1]]]
            p.probe_oq_call(fn, port_self, (I64 * 6)(*port_args), f)
        elif fn in (3, 5, 6, 14, 15):
            addr = {3: NODE_DESTROY, 5: NODE_RENDER, 6: NODE_UPDATE, 14: Q_RENDER, 15: Q_UPDATE}[fn]
            self.call(addr, ecx=self_addr)
            p.probe_oq_call(fn, port_self, (I64 * 6)(*port_args), f)
        elif fn in (7, 8, 16, 17, 18):
            if fn == 18:
                part, ev = args
                r = self.call(Q_HANDLE_PART, ecx=self_addr, args=(part & 0xffffffff, ev))
                port_args[:2] = [part & 0xffffffff, self.o2p[ev]]
            else:
                ev = args[0]
                addr = {7: NODE_FROM_EVENT, 8: NODE_HANDLE, 16: Q_FROM_EVENT, 17: Q_HANDLE}[fn]
                r = self.call(addr, ecx=self_addr, args=(ev, args[1]) if fn == 7 else (ev,))
                port_args[0] = self.o2p[ev]
                if fn == 7:
                    port_args[1] = args[1]
            c = p.probe_oq_call(fn, port_self, (I64 * 6)(*port_args), f)
            self.check(what, hex(r), hex(self.name_of(c & M64, what)))
            self.hit(fn, r)
        elif fn in (9, 19):
            x, y, z, d = args
            if fn == 9:
                o.u32(cell, d)
                r = self.call(NODE_FIND, ecx=self_addr, args=(x, y, z, cell))
            else:
                r = self.call(Q_FIND, ecx=self_addr, args=(x, y, z))
            port_args[:4] = [x, y, z, d]
            c = p.probe_oq_call(fn, port_self, (I64 * 6)(*port_args), f)
            self.check(what, hex(r), hex(self.name_of(c & M64, what)))
            self.hit(fn, r)
            if fn == 9:
                self.check(f'{what}: the distance', hex(o.r32(cell)), hex(f[0] & 0xffffffff))
        elif fn == 10:
            buf = o.alloc(0x900)
            o.write(buf, b'\xab' * 0x900)
            r = self.call(NODE_DATA, ecx=self_addr, args=(buf,))
            port = ctypes.create_string_buffer(b'\xab' * 0x900, 0x900)
            port_args[0] = ctypes.addressof(port)
            c = p.probe_oq_call(fn, port_self, (I64 * 6)(*port_args), f)
            self.check(what, s32(r), c)
            self.check(f'{what}: the data', o.read(buf, 0x900).hex(), port.raw.hex())
        elif fn == 12:
            r = self.call(FIND_LIST, ecx=self_addr, args=(self.cstr(args[0]),))
            name = ctypes.create_string_buffer(args[0].encode())
            port_args[0] = ctypes.addressof(name)
            c = p.probe_oq_call(fn, port_self, (I64 * 6)(*port_args), f)
            self.check(what, hex(r), hex(self.name_of(c & M64, what)))
            self.hit(fn, r)
        elif fn == 22:
            after, group = args
            r = self.call(Q_IN_GROUP, ecx=self_addr, args=(after, group & 0xffffffff))
            port_args[:2] = [self.o2p[after], group]
            c = p.probe_oq_call(fn, port_self, (I64 * 6)(*port_args), f)
            self.check(what, hex(r), hex(self.name_of(c & M64, what)))
            self.hit(fn, r)
        elif fn == 25:
            r = self.call(FROM_POS, args=args)
            port_args[:2] = list(args)
            c = p.probe_oq_call(fn, None, (I64 * 6)(*port_args), f)
            self.check(what, hex(r), hex(self.name_of(c & M64, what)))
            self.hit(fn, r)
        elif fn in (26, 27):
            ident, name = args
            buf = o.alloc(16)
            o.write(buf, ident + b'\xee' * 8)
            r = self.call(ID_INIT if fn == 26 else ID_EQUAL, ecx=buf, args=(self.cstr(name),))
            port = ctypes.create_string_buffer(ident, 8)
            text = ctypes.create_string_buffer(name.encode())
            port_args[:2] = [ctypes.addressof(port), ctypes.addressof(text)]
            c = p.probe_oq_call(fn, None, (I64 * 6)(*port_args), f)
            if fn == 26:
                self.check(f'{what} {name!r}', o.read(buf, 8).hex(), port.raw[:8].hex())
            else:
                self.check(f'{what} {ident!r} == {name!r}', 1 if r & 0xff else 0, 1 if c else 0)

    # ---- The block manager on a map.
    def setup_classes(self, rng):
        o, p = self.o, self.probe
        self.classes = [rng.choice(CLASSES) for _ in range(0x1000)]
        self.classes[0x1c0] = 0x18
        p.probe_oq_classes((I32 * 0x1000)(*self.classes))
        for cls in sorted(set(CLASSES)):
            image = bytearray(rng.randrange(256) for _ in range(0x200))
            image[:0x38] = bytes(0x38)
            app = o.alloc(0x40)
            o.write(app, bytes(0x40))
            o.u32(app, self.app_vtable)
            struct.pack_into('<I', image, 0x88, app)
            struct.pack_into('<I', image, 0x10c, rng.choice((0, 0x0e0b0000 + cls)))
            levels = [rng.randrange(0, 40) for _ in range(5)]
            t = self.new_type(cls, 10.0, levels)
            self.templates[cls] = (bytes(image), t)
            p.probe_oq_template(cls, bytes(image), self.o2p[t])

    def blocks_on(self, name):
        o, p = self.o, self.probe
        self.made_orig = []
        self.log, _ = [], self.port_log()
        p.probe_oq_next_id(self.next_id)
        # objectList with its first list (the turrets' and gates'), as startObjects makes it.
        queue = self.new_queue()
        first = self.new_node('DEFAULT')
        self.both(11, queue, (first,))
        o.u32(OBJECT_LIST, queue)
        p.probe_oq_lists(self.o2p[queue], None, None)
        m = o.alloc(0x18)
        o.write(m, bytes(0x18))
        pm = p.probe_ob_new()
        saved = {a: o.stubs.pop(a) for a in (OB_INIT, OB_DESTROY)}
        try:
            a = s32(self.call(OB_INIT, ecx=m, args=(self.cstr(name),)))
            c = p.probe_ob_init(pm, name.encode())
            self.check(f'{name}: init', a, c)
            made = self.pair_made(name)
            calls = self.compare_logs(f'{name}: init')
            self.compare_blocks(f'{name}: init', m, pm, queue, made, image=True)
            heap = self.heap_check(f'{name}: init', m, pm)
            self.check(f'{name}: vertexList (freed)', o.r32(VERTEX_LIST) == 0, not p.probe_ob_vertex_list())
            self.call(OB_UPDATE_ALL, ecx=m)
            p.probe_ob_update_all(pm)
            calls += self.compare_logs(f'{name}: updateAllObjects')
            a, c = s32(self.call(OB_UPDATE, ecx=m, args=(1,))), p.probe_ob_update(pm, 1)
            self.check(f'{name}: update(1) again', a, c)
            calls += self.compare_logs(f'{name}: update(1) again')
            self.compare_blocks(f'{name}: update(1) again', m, pm, queue, made)
            self.heap_check(f'{name}: update(1) again', m, pm)
            self.call(OB_DESTROY, ecx=m)
            p.probe_ob_destroy(pm)
            calls += self.compare_logs(f'{name}: destroy')
            self.check(f'{name}: destroy: the heap', o.r32(m + 4), 0)
            nodes = self.queue_nodes(queue)
            self.check(f'{name}: the lists left', [self.o.read(n, 8) for n in nodes], [b'DEFAULT\0'])
            self.compare_state(f'{name}: destroy', queue, nodes, [])
            self.next_id += len(made)
        finally:
            o.stubs.update(saved)
            o.u32(OBJECT_LIST, 0)
            p.probe_oq_lists(None, None, None)
        return len(made), calls, heap

    def pair_made(self, name):
        n = len(self.made_orig)
        out = (P * (n + 1))()
        c = self.probe.probe_oq_made(out, n + 1)
        self.check(f'{name}: objects made', n, c)
        for addr, port in zip(self.made_orig, out):
            self.pair(addr, port)
        return list(self.made_orig)

    def queue_nodes(self, queue):
        out, at = [], self.o.r32(queue)
        while at and len(out) < 5000:
            out.append(at)
            at = self.o.r32(at + 8)
        return out

    def compare_blocks(self, what, m, pm, queue, made, image=False):
        o, p = self.o, self.probe
        nodes = self.queue_nodes(queue)
        # The port's lists named by the original's, in the queue's order.
        port_at = self.o2p[queue]
        ptrs = (P * 2)()
        p.probe_oq_queue_get(port_at, ptrs)
        at, k = ptrs[0], 0
        while at:
            if k >= len(nodes):
                raise Fail(f'{what}: the port\'s queue has more lists than the original\'s {len(nodes)}')
            if nodes[k] not in self.o2p or self.o2p[nodes[k]] != at:
                self.pair(nodes[k], at)
            name, nptrs, block = ctypes.create_string_buffer(8), (P * 3)(), I32()
            p.probe_oq_node_get(at, name, nptrs, ctypes.byref(block))
            at, k = nptrs[0], k + 1
        self.check(f'{what}: lists on the queue', len(nodes), k)
        self.compare_state(what, queue, nodes, [])
        listed = set()
        for n in nodes:
            ch = self.chain(o.r32(n + 0xc), 1 << 16)
            listed.update(ch)
        self.check(f'{what}: objects on the lists', len(made), len(listed & set(made)))
        for a in made:
            self.compare_object(a, what, image=image)
        # Each block's two lists.
        packets = (o.r32(m) - 0x5600) // 0x18
        lists = o.r32(m + 8)
        for i in range(2 * packets):
            a, c = o.r32(lists + 4 * i), p.probe_ob_list(pm, i) or 0
            self.check(f'{what}: list {i}', hex(a), hex(self.name_of(c, f'{what}: list {i}')))

    def heap_check(self, what, m, pm):
        o, p = self.o, self.probe
        out = (U64 * 5)()
        p.probe_ob_fields(pm, out)
        self.check(f'{what}: heapSize', o.r32(m), out[0])
        oh = o.r32(m + 4)
        # The packet buffer's place in the heap (the port's heap is at its own address; probe_heapmanager_fields
        # gives the original's).
        hf = (ctypes.c_uint32 * 4)()
        p.probe_heapmanager_fields(out[1], hf)
        base = p.probe_heapmanager_memory(out[1])
        self.check(f'{what}: the packet buffer', hex(o.r32(m + 0x10)), hex(hf[0] + out[2] - base))
        self.compare_user_heap(f'{what}: the heap', oh, out[1])
        packets = (o.r32(m) - 0x5600) // 0x18
        self.heap_memory(f'{what}: the heap', oh, out[1], masks=((o.r32(m + 8), 8 * packets),))
        return o.r32(m)


    # ---- Object.cpp: starting and ending the objects.
    def objects_globals(self):
        """objectList, the four named lists and objectWatchers on both sides (the port's by the original's names), the
        watchers' count, most and block."""
        o = self.o
        orig = [o.r32(a) for a in (OBJECT_LIST, CLAN_LIST, IS_LIST, ICON_LIST, WEAPON_LIST)]
        w = o.r32(WATCHERS)
        orig_w = [s32(o.r32(w)), s32(o.r32(w + 4)), o.r32(w + 8)] if w else [0, 0, 0]
        ptrs, ints = (P * 6)(), (I32 * 3)()
        self.probe.probe_oq_objects(ptrs, ints)
        return orig, [ptrs[k] or 0 for k in range(5)], (w, ptrs[5] or 0), orig_w, [ints[0], ints[1], ints[2] & 0xffffffff]

    def compare_objects_globals(self, what, alive=True):
        orig, port, (w, pw), orig_w, port_w = self.objects_globals()
        names = ('objectList', 'clanMechList', 'innerSphereMechList', 'iconList', 'weaponList')
        for name, a, c in zip(names, orig, port):
            # (weaponList is left pointing at its deleted list: compared as the address each side had)
            self.check(f'{what}: {name}', hex(a), hex(self.p2o.get(c, -1) if c else 0))
        self.check(f'{what}: objectWatchers', bool(w), bool(pw))
        self.check(f'{what}: the watchers\' count, most and block', orig_w, port_w)
        masks = self.free_blocks(self.sys_orig) + ([(orig_w[2], 800)] if orig_w[2] else [])
        self.compare_user_heap(f'{what}: systemHeap', self.sys_orig, self.sys_port)
        self.heap_memory(f'{what}: systemHeap', self.sys_orig, self.sys_port, masks=masks)

    def objects_chain(self, queue):
        """The lists on the queue, in order, each paired with the port's."""
        o, p = self.o, self.probe
        ptrs = (P * 2)()
        p.probe_oq_queue_get(self.o2p[queue], ptrs)
        at, port, out = o.r32(queue), ptrs[0] or 0, []
        while at or port:
            if not (at and port) or len(out) > 16:
                raise Fail(f'the lists on objectList: {len(out)} paired, then original {at:#x}, port {port:#x}')
            self.pair(at, port)
            out.append(at)
            nptrs, block = (P * 3)(), I32()
            p.probe_oq_node_get(port, ctypes.create_string_buffer(8), nptrs, ctypes.byref(block))
            at, port = o.r32(at + 8), nptrs[0] or 0
        return out

    def start_end(self, rng, rounds):
        """startObjects (objectTypeManager there: its init is test_objtypes'), objects added to the lists at random
        and some destroyed by destroyObject, then endObjects; the answers, the calls, the lists, the globals and
        systemHeap compared after each."""
        o, p = self.o, self.probe
        name = self.cstr('object2')
        calls = 0
        for r in range(rounds):
            room = o.heap_next
            what = f'Object.cpp round {r}'
            manager = o.alloc(0xc)
            o.write(manager, bytes(0xc))
            for a in (OBJECT_LIST, CLAN_LIST, IS_LIST, ICON_LIST, WEAPON_LIST, WATCHERS):
                o.u32(a, 0)
            o.u32(TYPE_MANAGER, manager)
            p.probe_oq_objects_reset(manager)
            sizes = (rng.choice((0, 0x100000, 0x17ffff, 0x180000, 0x300000)), rng.randrange(0, 0x400000),
                     rng.choice((0, 10, 200, 500)))
            for again in range(rng.choice((1, 1, 2))):
                a = self.call(START_OBJECTS, args=(name, *sizes))
                self.check(f'{what}: startObjects {again}', s32(a), p.probe_oq_start(*sizes))
                calls += 1
                queue = o.r32(OBJECT_LIST)
                self.pair(queue, self.objects_globals()[1][0])
                nodes = self.objects_chain(queue)
                self.compare_logs(f'{what}: startObjects')
                self.compare_state(f'{what}: startObjects {again}', queue, nodes, [])
                self.compare_objects_globals(f'{what}: startObjects {again}')
            # Objects on the lists, then destroyObject on some (now and then twice, or one on no list).
            objects, dead = [], set()
            for k in range(rng.randrange(0, 24)):
                answers = dict(update=1, control=0, group=0, disabled=0, destroyed=0, transport=0, visible=0,
                               damage=0.0, distance=0.0)
                addr = self.new_object(500000 + 1000 * r + k, rng.choice(CLASSES), rng.randrange(-1, 100),
                                       bytes(0x200), answers)
                objects.append(addr)
                if rng.random() < 0.9:
                    self.both(0, rng.choice(nodes), [addr])
            self.compare_logs(f'{what}: added')
            for step in range(rng.randrange(0, 16)):
                if not objects:
                    break
                addr = rng.choice(objects)
                if addr in dead:
                    continue
                kill = rng.choice((GONE, GONE, GONE, 0, 1, -1))
                self.answers[addr]['kill'] = kill
                p.probe_oq_obj_kill(self.o2p[addr], s32(kill))
                self.call(DESTROY_OBJECT, args=(addr,))
                p.probe_oq_destroy_object(self.o2p[addr])
                calls += 1
                if any(e[1] == 0x0c and e[0] == self.ids[addr] for e in self.log):
                    dead.add(addr)  # deleted: the port's is gone
                self.compare_logs(f'{what}: destroyObject {self.ids[addr]} (kill {s32(kill)})')
                self.compare_state(f'{what}: destroyObject {self.ids[addr]}', queue, nodes,
                                   [a for a in objects if a not in dead])
            weapon = o.r32(WEAPON_LIST)
            self.call(END_OBJECTS)
            p.probe_oq_end()
            calls += 1
            self.compare_logs(f'{what}: endObjects')
            self.check(f'{what}: endObjects left weaponList', hex(o.r32(WEAPON_LIST)), hex(weapon))
            self.compare_objects_globals(f'{what}: endObjects')
            for a in [queue] + nodes + objects:
                port = self.o2p.pop(a, None)
                self.p2o.pop(port, None)
            o.heap_next = room
        return calls


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 3000
    which = sys.argv[2] if len(sys.argv) > 2 else 'all'
    rng = random.Random(5801)
    q = Queues()
    names = maps()
    if which != 'all':
        names = rng.sample(names, int(which))
    try:
        calls = q.random_lists(rng, rounds)
        q.setup_classes(rng)
        objects = logged = 0
        for name in names:
            if q.load(name) != 0:
                raise Fail(f'{name}: the map did not load')
            room, pairs = q.o.heap_next, (dict(q.o2p), dict(q.p2o), dict(q.ids), dict(q.answers))
            n, c, _ = q.blocks_on(name)
            # Nothing the block test made outlives it (the objects, the lists, the files' and heap's stand-ins).
            q.o.heap_next = room
            q.o2p, q.p2o, q.ids, q.answers = pairs
            objects, logged = objects + n, logged + c
            q.unload(name)
        started = q.start_end(rng, 300)
        q.probe.probe_oq_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    found = ', '.join(f'{fn}: {q.found.get(fn, 0)}/{q.tried.get(fn, 0)}' for fn in (7, 8, 9, 12, 16, 17, 18, 19, 20, 21, 22))
    finish(True, f'ok: {calls} random calls on the lists (found an object, by function: {found}), {len(names)} maps\' object blocks ({objects} objects, '
                 f'{logged} calls logged), {started} calls of startObjects, destroyObject and endObjects: as the original')


if __name__ == '__main__':
    main()
