"""What drives and moves the units (docs/objects.md, "Control" and "Dynamics"), against the original x86: the orders
(MechControlData, GroundVehicleControlData, ElementalControlData), the controls (Control, the AI's, the network's,
the player's) and the dynamics (Dynamics, MechDynamics, GroundVehicleDynamics, ElementalDynamics), each called
through its vtable.

    .venv/bin/python tests/differential/test_control.py [rounds]

Each round makes a unit of one kind (mech, ground vehicle, elemental) on both sides: a stand-in mover (its own
fields at their original offsets, its virtual functions logged), its pilot, its object type and dynamics type, its
appearance (a mech's MechActor runs its own setCombatMode, setJumpParameters and hitMech; the rest is logged), its
orders, a control and its dynamics, each from objectCache by its operator new (the dynamics by its type's
createInstance), every block's address compared. Then random calls of each one's virtual functions, with random
fields, keys, turns and frame lengths: after each, the answer, the calls made in order (the turn's frame within a
tolerance), the orders', control's and dynamics' fields, the mover's fields and frame, the actor's fields and the key
left. Last everything let go by its operator delete, and objectCache's fields and memory (the blocks' contents
apart: the port's objects live beside them) compared after the round.
"""
import ctypes
import math
import os
import random
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from heaps import OBJECT_CACHE, Heaps, s32  # noqa: E402
from original import finish  # noqa: E402

# The operators (cdecl).
DATA_NEW, DATA_DELETE, CONTROL_NEW, CONTROL_DELETE = 0x006599e0, 0x00659a10, 0x00659a60, 0x00659a90
DYN_DELETE = 0x0065a480
# The pilot's functions the controls call (not virtual).
MAIN_DECISION_TREE, CHECK_ALARMS = 0x006a7690, 0x006a7460
# The globals.
FRAME_LENGTH, KEY_SETTING, TURN, GV_WALK_SPEED = 0x00794730, 0x007ab158, 0x007f09c0, 0x007de51c
# The vtables.
VT = {0: 0x0077f06c, 1: 0x0077e584, 2: 0x0077db5c,
      10: 0x0077db94, 11: 0x0077f080, 12: 0x0077e598, 13: 0x0077db80, 14: 0x0077f094, 15: 0x0077e5ac, 16: 0x0077db70,
      20: 0x0077d3c8, 21: 0x0077f25c, 22: 0x0077e1e0, 23: 0x0077d3e0,
      30: 0x0077d3fc, 31: 0x0077eca0, 32: 0x0077e1f8, 33: 0x0077d40c}
SIZE = {0: 0x28, 1: 0x18, 2: 0x14, 10: 0xc, 16: 0xc, 20: 0xc, 21: 0x18, 22: 0x1c, 23: 0x18,
        30: 4, 31: 0x28, 32: 0x1c, 33: 0x10}
for k in (11, 12, 13, 14, 15):
    SIZE[k] = 0x14
# Each unit kind: its orders, its controls, its dynamics, its dynamics type, its object type's dynamics offset.
UNITS = {'mech': (0, (10, 11, 14, 16), 21, 31, 0x58, 2),
         'vehicle': (1, (10, 12, 15, 16), 22, 32, 0x5c, 3),
         'elemental': (2, (10, 13, 16), 23, 33, 0x44, 4)}
# The float fields (original offsets) of each kind, compared within a tolerance.
FLOATS = {2: (0xc,), 22: (0x14, 0x18), 23: (0x10, 0x14), 21: ()}
MOVER_FLOATS = (0x8ac, 0x8e0, 0x8e4, 0x8e8)
MOVER_INTS = (0x17c, 0x184, 0x8b0, 0x8d0, 0x8d4)
# checkAlarms runs as ported on the port's pilot (brain 0): it clears the count of alarm 11 (the collision alert, no
# handler of its own); the original's is stubbed to do that. mainDecisionTree runs as ported too (MC1-153); the
# original's pilot here is a block of the test's, not a real one (test_mover_paths.py runs the real tree), so its
# stub does what the port's does to this pilot (no unit, no brain, no orders, no target): checkAlarms, and the brain's
# next time (+0x3d0) moved on by BrainUpdateFrequency once it has come; and updateActions' combat tree (MC1-193), its
# next time (+0x3d4) CombatUpdateFrequency past now once it has come, and its Assert on the pilot's missing unit (the
# port's Asserts counted, not fatal). The movement tree stops at the missing unit (its FIX (A)).
BRAIN_TIME, SCENARIO_TIME, BRAIN_UPDATE_FREQUENCY = 0x3d0, 0x007f09c4, 2.0
COMBAT_TIME, COMBAT_UPDATE_FREQUENCY, NO_VEHICLE = 0x3d4, 0x007932c0, b' Pilot has no vehicle! '
ALARM, ALARM_COUNT = 11, 0xa84 + 11 * 0x2c + 1
MECH_KEYS = '%\'-."!UIOP1234R5678ZXJYTGFC'
VEHICLE_KEYS = 'uv-.yz{Z'
ELEMENTAL_KEYS = '%\'"!JZ'

