"""The ground vehicles, part 2 (docs/vehicles.md, MC1-119): a vehicle's movement, against the original x86. Its
updateMovement and the functions it calls (pivotTo, calcThrottleLimits, updateMoveStateGoal, updateMovePath,
setNextMovePath, setControlSettings, updateTurret) and the slots getSpeedState, canMove and getThrottle.

    .venv/bin/python tests/differential/test_gvmove.py [worlds [steps]]

test_refit.py's world (the real map, real pilots with their paths, the object map, a vehicle among the movers) with each
vehicle given a type with dynamics, a GVAppearance, and a control with orders. The original's vtable is the plain
Mover's with the vehicle's slots set. Each round draws the vehicle's place, frame and flags, its pilot's move mode,
goal, target, order and path (the current step near the vehicle now and then, so that it is reached), the type's rates,
the orders in the control and the globals the movement reads, then calls one of the functions (mostly updateMovement)
on both sides, in a network game now and then, and compares the answer, the out parameters, the control's orders,
MaxVelocityMag, and everything else the world compares (movers, pilots with their paths, heaps, logs).
"""
import ctypes
import os
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from original import finish  # noqa: E402
from terrain import GAME_MAP, Fail, f32  # noqa: E402
from test_effects import I32, P  # noqa: E402
from test_mover import HEAP_MALLOC  # noqa: E402
from test_mover_paths import PILOT_VEHICLE  # noqa: E402
from test_refit import VEHICLE, Refit  # noqa: E402
from test_wchunk import FILE_CTOR, FILE_DELETE, FILE_DTOR, FILE_NEW, FILE_WRITE_STRING  # noqa: E402
from test_refit import TMAP_GLOBAL  # noqa: E402
from fastfiles import s32  # noqa: E402
from warrior import PILOT_PATHS  # noqa: E402

I8P, F32P = ctypes.POINTER(ctypes.c_int8), ctypes.POINTER(ctypes.c_float)
U8P = ctypes.POINTER(ctypes.c_uint8)
SIGNATURES = {
    'probe_gm_type_new': ([ctypes.c_int32] * 4, P), 'probe_gm_rates': ([P] + [ctypes.c_int32] * 4, None),
    'probe_gm_appearance_new': ([ctypes.c_int32], P), 'probe_gm_appearance_state': ([P, ctypes.c_int32], None),
    'probe_gm_data_new': ([P], None), 'probe_gm_data_drop': ([P], None),
    'probe_gm_data_get': ([P, U8P], None), 'probe_gm_data_set': ([P, U8P], None),
    'probe_gm_call': ([P, ctypes.c_int32, ctypes.c_float, I8P, ctypes.POINTER(ctypes.c_int32), F32P], ctypes.c_int32),
    'probe_gm_globals': ([ctypes.c_float, ctypes.c_int32, ctypes.c_int32], None),
    'probe_gm_maxvel': ([], ctypes.c_float), 'probe_gm_set_maxvel': ([ctypes.c_float], None),
    'probe_gm_tables': ([F32P], None), 'probe_gm_tail_set': ([P, U8P], None), 'probe_gm_tail_get': ([P, U8P], None),
}
# The original's addresses: the vehicle's vtable slots the port has, and the globals.
SLOT_FUNCTIONS = {0x1d4: 0x0066c4e0, 0x234: 0x0066cf10, 0x338: 0x0066a320, 0x378: 0x0066a330}
SWEEP_TIME, MINE_SWEEP, MINE_LAY, MAX_VELOCITY = 0x007de518, 0x00808fdc, 0x00808ca4, 0x007de664
TILE_TABLE, OVERLAY_TABLE = 0x0078fd8c, 0x00790050
# The function numbers of probe_gm_call: (address, takes ecx only).
FUNCTIONS = {0: 0x0066c4e0, 1: 0x0066a320, 2: 0x0066a330, 3: 0x0066cf10, 4: 0x0066bd90, 5: 0x0066c500, 6: 0x0066cdb0,
             7: 0x0066c3f0, 8: 0x0066cca0, 9: 0x0066ccf0, 10: 0x0066c6f0}
NAMES = ('getSpeedState', 'canMove', 'getThrottle', 'updateMovement', 'pivotTo', 'updateMoveStateGoal', 'updateTurret',
         'calcThrottleLimits', 'setNextMovePath', 'setControlSettings', 'updateMovePath')
