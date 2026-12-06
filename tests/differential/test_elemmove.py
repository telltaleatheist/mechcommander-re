"""An Elemental walks, jumps and turns (MC1-110, docs/elementals.md "Movement"): Elemental::updateJump, pivotTo,
updateMoveStateGoal, updateMovePath, setNextMovePath, setControlSettings, updateMovement and update, and
Mover::getProbeEffect, against the original x86. On test_marines.py's world (the real map and Terrain, the object map,
the path manager, the sides, real pilots, the elementals made from type 653 "Hicks" with a profile).

    .venv/bin/python tests/differential/test_elemmove.py [rounds]

The type-653 elementals are given paths (two each, written on both sides with random steps: some jump steps), and
each round draws one elemental's state (its heading, status, the disable / shut down / start up asks, jumping and
the jump goal, whether its type can jump, the map-edge flag, how far it has walked, its side, its selection time, its
actor's gesture and velocity, its orders' words, its pilot's move mode and goal, route, tactical order and paths),
the random seed, then calls one function on both sides and compares: the answer, the out words, then the whole
elemental (pointers by what they name, floats within a tolerance), its orders, its actor, its pilot, its paths, the
logs and the Fatal reports. updateMovement and update advance the world a frame, so later rounds start from where
they left it.

Stood in for on both sides (the marines' world): ElementalType::handleDestruction, InterfaceObject::RemoveMech.
Not driven: update's branch for an elemental that is on screen (appearance->field08 = visible, appearance->update():
Elemental::onScreen is MC1-111's; with no camera the original's answers 0 as GameObject's does).
"""
import ctypes
import math
import random
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402

import test_buildings as tb  # noqa: E402
import test_effects as fx  # noqa: E402
from fastfiles import s32  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail, bits, f32  # noqa: E402
from test_effects import I32, P, U64  # noqa: E402
from test_effects import CRATER_INIT, CRATER_MANAGER  # noqa: E402
from test_elementals import PACKET_KIND, Elementals, u32  # noqa: E402
from test_marines import RAND_SEED, Marines  # noqa: E402
from test_move import PATH_NEW, PATH_SIZE  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402
from warrior import PILOT_PATHS  # noqa: E402

SIGNATURES = {
    'probe_em_orders': ([P, I32, ctypes.POINTER(I32)], I32), 'probe_em_actor': ([P, I32, ctypes.POINTER(I32)], I32),
    'probe_em_standin': ([P], None),
    'probe_mv_path_new': ([], P), 'probe_mv_address': ([ctypes.c_void_p], ctypes.c_uint32),
}
# The original's functions, probe_el_call's numbers.
ORIG = {26: 0x0065cb70, 27: 0x0065ccf0, 28: 0x0065d190, 29: 0x0065d1d0, 30: 0x0065d640, 31: 0x0065d6a0,
        32: 0x0065d7f0, 33: 0x0065dbb0, 34: 0x00687ff0}
NAME = {26: 'updateJump', 27: 'pivotTo', 28: 'updateMoveStateGoal', 29: 'updateMovePath', 30: 'setNextMovePath',
        31: 'setControlSettings', 32: 'updateMovement', 33: 'update', 34: 'getProbeEffect'}
WEIGHTS = [26] * 3 + [27] * 4 + [28] * 2 + [29] * 8 + [30] * 2 + [31] * 5 + [32] * 8 + [33] * 6 + [34]


def s8(v):
    v &= 0xff
    return v - 256 if v > 127 else v


def f_of(w):
    return struct.unpack('<f', struct.pack('<I', w & 0xffffffff))[0]