I32, I64, F, P = ctypes.c_int32, ctypes.c_int64, ctypes.c_float, ctypes.c_void_p
PU8, PI32, PI64, PF = ctypes.POINTER(ctypes.c_uint8), ctypes.POINTER(I32), ctypes.POINTER(I64), ctypes.POINTER(F)
SIGNATURES = {
    'probe_ct_reset': ([], None), 'probe_ct_unhook': ([], None), 'probe_ct_set_object_cache': ([P], None),
    'probe_ct_log': ([PI64, I32], I32), 'probe_ct_world': ([F, I32, I32, F], None), 'probe_ct_key': ([], I32),
    'probe_ct_mover_new': ([I32], P), 'probe_ct_mover_set': ([P, ctypes.c_char_p, I32, PF, PF, I32, I32], None),
    'probe_ct_mover_links': ([P, P, P, P, P], None), 'probe_ct_mover_get': ([P, ctypes.c_char_p, PF], None),
    'probe_ct_pilot_new': ([I32, F, I32, I32, I32], P),
    'probe_ct_pilot_alarm': ([P, I32], I32), 'probe_ct_pilot_brain_time': ([P], F),
    'probe_ct_pilot_combat_time': ([P], F), 'probe_ar_fatal_hooks': ([], None),
    'probe_write_folder': ([ctypes.c_char_p], None),
    'probe_ar_fatals': ([ctypes.c_char_p], I32),
    'probe_ct_type_new': ([I32, I32, P], P),
    'probe_ct_dyntype_new': ([I32, ctypes.c_char_p], P), 'probe_ct_create_instance': ([P], P),
    'probe_ct_data_new': ([I32], P), 'probe_ct_control_new': ([I32], P), 'probe_ct_block': ([P], ctypes.c_uint32),
    'probe_ct_delete': ([I32, P], None), 'probe_ct_fields_set': ([I32, P, ctypes.c_char_p, ctypes.POINTER(P)], None),
    'probe_ct_fields_get': ([I32, P, ctypes.c_char_p, ctypes.POINTER(P)], None),
    'probe_ct_actor_new': ([I32, I32], P), 'probe_ct_actor_set': ([I32, P, PI32], None),
    'probe_ct_actor_get': ([I32, P, PI32], None), 'probe_ct_call': ([I32, P, I32, PI64], I64),
}
CACHE_SIZE = 0x40000
M64 = (1 << 64) - 1


class Fail(Exception):
    pass


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def unbits(u):
    return struct.unpack('<f', struct.pack('<I', u & 0xffffffff))[0]


def close(a, c, rel=2e-5):
    if math.isnan(a) or math.isnan(c):
        return math.isnan(a) and math.isnan(c)
    return a == c or abs(a - c) <= rel * max(1.0, abs(a), abs(c))