# Places the round must reach in the original, by address (counted as they run).
COVER = {
    0x0066c4e0: 'getSpeedState', 0x0066a320: 'canMove', 0x0066a330: 'getThrottle', 0x0066cf10: 'updateMovement',
    0x0066bd90: 'pivotTo', 0x0066c3f0: 'calcThrottleLimits', 0x0066c500: 'updateMoveStateGoal',
    0x0066c6f0: 'updateMovePath', 0x0066cca0: 'setNextMovePath', 0x0066ccf0: 'setControlSettings',
    0x0066cdb0: 'updateTurret',
    0x0066cf30: 'movement: disable', 0x0066cf5b: 'movement: shut down', 0x0066cf80: 'movement: start up',
    0x0066cf49: 'movement: captured or disabled', 0x0066d029: 'movement: path done', 0x0066cfd2: 'movement: drive',
    0x0066bf7b: 'pivot 3: turn', 0x0066bf4e: 'pivot 3: aligned', 0x0066c134: 'pivot 4: turn',
    0x0066c21b: 'pivot 4: aligned', 0x0066c27f: 'pivot 5: aim', 0x0066c2cf: 'pivot 5: aimed', 0x0066c34b: 'pivot 5: none',
    0x0066c39c: 'pivot: mode from goal', 0x0066c3d4: 'pivot: resume', 0x0066c0b7: 'pivot 4: entered',
    0x0066bf97: 'pivot 3: side', 0x0066c142: 'pivot 4: side',
    0x0066c664: 'goal 1 to 2', 0x0066c6a5: 'goal 2 to 1', 0x0066c6b8: 'goal: no steps', 0x0066c550: 'goal: running',
    0x0066c82d: 'path: yield', 0x0066c885: 'path: ahead of the other', 0x0066c872: 'path: wait', 0x0066c84b: 'path: wait set',
    0x0066c969: 'path: step reached', 0x0066ca51: 'path: last step', 0x0066ca13: 'path 1/1: turn', 0x0066ca6c: 'path 1/1: turn left',
    0x0066caf7: 'path 2/2: reverse', 0x0066cb47: 'path 2/2: clamped', 0x0066ca9f: 'path: pause 3', 0x0066cabb: 'path: pause 4',
    0x0066cace: 'path: pause 1', 0x0066cc28: 'path: sweeping', 0x0066cc43: 'path: laying', 0x0066cc70: 'path: route goes on',
    0x0066c8d5: 'path: past the end', 0x0066cbef: 'path: no steps', 0x0066ccc3: 'next: path cleared',
    0x0066ccd7: 'next: orders cleared', 0x0066cd46: 'settings: below', 0x0066cd55: 'settings: above',
    0x0066ce77: 'turret: acts', 0x0066ce9b: 'turret: clamped', 0x0066ce42: 'turret: wrap up', 0x0066ce57: 'turret: wrap down',
    0x0066cde6: 'turret: target', 0x0066ce1c: 'turret: attack point',
}


def bits(f):
    return struct.unpack('<I', struct.pack('<f', f))[0]