class ElemMove(Marines):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.walkers = []
        self.paths = {}
        self.idle = {}

    def prepare(self, rng):
        o, p = self.o, self.probe
        for a in self.wrecks:
            if not o.r32(a + 0x1c8) or not o.r32(o.r32(a + 0x1c8) + 8):
                self.set_control(a, 2, 3, 'a walker')
            if not o.r32(a + 0x1c8) or not o.r32(o.r32(a + 0x1c8) + 8) or not o.r32(a + 0x1c4) \
                    or not self.pilot_of.get(a):
                continue
            pilot = self.pilot_of[a]
            orders = o.r32(o.r32(a + 0x1c8) + 8)
            vt, idle, ctl = o.alloc(0x20), o.code(b'\xb8\x01\x00\x00\x00\xc3'), o.alloc(0xc)
            for k in range(8):
                o.u32(vt + 4 * k, idle)
            o.write(ctl, struct.pack('<3I', vt, a, orders))
            o.u32(a + 0x1c8, ctl)
            p.probe_em_standin(self.o2p[a])
            self.idle[a] = ctl
            made = []
            for k in range(2):
                pa = self.call(PATH_NEW, args=(PATH_SIZE,)) & 0xffffffff
                pc = p.probe_mv_path_new()
                self.check('a path\'s block', hex(pa), hex(p.probe_mv_address(pc)))
                self.pair(pa, pc)
                self.pilot_write_pointer(pilot, PILOT_PATHS + 4 * k, pa, pc)
                made.append((pa, pc))
            self.paths[a] = made
            self.write_path(rng, a, made[0])
            self.write_path(rng, a, made[1])
            self.walkers.append(a)
        if not self.walkers:
            raise Fail('no elemental with a control, an actor and a pilot (test bug)')
        # The crater manager (update's burnt-out crater), the game's crater file on both sides.
        self.crater = o.alloc(0x2c)
        o.write(self.crater, bytes(0x2c))
        o.u32(CRATER_MANAGER, self.crater)
        x = s32(self.call(CRATER_INIT, ecx=self.crater, args=(10, 0x10000, self.cstr('crater'))))
        self.check('CraterManager::init(crater)', hex(x & 0xffffffff),
                   hex(p.probe_fx_crater_init(10, 0x10000, b'crater') & 0xffffffff))
        self.compare_craters('CraterManager::init(crater)')
        # No camera 1 on either side: the original's onScreen (Elemental's, MC1-111's) and the port's (BigGameObject's)
        # both answer 0 with none.
        self.camera_there = False
        if getattr(self, 'orig_eye', 0):
            w = bytearray(o.read(self.orig_eye, 0x100))
            struct.pack_into('<i', w, 0xd8, 0)
            p.probe_fx_camera(bytes(w))

    def port_image(self, addr):
        # (the idle control is the test's: the original's block stands for it)
        img, extra = super().port_image(addr)
        if addr in self.idle:
            img = bytearray(img)
            struct.pack_into('<I', img, 0x1c8, self.idle[addr])
            img = bytes(img)
        return img, extra

    def compare_craters(self, what):
        # (the craters' heaps hold no elemental's parts: the plain heap compare, without the elementals' masks)
        self.in_craters = True
        try:
            super().compare_craters(what)
        finally:
            self.in_craters = False

    def heap_memory(self, what, oh, ph, masks=()):
        if getattr(self, 'in_craters', False):
            return super(Elementals, self).heap_memory(what, oh, ph, masks)
        return super().heap_memory(what, oh, ph, masks)

    def part_blocks(self):
        # (the idle controls are the test's own memory, in no heap)
        idle = set(self.idle.values())
        return [b for b in super().part_blocks() if b not in idle]

    def compare_object(self, addr, what, unset=()):
        # (screenPos and windowsVisible are what the original's Elemental::onScreen leaves: MC1-111's)
        return super().compare_object(addr, what, tuple(unset) + ((0x54, 8), (0x60, 4)))

    def position(self, a):
        return struct.unpack('<3f', self.o.read(a + 0x18, 12))

    def write_path(self, rng, a, path):
        pa, pc = path
        x, y, z = self.position(a)
        n = rng.choice((0, 1, 1, 2, 3, 5, 9))
        steps = []
        for i in range(n):
            reach = rng.choice((3.0, 12.0, 60.0, 400.0))
            d = rng.choice((0, 1, 2, 3, 4, 5, 6, 7, 8, 9, -1))
            dx, dy = f32(rng.uniform(-reach, reach)), f32(rng.uniform(-reach, reach))
            steps.append(struct.pack('<4hf3fb3B', rng.randrange(0, 20), rng.randrange(0, 20), rng.randrange(3),
                                     rng.randrange(3), f32(rng.uniform(0, 100)), f32(x + dx), f32(y + dy), z, d,
                                     *rng.randbytes(3)))
        steps += [bytes(0x1c)] * (200 - len(steps))
        nswnp = rng.choice((n, n, rng.randrange(n + 1)))
        cur = rng.choice((0, 0, 0, max(n - 1, 0), n, rng.randrange(max(n, 1))))
        goal = (f32(x + rng.uniform(-50, 50)), f32(y + rng.uniform(-50, 50)), z, f32(rng.uniform(0, 9)),
                f32(rng.uniform(0, 9)), f32(rng.uniform(0, 9)))
        head = struct.pack('<6f4i', *goal, n, nswnp, cur, rng.randrange(-3, 40))
        tail = struct.pack('<2i', rng.choice((0, 0, 1)), rng.choice((-1, 0, 1, 2, 5)))
        data = head + b''.join(steps) + tail
        self.o.write(pa, data)
        ctypes.memmove(pc, data, len(data))

    # The state.
    def draw(self, rng, a):
        o, p = self.o, self.probe
        r = rng.random
        ch = []
        ang = rng.choice((0.0, 0.5, 1.0, 1.57, 3.14, -2.0, rng.uniform(-3.2, 3.2)))
        if r() < 0.6:
            ch.append((0xa0, struct.pack('<f', f32(math.cos(ang)))))
            ch.append((0xa4, struct.pack('<f', f32(math.sin(ang)))))
            ch.append((0xac, struct.pack('<f', f32(-math.sin(ang)))))
            ch.append((0xb0, struct.pack('<f', f32(math.cos(ang)))))
        ch.append((0x30, struct.pack('<i', rng.choice((0, 0, 0, 0, 1, 2, 4, 5)))))
        for off in (0x17c, 0x180, 0x184):
            ch.append((off, struct.pack('<i', 1 if r() < 0.08 else 0)))
        ch.append((0x8a8, struct.pack('<i', rng.choice((0, 0, 1)))))
        x, y, z = self.position(a)
        ch.append((0x8ac, struct.pack('<3f', f32(x + rng.uniform(-300, 300)), f32(y + rng.uniform(-300, 300)), z)))
        ch.append((0x8cc, struct.pack('<i', rng.choice((0, 1, 1)))))
        ch.append((0x79c, struct.pack('<i', rng.choice((0, 0, 0, 1)))))
        ch.append((0x7c8, struct.pack('<f', rng.choice((0.0, 0.5, 3.0, 80.0, 5000.0)))))
        ch.append((0x794, struct.pack('<f', rng.choice((1.0, 0.8, 0.45, 0.39, 0.0, -1.0)))))
        ch.append((0x8d0, struct.pack('<i', rng.choice((0, 0, 0, 1)))))
        ch.append((0x88c, struct.pack('<f', rng.choice((0.0, 0.0, -1.0, 5.0)))))
        ch.append((0x34, struct.pack('<i', rng.choice((0, 1, -1, 1, -1)))))
        ch.append((0x28, struct.pack('<i', rng.choice((0, 1)))))
        ch.append((0x8d4, bytes(4)))
        self.write_fields(a, ch)
        # the orders
        control = o.r32(a + 0x1c8)
        orders = o.r32(control + 8)
        words = [rng.choice((-1, 0, 1)), rng.choice((0, 0, 1, 0x100, 0x10000)), bits(rng.choice((0.0, 30.0, 100.0))),
                 rng.choice((0, 100, -100, 50, rng.randrange(-100, 101))), rng.choice((0, 16, -16))]
        o.u32(orders + 4, u32(words[0]))
        o.u32(orders + 8, u32(words[1]))
        o.u32(orders + 0xc, words[2])
        o.write(orders + 0x10, bytes([words[3] & 0xff, words[4] & 0xff]))
        p.probe_em_orders(self.o2p[a], 1, (I32 * 5)(*[s32(w) for w in words]))
        # the actor
        app = o.r32(a + 0x1c4)
        g = [rng.choice((0, 1, 2, 3)), rng.choice((0, 0, 1)), bits(rng.choice((0.0, 6.0, -3.0, 40.0))),
             rng.choice((0, 0, 1))]
        o.u32(app + 0x58, g[0])
        o.u32(app + 0x84, g[1])
        o.u32(app + 0x64, g[2])
        o.u32(app + 0x70, g[3])
        p.probe_em_actor(self.o2p[a], 1, (I32 * 4)(*[s32(w) for w in g]))
        # the pilot
        pilot = self.pilot_of[a]
        x, y, z = self.position(a)
        for off, data in ((0x1db8, struct.pack('<i', rng.choice((0, 1, 1, 2, 3, 4, 5)))),
                          (0xe90, struct.pack('<3f', f32(x + rng.uniform(-200, 200)), f32(y + rng.uniform(-200, 200)),
                                              z)),
                          (0x1e30, struct.pack('<2i', rng.choice((0, 1)), rng.choice((0, 1)))),
                          (0x1dbc, struct.pack('<i', rng.choice((0, 1, 1, 2, 3, 4, 5)))),
                          (0x1db4, struct.pack('<f', f32(rng.choice((0.0, 5.0))))),
                          (0xe83, bytes([rng.choice((0, 1, 2))])),
                          (0x1da8, struct.pack('<i', rng.choice((0, 2, 10)))),
                          (0x964, struct.pack('<i', rng.choice((0x10, 0x10, 0x11, 0x11, 4, 5, 0))))):
            self.pilot_write(pilot, off, data)
        t = rng.choice([w for w in self.walkers if w != a] + [0, 0])
        self.pilot_write_pointer(pilot, 0x1e28, t, self.o2p[t] if t else None)
        if r() < 0.4:  # (the goal its mode's: a pivot under way)
            self.pilot_write(pilot, 0x1dbc, bytes(o.read(pilot + 0x1db8, 4)))
        if r() < 0.6:
            self.write_path(rng, a, self.paths[a][rng.randrange(2)])

    def settle_velocity(self, a, what):
        """The actor's velocity (a float: setJumpParameters' x87 quotient) within a tolerance, then the original's
        bits on both sides so the actor's bytes compare."""
        o, p = self.o, self.probe
        app = o.r32(a + 0x1c4)
        g = (I32 * 4)()
        p.probe_em_actor(self.o2p[a], 0, g)
        x, y = f_of(o.r32(app + 0x64)), f_of(g[2])
        if not (x == y or abs(x - y) <= 1e-5 * max(1.0, abs(x))):
            raise Fail(f'{what}: its actor\'s velocity: original {x!r}, port {y!r}')
        if o.r32(app + 0x64) != u32(g[2]):
            g[2] = s32(o.r32(app + 0x64))
            p.probe_em_actor(self.o2p[a], 1, g)
            self.counts['actor velocity within tolerance'] = self.counts.get('actor velocity within tolerance', 0) + 1

    def compare_state(self, a, what):
        o, p = self.o, self.probe
        self.settle_velocity(a, what)
        self.compare_elemental(a, what)
        control = o.r32(a + 0x1c8)
        orders = o.r32(control + 8)
        w = (I32 * 5)()
        p.probe_em_orders(self.o2p[a], 0, w)
        orig = (s32(o.r32(orders + 4)), s32(o.r32(orders + 8)), f_of(o.r32(orders + 0xc)),
                s8(o.read(orders + 0x10, 1)[0]), s8(o.read(orders + 0x11, 1)[0]))
        port = (w[0], w[1], f_of(w[2]), s8(w[3]), s8(w[4]))
        x, y = orig[2], port[2]
        if x != y and abs(x - y) <= 1e-5 * max(1.0, abs(x)):
            # (field0c: distanceFrom's float, within a tolerance; the original's bits carried to the port's)
            w[2] = s32(o.r32(orders + 0xc))
            p.probe_em_orders(self.o2p[a], 1, w)
            port = orig[:2] + (x,) + port[3:]
            self.counts['orders field0c within tolerance'] = self.counts.get('orders field0c within tolerance', 0) + 1
        self.check(f'{what}: its orders', orig, port)
        app = o.r32(a + 0x1c4)
        g = (I32 * 4)()
        p.probe_em_actor(self.o2p[a], 0, g)
        self.check(f'{what}: its actor\'s gesture, jumpReady, jumping',
                   (s32(o.r32(app + 0x58)), s32(o.r32(app + 0x84)), s32(o.r32(app + 0x70))), (g[0], g[1], g[3]))
        for k, (pa, pc) in enumerate(self.paths[a]):
            x, y = bytes(o.read(pa, PATH_SIZE)), ctypes.string_at(pc, PATH_SIZE)
            if x != y:
                i = next(i for i in range(PATH_SIZE) if x[i] != y[i]) & ~3
                raise Fail(f'{what}: its path {k} at +{i:#x}: original {x[i:i + 4].hex()}, port {y[i:i + 4].hex()}')

    def move_call(self, rng, a, what):
        o, p = self.o, self.probe
        fn = rng.choice(WEIGHTS)
        what = f'{what}: {NAME[fn]}'
        self.counts[NAME[fn]] = self.counts.get(NAME[fn], 0) + 1
        words = (U64 * 12)()
        out = (U64 * 8)()
        args = ()
        cells = o.alloc(0x20)
        o.write(cells, bytes(0x20))
        if fn == 29:
            v = [rng.choice((0, 0, rng.randrange(-64, 64))), rng.choice((0, 100, -100, rng.randrange(-100, 101))),
                 bits(rng.choice((0.0, 12.5, -3.0))), rng.choice((-1, 0, 1)), rng.choice((-1, -1, 2)),
                 rng.choice((-100, 20)), rng.choice((100, -20))]
            o.write(cells, struct.pack('<bbxx', v[0], v[1]) + struct.pack('<I4i', v[2], *v[3:]))
            args = (cells, cells + 1, cells + 4, cells + 8, cells + 0xc, cells + 0x10, cells + 0x14)
            words = (U64 * 12)(*[u32(x) for x in v])
        elif fn == 30:
            v = [rng.choice((0, 100, -100, 7)), rng.choice((-1, 0, 1, 2))]
            o.write(cells, struct.pack('<bxxx', v[0]) + struct.pack('<i', v[1]))
            args = (cells, cells + 4)
            words = (U64 * 12)(*[u32(x) for x in v])
        elif fn == 31:
            v = [rng.choice((0, 0, rng.randrange(-64, 64))), rng.choice((0, 100, -100, rng.randrange(-100, 101))),
                 bits(rng.choice((0.0, 12.5))), rng.choice((-1, 0, 1, 2)), rng.choice((-100, -100, 20, 0)),
                 rng.choice((100, 100, 60, -20))]
            o.write(cells, struct.pack('<bbxx', v[0], v[1]) + struct.pack('<I3i', v[2], *v[3:]))
            args = (cells, cells + 1, cells + 4, cells + 8, cells + 0xc, cells + 0x10)
            words = (U64 * 12)(*[u32(x) for x in v])
        pilot = self.pilot_of[a]
        before = (s32(o.r32(a + 0x30)), o.r32(a + 0x798), o.r32(a + 0x8d0), s32(o.r32(pilot + 0x1db8)),
                  s32(o.r32(pilot + 0x1dbc)))
        ans = self.call(ORIG[fn], ecx=a, args=args)
        c = p.probe_el_call(self.o2p[a], fn, words, out)
        if fn == 34:
            x, y = float(o.st0()), f_of(out[0])
            if not (abs(x - y) <= 1e-5 * max(1.0, abs(x)) or (math.isnan(x) and math.isnan(y))):
                raise Fail(f'{what}: original {x!r}, port {y!r}')
        elif fn in (26, 27, 29, 33):
            self.check(f'{what}: its answer', s32(ans), c)
            key = f'{NAME[fn]} answers {c}'
            if fn == 27:
                key += f' (mode {before[3]}, goal {before[4]})'
            self.counts[key] = self.counts.get(key, 0) + 1
        if fn == 33:
            after = (s32(o.r32(a + 0x30)), o.r32(a + 0x798), o.r32(a + 0x8d0))
            for key, hit in (('update: burnt out (an explosion, a crater)', before[1] == 0 and after[1] == 1),
                             ('update: a marine died off screen', before[0] != 2 and after[0] == 2),
                             ('update: let go (+0x8d0 set)', before[2] == 0 and after[2] == 1),
                             ('update: a dead one waited', before[0] == 2 and before[1] == after[1])):
                if hit:
                    self.counts[key] = self.counts.get(key, 0) + 1
        if fn in (29, 30, 31):
            raw = bytes(o.read(cells, 0x20))
            if fn == 29:
                got = (s8(raw[0]), s8(raw[1]), f_of(struct.unpack_from('<I', raw, 4)[0])) + \
                    struct.unpack_from('<4i', raw, 8)
                port = (s8(out[0]), s8(out[1]), f_of(out[2]), s32(u32(out[3])), s32(u32(out[4])), s32(u32(out[5])),
                        s32(u32(out[6])))
            elif fn == 31:
                got = (s8(raw[0]), s8(raw[1]), f_of(struct.unpack_from('<I', raw, 4)[0])) + \
                    struct.unpack_from('<3i', raw, 8)
                port = (s8(out[0]), s8(out[1]), f_of(out[2]), s32(u32(out[3])), s32(u32(out[4])), s32(u32(out[5])))
            else:
                got = (s8(raw[0]), struct.unpack_from('<i', raw, 4)[0])
                port = (s8(out[0]), s32(u32(out[1])))
            self.check(f'{what}: its out words', got, port)
            if fn == 29:
                key = f'updateMovePath jump {port[3]} newMode {port[4]}'
                self.counts[key] = self.counts.get(key, 0) + 1
        return fn

    def round(self, rng, r):
        a = rng.choice(self.walkers)
        what = f'round {r}: elemental {a:#x}'
        self.draw(rng, a)
        seed = rng.randrange(1 << 32)
        self.o.u32(RAND_SEED, seed)
        self.probe.probe_mr_seed(1, seed)
        self.compare_state(a, f'{what}: drawn')
        fn = self.move_call(rng, a, what)
        self.compare_state(a, f'{what}: {NAME[fn]}')
        if fn in (32, 33):
            self.compare_craters(f'{what}: {NAME[fn]}')
        self.check(f'{what}: the random seed', self.o.r32(RAND_SEED), self.probe.probe_mr_seed(0, 0))
        self.compare_pilots(what)
        self.compare_fatals(what)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 1500
    start = time.time()
    rng = random.Random(1110)
    t = ElemMove(rng)
    o, p = t.o, t.probe
    counts = t.counts
    t.ident_of = {}
    done = 0
    try:
        terrobj_world(t, rng, PACKET_KIND)
        t.make_sides()
        p.probe_bd_hooks()
        t.setup_elementals()
        t.compare_all('the sides made')
        for k in tb.BUILDINGS:
            for ident in t.idents[k]:
                t.piece_world()
                t.new_building(k, f'{fx.NAMES[k]} {ident}', ident, listed=0)
        t.marine_world(rng)
        t.prepare(rng)
        t.compare_all('the walkers\' world made')
        for r in range(rounds):
            t.round(rng, r)
            done += 1
        p.probe_mr_unhook()
        p.probe_el_unhook()
        p.probe_bd_unhook()
        p.probe_to_unhook()
        p.probe_tr_unhook()
        p.probe_fx_unhook()
        t.pilots_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e} (after {counts})')
    except UcError as e:
        eip = o.uc.reg_read(UC_X86_REG_EIP)
        finish(False, f'FAIL: the original stopped at {eip:#x} ({e}), after {counts}')
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    finish(True, f'PASS: {done} of {rounds} rounds ({fns}); {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