class Controls(Heaps):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o, p = self.o, self.probe
        # objectCache on both sides, at the same address.
        self.cache = self.new_heap()
        a, b, self.cache_at = self.init(self.cache, CACHE_SIZE, None)
        if a != b:
            raise SystemExit(f'FAIL: objectCache init: original {a}, port {b}')
        o.u32(OBJECT_CACHE, self.cache[0])
        p.probe_ct_set_object_cache(self.cache[1])
        p.probe_ct_reset()
        p.probe_ar_fatal_hooks()
        # (the Asserts' default.1st and default.err go to a scratch folder, removed at the end)
        self.write = Path(__file__).resolve().parents[2] / 'build' / 'test-tmp' / f'control-{os.getpid()}'
        self.write.mkdir(parents=True, exist_ok=True)
        p.probe_write_folder(str(self.write).encode())
        self.no_vehicle = 0  # the combat trees run on the port's pilot with no unit (each an Assert)
        self.log = []
        self.ids = {}       # the original's stand-in: its id in the log
        self.o2p = {0: None}
        self.frames = {}    # the original's mover: its frame (9 floats), position (3)
        self.answers = {}   # the original's mover: disabled, awake, pilot, type, appearance
        self.calls = 0
        self.tried = {}

        def entry(*v):
            self.log.append(tuple(x & M64 for x in (list(v) + [0, 0, 0, 0, 0])[:5]))
        self.entry = entry

        # The mover's vtable.
        vt = self.mover_vt = o.alloc(0x400)
        for slot in range(0, 0x400, 4):
            o.u32(vt + slot, 0x0e0f0000 + slot)

        def me(o):
            return self.ids[o.ecx]

        def logged(slot, answer=lambda o: 0, pops=0):
            o.stub_import(vt + slot, lambda o: (entry(me(o), slot) or answer(o)), pops)
        logged(0x10, lambda o: self.answers[o.ecx]['type'])
        logged(0x20, lambda o: self.answers[o.ecx]['appearance'])
        logged(0xb8, lambda o: self.answers[o.ecx]['disabled'])
        logged(0x110, lambda o: self.answers[o.ecx]['pilot'])
        logged(0x128, lambda o: self.answers[o.ecx]['awake'])
        for slot in (0x1f8, 0x234, 0x370, 0x374):
            logged(slot)
        for slot in (0x244, 0x248, 0x24c):
            o.stub_import(vt + slot, lambda o, s=slot: entry(me(o), s, o.arg(0)), 4)

        def get_frame(o):
            entry(me(o), 0xac)
            o.write(o.arg(0), struct.pack('<9f', *self.frames[o.ecx][0]))
            return o.arg(0)
        o.stub_import(vt + 0xac, get_frame, 4)

        def get_position(o):
            entry(me(o), 0x6c)
            o.write(o.arg(0), struct.pack('<3f', *self.frames[o.ecx][1]))
            return o.arg(0)
        o.stub_import(vt + 0x6c, get_position, 4)

        def set_frame(o):
            w = struct.unpack('<9I', o.read(o.arg(0), 36))
            entry(me(o), 0xb0, w[0] << 32 | w[1], w[2] << 32 | w[3], w[4] << 32 | w[5])
            self.frames[o.ecx] = (list(struct.unpack('<9f', o.read(o.arg(0), 36))), self.frames[o.ecx][1])
        o.stub_import(vt + 0xb0, set_frame, 4)

        # The pilot's functions.
        def decide(o):
            o.write(o.ecx + ALARM_COUNT, b'\0')
            t = struct.unpack('<f', o.read(o.ecx + BRAIN_TIME, 4))[0]
            now = struct.unpack('<f', o.read(SCENARIO_TIME, 4))[0]
            if not t > now:
                o.write(o.ecx + BRAIN_TIME, struct.pack('<f', f32(BRAIN_UPDATE_FREQUENCY + t)))
            if not struct.unpack('<f', o.read(o.ecx + COMBAT_TIME, 4))[0] > now:
                step = struct.unpack('<f', o.read(COMBAT_UPDATE_FREQUENCY, 4))[0]
                o.write(o.ecx + COMBAT_TIME, struct.pack('<f', f32(step + now)))
                self.no_vehicle += 1
        o.stub_function(MAIN_DECISION_TREE, decide)
        o.stub_function(CHECK_ALARMS, lambda o: o.write(o.ecx + ALARM_COUNT, b'\0'))
        # The object types' handleDestruction.
        tv = self.type_vt = o.alloc(0x40)
        for slot in range(0, 0x40, 4):
            o.u32(tv + slot, 0x0e0e0000 + slot)
        o.stub_import(tv + 0x14, lambda o: entry(me(o), 0x14, self.ids.get(o.arg(0), -1),
                                                 self.ids.get(o.arg(1), -1) if o.arg(1) else 0), 8)
        # The appearances: a mech's and an elemental's setGestureGoal, a ground vehicle's update and setTypeId.
        self.actor_vt = {}
        for kind in (0, 1, 2):
            av = self.actor_vt[kind] = o.alloc(0x80)
            for slot in range(0, 0x80, 4):
                o.u32(av + slot, 0x0e0d0000 + slot)
            if kind == 1:
                o.stub_import(av + 0x0c, lambda o: entry(me(o), 0x0c), 0)
                o.stub_import(av + 0x34, lambda o: entry(me(o), 0x34, s32(o.arg(0))), 4)
            else:
                o.stub_import(av + 0x24, lambda o: entry(me(o), 0x24, s32(o.arg(0))), 4)
        self.next_id = 1

    # Stand-ins.
    def new_id(self, orig):
        self.ids[orig] = self.next_id
        self.next_id += 1
        return self.ids[orig]

    def world(self, rng):
        o = self.o
        frame = f32(rng.choice((0.05, 0.1, rng.uniform(0, 0.25))))
        key = ord(rng.choice(MECH_KEYS + VEHICLE_KEYS + ELEMENTAL_KEYS)) if rng.random() < 0.85 else \
            rng.randrange(-128, 128)
        turn = rng.choice((0, 1, 2, 3, rng.randrange(-5, 1000)))
        walk = f32(rng.choice((0.0, 3.0, rng.uniform(-10, 60))))
        o.write(FRAME_LENGTH, struct.pack('<f', frame))
        o.write(KEY_SETTING, struct.pack('<b', key if key < 128 else key - 256))
        o.u32(TURN, turn & 0xffffffff)
        o.write(GV_WALK_SPEED, struct.pack('<f', walk))
        self.probe.probe_ct_world(frame, key, turn, walk)

    def random_float(self, rng, lo, hi, nan=False):
        if nan and rng.random() < 0.03:
            return float('nan')
        return f32(rng.choice((0.0, lo, hi, rng.uniform(lo, hi), rng.uniform(lo, hi))))

    def mover_image(self, rng, cls):
        img = bytearray(0x900)
        struct.pack_into('<i', img, 4, cls)
        for off in MOVER_INTS:
            struct.pack_into('<i', img, off, rng.choice((0, 0, 1, rng.randrange(-3, 3))))
        for off in MOVER_FLOATS:
            struct.pack_into('<f', img, off, self.random_float(rng, -120, 120, nan=True))
        return img

    def set_mover(self, m, img):
        o, p = self.o, self.probe
        keep = o.read(m + 0x1c4, 8)
        o.write(m + 4, bytes(img[4:]))
        o.write(m + 0x1c4, keep)
        a = self.answers[m]
        frame, pos = self.frames[m]
        p.probe_ct_mover_set(self.o2p[m], bytes(img), s32(struct.unpack_from('<i', img, 4)[0]),
                             (F * 9)(*frame), (F * 3)(*pos), a['disabled'], a['awake'])

    def random_frame(self, rng):
        yaw = rng.uniform(0, 2 * math.pi)
        c, s = math.cos(yaw), math.sin(yaw)
        return [f32(v) for v in (c, -s, 0, s, c, 0, 0, 0, 1)]

    # The unit.
    def make_unit(self, rng, unit, control_kind):
        o, p = self.o, self.probe
        data_kind, controls, dyn_kind, dyntype_kind, dyn_at, cls = UNITS[unit]
        actor_kind = ('mech', 'vehicle', 'elemental').index(unit)
        # The dynamics type.
        fields = bytearray(SIZE[dyntype_kind] - 4)
        for off in range(0, len(fields), 4):
            if dyntype_kind == 31 and off + 4 in (0x18, 0x1c) or dyntype_kind == 32 and off + 4 in (0x10, 0x14) or \
                    dyntype_kind == 33 and off + 4 in (0x8, 0xc):
                struct.pack_into('<f', fields, off, self.random_float(rng, -20, 120))
            else:
                struct.pack_into('<i', fields, off, rng.choice((0, 30, 90, 180, 720, rng.randrange(-200, 2000))))
        dt = o.alloc(0x40)
        o.u32(dt, VT[dyntype_kind])
        o.write(dt + 4, bytes(fields))
        dt_port = p.probe_ct_dyntype_new(dyntype_kind, bytes(fields))
        self.o2p[dt] = dt_port
        # The object type.
        ot = o.alloc(0x80)
        o.write(ot, bytes(0x80))
        o.u32(ot, self.type_vt)
        o.u32(ot + dyn_at, dt)
        ident = self.new_id(ot)
        self.o2p[ot] = p.probe_ct_type_new(actor_kind, ident, dt_port)
        # The pilot.
        pilot = o.alloc(0xd00)
        img = bytearray(0xd00)
        wounds = f32(rng.choice((0.0, 3.0, 5.99, 6.0, 7.0, float('nan'), rng.uniform(0, 8))))
        state, count = rng.randrange(0, 8), rng.choice((0, 1, 1, 3))
        struct.pack_into('<f', img, 0x2c, wounds)
        struct.pack_into('<i', img, 0x34, state)
        img[ALARM_COUNT] = count
        o.write(pilot, bytes(img))
        self.o2p[pilot] = p.probe_ct_pilot_new(self.new_id(pilot), wounds, state, ALARM, count)
        # The appearance.
        actor = o.alloc(0x200)
        o.write(actor, bytes(0x200))
        o.u32(actor, self.actor_vt[actor_kind])
        self.o2p[actor] = p.probe_ct_actor_new(actor_kind, self.new_id(actor))
        if actor_kind == 0:
            tree, special = o.alloc(0x40), o.alloc(0x60)
            o.write(tree, bytes(0x40))
            o.write(special, bytes(0x60))
            o.u32(tree + 0x34, special)
            o.u32(actor + 0x3c, tree)
            self.trees[actor] = special
        self.random_actor(rng, actor_kind, actor)
        if unit == 'elemental' or control_kind == 16 or rng.random() < 0.9:
            appearance = actor
        else:
            appearance = 0
        # The mover.
        m = o.alloc(0x900)
        o.write(m, bytes(0x900))
        o.u32(m, self.mover_vt)
        self.o2p[m] = p.probe_ct_mover_new(self.new_id(m))
        self.answers[m] = {'disabled': 0, 'awake': 1, 'pilot': pilot, 'type': ot, 'appearance': appearance}
        self.frames[m] = (self.random_frame(rng), [f32(rng.uniform(-3000, 3000)) for _ in range(3)])
        o.u32(m + 0x1c4, appearance)
        self.set_mover(m, self.mover_image(rng, cls))
        return {'unit': unit, 'mover': m, 'type': ot, 'dyntype': dt, 'pilot': pilot, 'actor': actor,
                'actor_kind': actor_kind, 'appearance': appearance, 'controls': controls, 'data_kind': data_kind,
                'dyn_kind': dyn_kind, 'cls': cls}

    def random_actor(self, rng, kind, actor):
        o = self.o
        if kind == 0:
            w = [rng.choice((0, 0, 1)), rng.choice((0, 0, 0, 1)), rng.choice((0, 1, 2, 3, 5, 6, 8, 9, 0xb, 0xc,
                                                                               rng.randrange(-2, 0x20))),
                 rng.choice((0, 0, 1)), bits(self.random_float(rng, 0, 9)),
                 bits(self.random_float(rng, -500, 500)), bits(self.random_float(rng, -500, 500)),
                 bits(self.random_float(rng, -50, 50)), rng.choice((0, 1)),
                 rng.choice((0, 1)), rng.choice((0, 1)), rng.choice((0, 1)), rng.choice((0, 1)),
                 rng.choice((0, 1)), rng.choice((0, 1)), rng.choice((0, 1))]
            for k, off in enumerate((0x174, 0x178, 0xcc, 0xec, 0xf0, 0xf4, 0xf8, 0xfc, 0x10c,
                                     0x198, 0x19c, 0x1a0, 0x1a4)):
                o.u32(actor + off, w[k] & 0xffffffff)
            special = self.trees[actor]
            for k, off in enumerate((0x48, 0x4c, 0x50)):
                o.u32(special + off, w[13 + k])
        elif kind == 2:
            w = [rng.choice((0, 1, 2, 2, 3, rng.randrange(-2, 9)))] + [0] * 15
            o.u32(actor + 0x58, w[0] & 0xffffffff)
        else:
            w = [0] * 16
        self.probe.probe_ct_actor_set(kind, self.o2p[actor], (I32 * 16)(*[s32(v) for v in w]))

    # The objects (orders, controls, dynamics).
    def fields_bytes(self, kind, rng):
        n = SIZE[kind] - 4
        b = bytearray(n)
        if kind < 10:
            for off in range(0, n):
                b[off] = rng.choice((0, 0, 1, 16, 0xf0, 100, 0x9c, 0x38, rng.randrange(256)))
            for off in FLOATS.get(kind, ()):
                struct.pack_into('<f', b, off - 4, self.random_float(rng, -50, 50))
            if kind == 0:  # +0x10 the gesture goal: -1 or a state
                struct.pack_into('<i', b, 0xc, rng.choice((-1, -1, 0, 3, 6, 8)))
            for off in range(0x10 if kind == 0 else 0xc, n, 4):
                if kind == 0 and off == 0xc:
                    continue
                struct.pack_into('<i', b, off, rng.choice((0, 0, 1, -1, rng.randrange(-5, 5))))
        elif kind >= 20:
            for off in range(8, n, 4):
                struct.pack_into('<i', b, off, rng.choice((0, 1, rng.randrange(-5, 5))))
            for off in FLOATS.get(kind, ()):
                struct.pack_into('<f', b, off - 4, self.random_float(rng, -60, 60, nan=True))
        return bytes(b)

    def set_fields(self, kind, addr, b, ptrs):
        """An object's fields on both sides: b its bytes from +4 (a control's and a dynamics' pointers apart)."""
        o = self.o
        o.write(addr + 4, b)
        for k, v in enumerate(ptrs):
            o.u32(addr + 4 + 4 * k, v)
        port = (P * 4)(*[self.o2p[v] for v in ptrs] + [None] * (4 - len(ptrs)))
        self.probe.probe_ct_fields_set(kind, self.o2p[addr], b, port)

    def pointers(self, kind):
        if kind < 10:
            return 0
        if kind < 20:
            return 2 if kind in (10, 16) else 4
        return 2

    def compare_fields(self, kind, addr, what):
        o = self.o
        n = SIZE[kind] - 4
        buf = ctypes.create_string_buffer(max(n, 1))
        ptrs = (P * 4)()
        self.probe.probe_ct_fields_get(kind, self.o2p[addr], buf, ptrs)
        orig, port = o.read(addr + 4, n), buf.raw[:n]
        np = self.pointers(kind)
        for k in range(np):
            a = o.r32(addr + 4 + 4 * k)
            if self.o2p.get(a, 'none') != ptrs[k]:
                raise Fail(f'{what}: +{4 + 4 * k:#x} original {a:#x}, port names another')
        if kind < 20 and kind >= 10:
            return
        floats = FLOATS.get(kind, ())
        for off in range(4 + 4 * np, SIZE[kind]):
            if any(f <= off < f + 4 for f in floats):
                continue
            if orig[off - 4] != port[off - 4]:
                raise Fail(f'{what}: +{off:#x} original {orig[off - 4]:#x}, port {port[off - 4]:#x}')
        for f in floats:
            a, c = struct.unpack_from('<f', orig, f - 4)[0], struct.unpack_from('<f', port, f - 4)[0]
            if not close(a, c):
                raise Fail(f'{what}: +{f:#x} original {a!r}, port {c!r}')

    def compare_unit(self, u, what):
        o, p = self.o, self.probe
        self.compare_log(what)
        m = u['mover']
        img = ctypes.create_string_buffer(0x900)
        frame = (F * 9)()
        p.probe_ct_mover_get(self.o2p[m], img, frame)
        orig = o.read(m, 0x900)
        for off in MOVER_INTS:
            a, c = struct.unpack_from('<i', orig, off)[0], struct.unpack_from('<i', img.raw, off)[0]
            if a != c:
                raise Fail(f'{what}: the mover\'s +{off:#x} original {a}, port {c}')
        for off in MOVER_FLOATS:
            a, c = struct.unpack_from('<f', orig, off)[0], struct.unpack_from('<f', img.raw, off)[0]
            if not close(a, c, 1e-4):
                raise Fail(f'{what}: the mover\'s +{off:#x} original {a!r}, port {c!r}')
        for k, (a, c) in enumerate(zip(self.frames[m][0], frame)):
            if not close(a, c, 1e-4):
                raise Fail(f'{what}: the mover\'s frame [{k}] original {a!r}, port {c!r}')
        a, c = o.read(u['pilot'] + ALARM_COUNT, 1)[0], p.probe_ct_pilot_alarm(self.o2p[u['pilot']], ALARM)
        if a != c:
            raise Fail(f'{what}: the pilot\'s alarm count original {a}, port {c}')
        a = struct.unpack('<f', o.read(u['pilot'] + BRAIN_TIME, 4))[0]
        c = p.probe_ct_pilot_brain_time(self.o2p[u['pilot']])
        if struct.pack('<f', a) != struct.pack('<f', c):
            raise Fail(f'{what}: the pilot\'s brain time original {a!r}, port {c!r}')
        a = struct.unpack('<f', o.read(u['pilot'] + COMBAT_TIME, 4))[0]
        c = p.probe_ct_pilot_combat_time(self.o2p[u['pilot']])
        if struct.pack('<f', a) != struct.pack('<f', c):
            raise Fail(f'{what}: the pilot\'s combat time original {a!r}, port {c!r}')
        text = ctypes.create_string_buffer(512)
        n = p.probe_ar_fatals(text)
        if n != self.no_vehicle or n and NO_VEHICLE not in text.value:
            raise Fail(f'{what}: the combat tree asserted {self.no_vehicle} times (the original\'s stand-in), the port '
                       f'{n} ({text.value!r})')
        self.no_vehicle = 0
        a = struct.unpack('<b', o.read(KEY_SETTING, 1))[0]
        if a != p.probe_ct_key():
            raise Fail(f'{what}: keySetting original {a}, port {p.probe_ct_key()}')
        actor, kind = u['actor'], u['actor_kind']
        w = (I32 * 16)()
        p.probe_ct_actor_get(kind, self.o2p[actor], w)
        if kind == 0:
            for k, off in enumerate((0x174, 0x178, 0xcc, 0xec, 0xf0, 0xf4, 0xf8, 0xfc, 0x10c,
                                     0x198, 0x19c, 0x1a0, 0x1a4)):
                a, c = o.r32(actor + off), w[k] & 0xffffffff
                if 4 <= k <= 7:
                    if not close(unbits(a), unbits(c)):
                        raise Fail(f'{what}: the actor\'s +{off:#x} original {unbits(a)!r}, port {unbits(c)!r}')
                elif a != c:
                    raise Fail(f'{what}: the actor\'s +{off:#x} original {s32(a)}, port {s32(c)}')
        elif kind == 2 and s32(o.r32(actor + 0x58)) != w[0]:
            raise Fail(f'{what}: the actor\'s +0x58 original {s32(o.r32(actor + 0x58))}, port {w[0]}')
        for key in ('data', 'control', 'dynamics'):
            if u.get(key):
                self.compare_fields(u[key + '_kind'], u[key], f'{what}: the {key}')

    def compare_log(self, what):
        out = (I64 * (5 * 4096))()
        n = self.probe.probe_ct_log(out, 4096)
        port = [tuple(out[5 * k + j] & M64 for j in range(5)) for k in range(n)]
        orig, self.log = self.log, []
        if len(orig) != len(port):
            raise Fail(f'{what}: calls original {[tuple(hex(x) for x in e[:3]) for e in orig]}, '
                       f'port {[tuple(hex(x) for x in e[:3]) for e in port]}')
        for a, c in zip(orig, port):
            if a[1] == 0xb0 and a[0] == c[0] and c[1] == 0xb0:
                fa = [unbits(w >> s) for w in a[2:] for s in (32, 0)]
                fc = [unbits(w >> s) for w in c[2:] for s in (32, 0)]
                if not all(close(x, y, 1e-4) for x, y in zip(fa, fc)):
                    raise Fail(f'{what}: setFrame original {fa}, port {fc}')
            elif a != c:
                raise Fail(f'{what}: call original {tuple(hex(x) for x in a)}, port {tuple(hex(x) for x in c)}')

    # Calls.
    def vcall(self, kind, addr, slot, args, what, fl=False, ptrs=(), func=None):
        """The slot's function on both sides (func: one called directly, at that address); args are original words,
        those at the indexes in ptrs the original's pointers."""
        o, p = self.o, self.probe
        if func is None:
            func = o.r32(o.r32(addr) + slot)
        self.tried[(kind, slot)] = self.tried.get((kind, slot), 0) + 1
        try:
            eax = o.call(func, ecx=addr, stack_args=tuple(a & 0xffffffff for a in args))
        except Exception as e:
            raise Fail(f'{what}: slot {slot:#x}: the original stopped: {e}') from e
        words = [(self.o2p[a] or 0) if k in ptrs else a for k, a in enumerate(args)]
        got = p.probe_ct_call(kind, self.o2p[addr], slot, (I64 * 4)(*(words + [0] * (4 - len(words)))))
        self.calls += 1
        if fl:
            a, c = float(o.st0()), unbits(got)
            if not close(f32(a), c):
                raise Fail(f'{what}: slot {slot:#x} original {a!r}, port {c!r}')
        elif self.returns(kind, slot) and s32(eax) != s32(got):
            raise Fail(f'{what}: slot {slot:#x} original {s32(eax)}, port {s32(got)}')

    @staticmethod
    def returns(kind, slot):
        """Whether the slot's function answers (destroy and reset don't: EAX is what was left there)."""
        if kind < 10:
            return slot not in (4, 8, 0x104, 0x108)
        return slot != 4

    def new_object(self, kind, u, what):
        """kind's object from objectCache on both sides (a dynamics by its type's createInstance)."""
        o, p = self.o, self.probe
        if kind >= 20:
            addr = o.call(o.r32(o.r32(u['dyntype']) + 8), ecx=u['dyntype'])
            port = p.probe_ct_create_instance(self.o2p[u['dyntype']])
        elif kind >= 10:
            addr = o.call(CONTROL_NEW, stack_args=(SIZE[kind],))
            port = p.probe_ct_control_new(kind)
        else:
            addr = o.call(DATA_NEW, stack_args=(SIZE[kind],))
            port = p.probe_ct_data_new(kind)
        block = p.probe_ct_block(port)
        if addr != block:
            raise Fail(f'{what}: new kind {kind}: original {addr:#x}, port\'s block {block:#x}')
        if addr == 0:
            return 0
        self.o2p[addr] = port
        if kind < 20:
            o.u32(addr, VT[kind])  # the constructors are inline in later stories' code
        elif kind > 20:
            self.compare_fields_after_create(kind, addr, what)
        return addr

    def compare_fields_after_create(self, kind, addr, what):
        """createInstance's zeroed fields (+0xc on) on both sides."""
        o = self.o
        n = SIZE[kind] - 4
        buf = ctypes.create_string_buffer(n)
        ptrs = (P * 4)()
        self.probe.probe_ct_fields_get(kind, self.o2p[addr], buf, ptrs)
        if o.read(addr + 0xc, n - 8) != buf.raw[8:n]:
            raise Fail(f'{what}: createInstance\'s fields original {o.read(addr + 0xc, n - 8).hex()}, '
                       f'port {buf.raw[8:n].hex()}')
        if o.r32(addr) != VT[kind]:
            raise Fail(f'{what}: createInstance\'s vtable {o.r32(addr):#x}')

    def delete_object(self, kind, addr):
        o = self.o
        if addr == 0:
            return
        o.call(DATA_DELETE if kind < 10 else CONTROL_DELETE if kind < 20 else DYN_DELETE, stack_args=(addr,))
        self.probe.probe_ct_delete(kind, self.o2p.pop(addr))

    def compare_cache(self, what):
        orig, port = self.fields(self.cache)
        if orig != port:
            raise Fail(f'{what}: objectCache fields original {orig}, port {port}')
        r32 = self.o.r32
        heap = self.cache[0]
        base, size = r32(heap + 4), r32(heap + 0xc)
        a, c = (bytearray(x) for x in self.memory(self.cache, base, size))
        at, end = r32(heap + 0x1c), r32(heap + 0x20)
        while at < end:
            n = r32(at)
            if n & ~1 == 0:
                break
            skip = 8 if n & 1 else 16  # a block in use: its contents after the header; a free one: after its links
            lo, hi = at + skip - base, at + (n & ~1) - base
            if hi > lo:
                a[lo:hi] = c[lo:hi] = bytes(hi - lo)
            at += n & ~1
        if a != c:
            k = next(i for i in range(size) if a[i] != c[i])
            raise Fail(f'{what}: objectCache memory at {base + k:#x}: original {a[k]:#x}, port {c[k]:#x}')

    # A round.
    def round(self, rng, r):
        o = self.o
        room = o.heap_next
        unit = rng.choice(tuple(UNITS))
        what = f'round {r} ({unit})'
        self.world(rng)
        ck = rng.choice(UNITS[unit][1])
        u = self.make_unit(rng, unit, ck)
        m = u['mover']
        # The orders, a control, the dynamics (now and then the base Dynamics, from the base DynamicsType).
        u['control_kind'] = ck
        if rng.random() < 0.1:
            base = o.alloc(0x10)
            o.u32(base, VT[30])
            self.o2p[base] = self.probe.probe_ct_dyntype_new(30, b'')
            u['dyntype'] = base
            u['dyn_kind'] = 20
        u['dynamics_kind'] = u['dyn_kind']
        for key in ('data', 'control', 'dynamics'):
            u[key] = self.new_object(u[key + '_kind'], u, f'{what}: the {key}')
        self.compare_cache(f'{what}: made')
        if not (u['data'] and u['control'] and u['dynamics']):
            raise Fail(f'{what}: objectCache full (test bug)')
        o.u32(m + 0x1c8, u['control'])
        self.probe.probe_ct_mover_links(self.o2p[m], self.o2p[u['type']], self.o2p[u['appearance']] if u['appearance']
                                        else None, self.o2p[u['control']], self.o2p[u['pilot']])
        self.set_fields(u['data_kind'], u['data'], self.fields_bytes(u['data_kind'], rng), ())
        cptrs = [m, u['data']] + ([u['pilot'], u['dyntype']] if self.pointers(ck) == 4 else [])
        self.set_fields(ck, u['control'], b'', cptrs)
        dk = u['dynamics_kind']
        db = self.fields_bytes(dk, rng)
        self.set_fields(dk, u['dynamics'], db, [u['dyntype'], m])
        self.compare_unit(u, f'{what}: set')
        for step in range(rng.randrange(4, 14)):
            what2 = f'{what} step {step}'
            pick = rng.random()
            if pick < 0.12:
                self.world(rng)
                a = self.answers[m]
                a['disabled'], a['awake'] = rng.choice((0, 0, 0, 1)), rng.choice((1, 1, 1, 0))
                # The player's control by another class: anything but a mech, vehicle or elemental only (another's
                # orders would be written past this one's block, as in the original).
                self.set_mover(m, self.mover_image(rng, rng.choice((u['cls'],) * 6 + (9,))))
                self.random_actor(rng, u['actor_kind'], u['actor'])
                continue
            if pick < 0.2:
                self.set_fields(u['data_kind'], u['data'], self.fields_bytes(u['data_kind'], rng), ())
                continue
            if pick < 0.45:
                kind, addr = u['data_kind'], u['data']
                slot = rng.choice((0, 4, 8, 0xc, 0x10, 0x100, 0x104, 0x108))
                args = (rng.randrange(-5, 5),) if slot in (0, 0x100) else ()
                # ControlData's own init, destroy and reset (in no vtable: never called; preserved), directly.
                func = {0x100: 0x00659a40, 0x104: 0x00659a30, 0x108: 0x00659a50}.get(slot)
                self.vcall(kind, addr, slot, args, what2, func=func)
            elif pick < 0.75:
                kind, addr = ck, u['control']
                slots = (0, 4, 8, 8, 8, 0xc) + ((0x10,) if self.pointers(ck) == 4 else ())
                slot = rng.choice(slots)
                args = (m, rng.randrange(-5, 5)) if slot == 0 else (m,) if slot == 0x10 else ()
                self.vcall(kind, addr, slot, args, what2, ptrs=(0,) if slot in (0, 0x10) else ())
            else:
                kind, addr = dk, u['dynamics']
                slot = rng.choice((0, 4, 8, 8, 8, 0xc, 0x10, 0x14))
                args = (u['dyntype'], m) if slot == 0 else ()
                self.vcall(kind, addr, slot, args, what2, fl=slot == 0x14, ptrs=(0, 1) if slot == 0 else ())
            self.compare_unit(u, f'{what2}: kind {kind} slot {slot:#x}')
        # Let go: each object's operator delete.
        for key in ('dynamics', 'control', 'data'):
            self.delete_object(u[key + '_kind'], u[key])
            u[key] = 0
        self.compare_cache(f'{what}: let go')
        o.heap_next = room

    def run(self, rng, rounds):
        self.trees = {}
        for r in range(rounds):
            self.round(rng, r)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 4000
    rng = random.Random(5901)
    t = Controls()
    try:
        t.run(rng, rounds)
    except Fail as e:
        t.probe.probe_ct_unhook()
        t.probe.probe_write_folder(None)
        shutil.rmtree(t.write, ignore_errors=True)
        finish(False, f'FAIL: {e}')
    t.probe.probe_ct_unhook()
    t.probe.probe_write_folder(None)
    shutil.rmtree(t.write, ignore_errors=True)
    missed = [f'{k}/{s:#x}' for k in (0, 1, 2, 10, 11, 12, 13, 14, 15, 16, 20, 21, 22, 23)
              for s in range(0, 0x18, 4) if (k, s) not in t.tried and
              not (k < 10 and s > 0x10) and not (10 <= k < 20 and s > 0x10) and
              not (k in (10, 16) and s == 0x10)]
    if missed:
        finish(False, f'FAIL: never called: {", ".join(missed)} (test bug)')
    finish(True, f'ok: {rounds} units, {t.calls} calls of the orders\', controls\' and dynamics\' functions: as the '
                 f'original')


if __name__ == '__main__':
    main()