class GVMove(Refit):
    mover_count = (6, 8)

    def __init__(self):
        super().__init__()
        o = self.o
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        vt = self.vtables[VEHICLE]
        for slot, fn in SLOT_FUNCTIONS.items():
            o.u32(vt + slot, fn)
        self.scr = o.alloc(0x80)
        self.eq = {}
        self.reached = {}

        def hit(uc, address, size, name):
            self.reached[name] = self.reached.get(name, 0) + 1
        for address, name in COVER.items():
            o.uc.hook_add(UC_HOOK_CODE, hit, name, begin=address, end=address)
        self.tables_checked = False
        self.rounds = {}

    # The vehicle's parts.
    def equip(self, rng, a, w):
        o, p = self.o, self.probe
        c = self.ports[a]
        t = o.alloc(0x80)
        o.write(t, bytes(0x80))
        o.u32(t, self.type_vt)
        dyn = o.alloc(0x20)
        o.write(dyn, bytes(0x20))
        o.u32(t + 0x5c, dyn)
        tc = p.probe_gm_type_new(0, 0, 0, 0)
        self.pair(t, tc)
        ap = o.alloc(0x100)
        o.write(ap, bytes(0x100))
        o.u32(ap, self.app_vt)
        ac = p.probe_gm_appearance_new(0)
        self.pair(ap, ac)
        raw, words = self.port_words(a)
        ptrs = [(0x14, t, tc), (0x1c4, ap, ac)]
        ctl = o.r32(a + 0x1c8)
        if not ctl:
            ctl = self.call(HEAP_MALLOC, ecx=self.cache_orig, args=(0xc,)) & 0xffffffff
            cc = p.probe_mo_control_new()
            self.check(f'{w}: the control\'s block', ctl, p.probe_mo_block(cc))
            o.write(ctl, bytes(0xc))
            self.zero_slack(self.cache_orig, ctl, 0xc)
            self.blocks[a].append((ctl, 0xc))
            ptrs.append((0x1c8, ctl, cc))
        data = o.alloc(0x18)
        o.write(data, bytes(0x18))
        o.u32(ctl + 8, data)
        self.mover_set(a, ptrs=ptrs)
        p.probe_gm_data_new(c)
        self.eq[a] = (dyn, tc, ap, ac, data)

    def world_made(self, rng, w):
        super().world_made(rng, w)
        self.eq = {}
        for a in self.mine:
            if self.kinds[a] == VEHICLE:
                self.equip(rng, a, w)
        self.compare_everything(f'{w}: vehicles equipped')

    def world_ending(self, rng, w):
        # (the orders and the appearance are the test's: not let go with the vehicle)
        for a, (dyn, tc, ap, ac, data) in self.eq.items():
            ctl = self.o.r32(a + 0x1c8)
            if ctl:
                self.o.u32(ctl + 8, 0)
                self.probe.probe_gm_data_drop(self.ports[a])
            self.mover_set(a, ptrs=[(0x1c4, 0, 0)])
        self.eq = {}
        super().world_ending(rng, w)

    # The orders in the control, both sides.
    def orders_get(self, a):
        out = (ctypes.c_uint8 * 0x18)()
        self.probe.probe_gm_data_get(self.ports[a], out)
        return bytes(out)

    def orders_set(self, a, data):
        self.o.write(self.eq[a][4], data)
        self.probe.probe_gm_data_set(self.ports[a], (ctypes.c_uint8 * 0x18)(*data))

    def compare_tail_fields(self, a, what):
        out = (ctypes.c_uint8 * 24)()
        self.probe.probe_gm_tail_get(self.ports[a], out)
        orig = b''.join(self.o.read(a + off, 4) for off in (0x8a4, 0x8ac, 0x8b8, 0x8d0, 0x8d4, 0x8d8))
        if orig != bytes(out):
            k = next(i for i in range(24) if orig[i] != out[i])
            raise Fail(f'{what}: the vehicle\'s field {k // 4}: original {orig.hex()}, port {bytes(out).hex()}')

    def compare_orders(self, a, what):
        orig, port = self.o.read(self.eq[a][4], 0x18), self.orders_get(a)
        if orig != port:
            k = next(i for i in range(0x18) if orig[i] != port[i])
            raise Fail(f'{what}: the control\'s orders +{k:#x}: original {orig.hex()}, port {port.hex()}')

    # A round's draws.
    def draw_vehicle(self, rng, m, pilot):
        o, p = self.o, self.probe
        clock = self.clock
        dyn, tc, ap, ac, data = self.eq[m]
        rates = [rng.choice((0, 20, 90, 360)), rng.choice((0, 90, 360, 720)), rng.choice((0, 45, 90, 200)),
                 rng.choice((0, 30, 45, 90, 170))]
        o.write(dyn + 4, struct.pack('<iii', *rates[:3]))
        o.u32(dyn + 0x18, rates[3])
        p.probe_gm_rates(tc, *rates)
        state = rng.choice((1, 1, 1, 0, 2))
        o.u32(ap + 0x74, state)
        p.probe_gm_appearance_state(ac, state)
        self.orders_set(m, struct.pack('<4xIbbbxiII', rng.choice((0, 0, 5)), rng.choice((0, 6, -6, 100)),
                                       rng.choice((0, 100, -100, 50)), rng.choice((0, 30, -30, 64)), -1,
                                       rng.choice((0, 1)), rng.choice((0, 1))))
        x, y, z = struct.unpack('<3f', o.read(m + 0x18, 12))
        name = bytes([rng.choice((0, 0, 0, 1))])
        flags = [(0xdc, name), (0x170, struct.pack('<f', f32(rng.choice((-5.0, -1.0, -1.0, 0.0, 2.5))))),
                 (0x17c, struct.pack('<i', rng.choice((0, 0, 0, 0, 1)))),
                 (0x180, struct.pack('<i', rng.choice((0, 0, 0, 0, 1)))),
                 (0x184, struct.pack('<i', rng.choice((0, 0, 0, 0, 0, 1)))),
                 (0x30, struct.pack('<i', rng.choice((0, 0, 0, 0, 1, 2)))),
                 (0x5c, bytes([rng.choice((5, 5, 5, 0xd, 0xf))])),
                 (0x7bc, struct.pack('<i', rng.choice((-1, -1, 0, 1)))),
                 (0x7c0, struct.pack('<f', f32(clock + rng.choice((-30.0, -1.0, 0.5, 3.0))))),
                 (0x260 + 0x50, struct.pack('<i', rng.choice((0, 1)))),
                 (0xa0, struct.pack('<9f', *self.frame(rng)))]
        self.mover_set(m, flags)
        tail = struct.pack('<ifiifi', rng.choice((0, 1, 1)),
                           f32(rng.choice((0.0, rng.uniform(-180, 180), rng.uniform(-5, 5)))), 1,
                           rng.choice((0, 1)), f32(rng.choice((-1.0, 0.0, 2.0, 50.0))), rng.choice((0, 1)))
        for off, k in ((0x8a4, 0), (0x8ac, 4), (0x8b8, 8), (0x8d0, 12), (0x8d4, 16), (0x8d8, 20)):
            o.write(m + off, tail[k:k + 4])
        p.probe_gm_tail_set(self.ports[m], (ctypes.c_uint8 * 24)(*tail))
        sweep = f32(rng.choice((0.0, 5.0, 100.0)))
        throttles = rng.choice((0, 30, -50, 100)), rng.choice((0, 20, -100, 100))
        o.write(SWEEP_TIME, struct.pack('<f', sweep))
        o.u32(MINE_SWEEP, throttles[0] & 0xffffffff)
        o.u32(MINE_LAY, throttles[1] & 0xffffffff)
        p.probe_gm_globals(sweep, *throttles)
        o.write(MAX_VELOCITY, struct.pack('<f', 0.0))
        p.probe_gm_set_maxvel(0.0)

    def draw_pilot(self, rng, m, pilot):
        o = self.o
        self.pilot_fields(rng, pilot)
        mode = rng.choice((1, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6, 0))
        goal = rng.choice((mode, mode, 1, 2, 3, 4, 5, 0))
        write = [(0x1db8, struct.pack('<ii', mode, goal)), (0x1dc0, struct.pack('<i', rng.choice((0, 1)))),
                 (0x1dc4, struct.pack('<f', f32(rng.choice((-1.0, -1.0, 0.0, 5.0))))),
                 (0x1dcc, struct.pack('<f', f32(rng.choice((-1.0, -1.0, -2.0, 0.0, self.clock - 1.0, self.clock + 4.0))))),
                 (0x1dd0, struct.pack('<i', rng.choice((0, 0, 1)))),
                 (0x964, struct.pack('<i', rng.choice((0x11, 0x11, 0x10, 2, 3, 0, 5)))),
                 (0x95c, struct.pack('<i', rng.choice((0, 1)))),
                 (0xa3c, struct.pack('<i', rng.choice((0, 1, 1)))),
                 (0xd74, struct.pack('<i', rng.choice((0, 1)))),
                 (0xe83, bytes([rng.choice((0, 1, 2, 2))])),
                 (0x1da8, bytes([rng.choice((0, 1, 3, 10))]))]
        x, y, z = struct.unpack('<3f', o.read(m + 0x18, 12))
        write.append((0x1de4, struct.pack('<3f', f32(x + rng.uniform(-300, 300)), f32(y + rng.uniform(-300, 300)),
                                          f32(z))))
        for off, data in write:
            self.pilot_write(pilot, off, data)
        if rng.random() < 0.5:
            self.set_last_target(pilot, rng.choice([t for t in self.mine if t != m] + [0]))
        # (the group's point has a pilot: the original asks it for its path, and crashes with none: the bounds test)
        group = o.r32(m + 0x188)
        point = o.r32(group + 0x3c) if group else 0
        if point in self.kinds and not o.r32(point + 0x124):
            other = rng.choice(self.pilots)
            self.mover_set(point, ptrs=[(0x124, other, self.o2p[other])])

    def routes_inside(self):
        """Every pilot on a long-range route (+0xe83 2) with its path's global step inside the route: the original's
        getMoveDistanceLeft 0x6a3660 adds the cost at route[step] (+0xed4 + 0x30 * step), and a negative step reads the
        pilot's fields before it (the port's FIX (A) adds nothing)."""
        o = self.o
        ports = dict(self.paths)
        for a in self.pilots:
            if o.read(a + 0xe83, 1)[0] != 2:
                continue
            for j in range(2):
                pa = o.r32(a + PILOT_PATHS + 4 * j)
                if pa and s32(o.r32(pa + 0x160c)) < 0:
                    self.write_both(pa + 0x160c, ports[pa] + 0x160c, struct.pack('<i', 0))

    def draw_paths(self, rng, m, pilot):
        o = self.o
        ports = dict(self.paths)
        x, y, z = struct.unpack('<3f', o.read(m + 0x18, 12))
        for j in range(2):
            pa = o.r32(pilot + PILOT_PATHS + 4 * j)
            pc = ports[pa]
            n = rng.choice((0, 1, 2, 3, 6, rng.randrange(1, 30)))
            nswnp = rng.choice((n, n, n, rng.randrange(n + 1)))
            cur = rng.choice((0, 0, rng.randrange(n + 1), n, max(n - 1, 0)))
            self.write_both(pa + 0x18, pc + 0x18, struct.pack('<3i', n, nswnp, cur))
            self.write_both(pa + 0x160c, pc + 0x160c, struct.pack('<i', rng.randrange(-2, 12)))
            if rng.random() < 0.8:
                for i in (cur, cur + 1):
                    if i < 200:
                        reach = rng.choice((2.0, 8.0, 14.0, 60.0, 400.0))
                        at = struct.pack('<3f', f32(x + rng.uniform(-reach, reach)), f32(y + rng.uniform(-reach, reach)),
                                         f32(z))
                        off = 0x28 + 0x1c * i + 0xc
                        self.write_both(pa + off, pc + off, at)

    # A round's call, on both sides.
    def call_both(self, rng, m, fn, what):
        o, p = self.o, self.probe
        c = self.ports[m]
        S = self.scr
        steer = rng.choice((0, 0, rng.randrange(-120, 120)))
        throttle = rng.choice((0, -1, rng.randrange(-100, 101), 100, -100))
        turn = f32(rng.choice((0.0, rng.uniform(-200, 200), rng.uniform(-3, 3))))
        longs = [rng.choice((-100, -50, 0, 200, 70000, -70000)), rng.choice((100, 50, 0, -100, 70000, -70000)),
                 rng.choice((-100, 100, 30))]
        f = f32(rng.choice((0.0, rng.uniform(-200, 200), rng.uniform(-3, 3))))
        mode = -1
        if fn == 10:
            longs = [mode, rng.choice((-100, -50)), rng.choice((100, 50))]
        o.write(S, struct.pack('<bb', steer, throttle))
        o.write(S + 0x10, struct.pack('<3i', *longs))
        o.write(S + 0x20, struct.pack('<f', turn))
        bytes_ = (ctypes.c_int8 * 2)(steer, throttle)
        longs_ = (ctypes.c_int32 * 3)(*longs)
        turn_ = ctypes.c_float(turn)
        args = {7: (S + 0x10, S + 0x14), 8: (S + 1,), 6: (bits(f),),
                9: (S, S + 1, S + 0x20, S + 0x10, S + 0x14),
                10: (S, S + 1, S + 0x20, S + 0x10, S + 0x14, S + 0x18)}.get(fn, ())
        if fn == 9:
            args = (S, S + 1, S + 0x20, S + 0x10, S + 0x14)

        def both():
            oret = self.call(FUNCTIONS[fn], ecx=m, args=args) & 0xffffffff
            pret = p.probe_gm_call(c, fn, f, bytes_, longs_, ctypes.byref(turn_))
            return oret, pret
        oret, pret = self.with_network(rng, both)
        if fn in (0, 1, 2, 4, 10):
            self.check(f'{what}: {NAMES[fn]}\'s answer', s32(oret), pret)
        ob = struct.unpack('<bb', o.read(S, 2))
        self.check(f'{what}: the bytes', list(ob), [bytes_[0], bytes_[1]])
        if fn in (7, 9, 10):
            ol = struct.unpack('<3i', o.read(S + 0x10, 12))
            self.check(f'{what}: the longs', list(ol), list(longs_))
        ot = struct.unpack('<f', o.read(S + 0x20, 4))[0]
        if fn in (9, 10) and abs(ot - turn_.value) > 1e-4 * max(1.0, abs(ot)):
            raise Fail(f'{what}: the turn: original {ot!r}, port {turn_.value!r}')
        self.compare_orders(m, what)
        self.compare_tail_fields(m, what)
        omv = struct.unpack('<f', o.read(MAX_VELOCITY, 4))[0]
        pmv = p.probe_gm_maxvel()
        if abs(omv - pmv) > 1e-3 * max(1.0, abs(omv)):
            raise Fail(f'{what}: MaxVelocityMag: original {omv!r}, port {pmv!r}')

    def move_step(self, rng, w):
        o = self.o
        if not self.tables_checked:
            tables = (ctypes.c_float * 402)()
            self.probe.probe_gm_tables(tables)
            orig = struct.unpack('<402f', o.read(TILE_TABLE, 177 * 4) + o.read(OVERLAY_TABLE, 225 * 4))
            self.check('the throttle tables', list(orig), list(tables))
            self.tables_checked = True
        vehicles = [a for a in self.mine if self.kinds[a] == VEHICLE and o.r32(a + 0x3c)]
        if not vehicles:
            return
        m = rng.choice(vehicles)
        self.mover_fields(rng, m, place=True)
        pilot = o.r32(m + 0x124)
        if not pilot:
            pilot = rng.choice(self.pilots)
            self.mover_set(m, ptrs=[(0x124, pilot, self.o2p[pilot])])
        self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
        for a in self.pilots:  # (the pilots asked for their distance have a unit, as in play)
            if not o.r32(a + PILOT_VEHICLE):
                self.pilot_write_pointer(a, PILOT_VEHICLE, m, self.ports[m])
        self.draw_vehicle(rng, m, pilot)
        self.draw_pilot(rng, m, pilot)
        self.draw_paths(rng, m, pilot)
        self.routes_inside()
        fn = rng.choice((3, 3, 3, 3, 3, 4, 4, 5, 5, 6, 7, 7, 8, 9, 9, 10, 10, 10, 0, 1, 2))
        self.rounds[fn] = self.rounds.get(fn, 0) + 1
        what = f'{w} {NAMES[fn]}'
        try:
            self.call_both(rng, m, fn, what)
            self.compare_everything(what)
        except UcError as e:
            o = self.o
            from unicorn.x86_const import UC_X86_REG_EIP, UC_X86_REG_ECX
            raise Fail(f'{what}: the original stopped at {o.uc.reg_read(UC_X86_REG_EIP):#x} with ecx '
                       f'{o.uc.reg_read(UC_X86_REG_ECX):#x} ({e}); vehicle {m:#x}, pilot {o.r32(m + 0x124):#x}')

    def step(self, rng, what):
        self.move_step(rng, what)


def main():
    worlds = int(sys.argv[1]) if len(sys.argv) > 1 else 100
    steps = int(sys.argv[2]) if len(sys.argv) > 2 else 50
    rng = random.Random(11901)
    t = GVMove()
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
    except Fail as e:
        finish(False, f'FAIL: {e}')
    missed = [n for n in COVER.values() if n not in t.reached]
    rounds = ', '.join(f'{NAMES[k]} {v}' for k, v in sorted(t.rounds.items()))
    reached = ', '.join(f'{k} {v}' for k, v in sorted(t.reached.items()))
    finish(not missed, f'{"ok" if not missed else "NOT REACHED " + str(missed)}: {worlds} worlds of {steps} rounds '
                       f'({rounds}); reached {reached}: as the original')


if __name__ == '__main__':
    main()
