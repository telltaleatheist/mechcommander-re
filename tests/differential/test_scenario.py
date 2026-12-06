"""Scenario's objective, timer, bonus, area and update functions (mission\\Scenario, MC1-135, docs/scenario.md) against
the original x86.

    .venv/bin/python tests/differential/test_scenario.py [rounds]

Each round puts the same scenario on both sides (the globals it reads, its fields, ten objectives and four areas,
drawn at random: free slots, NaN and negative timers, big and small times) and runs one function with random
arguments: setObjectiveStatus/Type/Pos and their checks with indexes off both ends of the count, setObjectiveTimer,
startObjectiveTimers, checkObjectiveTimer, getResourcePoints, setupBonus, objectInArea (circles, boxes, other
shapes) and update (the frame length, the turn, the time warnings, the noise; no start of the music, which would
play a sound and show the cursor) and render with no turn past the first. Compared after each: the answer (a float
as returned), the globals and fields it touches, every objective's and area's bytes, and the timers the application's
manager holds. The application's timers are the original's own three functions (aSystem::AddTimer and RemoveTimer,
aTimerManager::GetTimer) stood in for by a list of the same rules; the port's are the real manager.

setupBonus's text is the string 0x376 as the port loads it from the exe, put in the buffer by the stand-in for
cLoadString; the original's own sprintf runs. Not driven here: the music's start (the sound system and the cursor),
run's calls into the world, handleMultiplayMessage and checkAnyoneInCombat (tests/test_scenario_bounds.cpp).
"""
import ctypes
import math
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import STACK_TOP, Original, finish, load_probe  # noqa: E402
from terrain import Fail, bits, f32  # noqa: E402

U32P = ctypes.POINTER(ctypes.c_uint32)
OBJECTIVES, AREAS = 10, 4
GLOBALS = [0x00794730, 0x007a1c28, 0x00794734, 0x007f09c4, 0x008093f0, 0x008093f4, 0x008093f8, 0x007a9e2c,
           0x007f09c0, 0x00809430, 0x00809434, 0x00809410, 0x00809408, None, 0x008080ac, 0x008080a8, 0x007a1c48]
MISSION, SCENARIO, SOUND_SYSTEM, APPLICATION = 0x008087a8, 0x00809404, 0x00809454, 0x007aae80
FIELD_OFFSETS = [0x240, 0x230, 0x25c, 0x290, 0x294, 0x298, 0x29c, 0x2a0, 0x2a4, 0x2a8]
FUNCTIONS = {0: 0x0072fa10, 1: 0x00737d60, 2: 0x00737dc0, 3: 0x00737e20, 4: 0x00737eb0, 5: 0x00737ef0,
             6: 0x00737f30, 7: 0x00737f70, 8: 0x00737fb0, 9: 0x00737ff0, 10: 0x00738030, 11: 0x00737c60,
             12: 0x0072fc30}
STACK_ARGS = {0: 0, 1: 0, 2: 2, 3: 1, 4: 2, 5: 1, 6: 2, 7: 1, 8: 4, 9: 0, 10: 0, 11: 2, 12: 1}
TIMER_BASE = 0x49f1
GAME_WORDS = 17 + 10 + OBJECTIVES * 28 + AREAS * 4


def ftol(v):
    if not (-9223372036854775808.0 < v < 9223372036854775808.0):
        return 0
    return int(v) & 0xffffffff


def draw_float(rng):
    return rng.choice([0.0, 0.0, 0.5, 1.0, 2.5, 30.0, 61.0, 119.0, 1000.0, -3.0, -0.0, 7.25e5, float('nan'),
                       float('inf'), rng.uniform(-50, 300), rng.uniform(0, 3)])


def draw_status(rng):
    return rng.choice([1, 0, 1, 2, 3, 0xffffd8f1, 0xffffd8f1, 0x270f, rng.getrandbits(32)])


class Both:
    def __init__(self):
        self.p = load_probe()
        p = self.p
        p.probe_sc_set.argtypes, p.probe_sc_set.restype = [U32P], None
        p.probe_sc_get.argtypes, p.probe_sc_get.restype = [U32P], None
        p.probe_sc_clock.argtypes, p.probe_sc_clock.restype = [ctypes.c_uint32], None
        p.probe_sc_timers_reset.argtypes, p.probe_sc_timers_reset.restype = [], None
        p.probe_sc_timers.argtypes, p.probe_sc_timers.restype = [U32P], ctypes.c_int32
        p.probe_sc_string.argtypes, p.probe_sc_string.restype = [ctypes.c_char_p, ctypes.c_char_p], None
        p.probe_sc_object.argtypes, p.probe_sc_object.restype = [ctypes.c_float] * 3, None
        p.probe_sc_call.argtypes = [ctypes.c_int32] + [ctypes.c_uint32] * 4 + [U32P, ctypes.POINTER(ctypes.c_double)]
        p.probe_sc_call.restype = None
        o = self.o = Original()
        self.exe = str(o.exe)
        buf = ctypes.create_string_buffer(0x100)
        p.probe_sc_string(self.exe.encode(), buf)
        self.text = buf.value
        self.clock = 0
        self.model = []  # the original's timers: [id, interval, last, type, param, flag]
        self.pos = (0.0, 0.0, 0.0)

        self.scenario = o.alloc(0x2c0)
        self.objectives = o.alloc(OBJECTIVES * 0x70)
        self.areas = o.alloc(AREAS * 16)
        self.mission = o.alloc(0x50)
        self.object = o.alloc(0x20)
        self.vtable = o.alloc(0x400)
        o.u32(self.object, self.vtable)
        self.app = o.alloc(0xb00)
        self.manager = o.alloc(0x40)
        self.timer_memory = o.alloc(0x20)
        o.u32(self.app + 0xae4, self.manager)
        o.u32(APPLICATION, self.app)
        o.u32(SCENARIO, self.scenario)
        o.u32(MISSION, self.mission)
        o.u32(SOUND_SYSTEM, 0)

        def now(x):
            return self.clock
        o.stub_import(0x0077a304, now, 0)

        def get_position(x):
            out = x.arg(0)
            x.write(out, struct.pack('<3f', *self.pos))
            return out
        o.stub_function(self.code_at(0x100), get_position, 4)
        o.u32(self.vtable + 0x6c, self.code_at(0x100))
        o.stub_function(0x0073a5d0, lambda x: 0, 4)  # playBettySample: no sound system

        def fatal(x):
            raise Fail('Fatal called')
        o.stub_function(0x00644180, fatal, 0)

        def remove_timer(x):
            obj, tid = x.arg(0), x.arg(1) & 0xffff
            for i, t in enumerate(self.model):
                if t[0] == tid and obj == self.app:
                    del self.model[i]
                    break
            return 0
        o.stub_function(0x006155f0, remove_timer, 8)

        def add_timer(x):
            tid, interval, typ, param, flag = x.arg(1) & 0xffff, x.arg(2), x.arg(3), x.arg(4), x.arg(5)
            if x.arg(0) != self.app:
                raise Fail('AddTimer for another object')
            self.model.append([tid, interval, self.last_now, typ, param, flag])
            return 0
        o.stub_function(0x00615530, add_timer, 0x18)

        def get_timer(x):
            obj, tid = x.arg(0), x.arg(1) & 0xffff
            if obj != self.app:
                return 0
            for t in self.model:
                if t[0] == tid:
                    x.write(self.timer_memory, struct.pack('<II', t[1], t[2]))
                    return self.timer_memory
            return 0
        o.stub_function(0x00615fe0, get_timer, 8)

        def load_string(x):
            x.write(x.arg(2), self.text + b'\0')
            return len(self.text)
        o.stub_function(0x0075aa30, load_string, 0)
        self.last_now = 0

    def code_at(self, n):
        # a fixed stand-in address for each routine, made once
        if not hasattr(self, '_codes'):
            self._codes = {}
        if n not in self._codes:
            self._codes[n] = self.o.code(b'\xcc' * 16)
        return self._codes[n]

    def load(self, words):
        o = self.o
        for addr, w in zip(GLOBALS, words):
            if addr is not None:
                o.u32(addr, w)
        o.u32(MISSION_OVER, words[13])
        o.u32(0x007a1c4c, 200)
        o.u32(0x007a9e2c, 1 if words[7] else 0)
        o.u32(self.scenario + 0x1b4, 0)
        f = words[17:27]
        for off, w in zip(FIELD_OFFSETS, f):
            if off == 0x25c:
                o.write(self.scenario + off, bytes([w & 0xff]))
            else:
                o.u32(self.scenario + off, w)
        o.u32(self.scenario + 0x248, self.objectives)
        o.u32(self.scenario + 0x234, self.areas)
        o.write(self.objectives, struct.pack(f'<{OBJECTIVES * 28}I', *words[27:27 + OBJECTIVES * 28]))
        o.write(self.areas, struct.pack(f'<{AREAS * 4}I', *words[27 + OBJECTIVES * 28:]))
        arr = (ctypes.c_uint32 * GAME_WORDS)(*words)
        self.p.probe_sc_set(arr)

    def original_words(self):
        o = self.o
        out = []
        for addr in GLOBALS:
            out.append(o.r32(addr) if addr is not None else o.r32(MISSION_OVER))
        out[7] = 1 if out[7] else 0
        for off in FIELD_OFFSETS:
            if off == 0x25c:
                out.append(o.read(self.scenario + off, 1)[0])
            else:
                out.append(o.r32(self.scenario + off))
        out += struct.unpack(f'<{OBJECTIVES * 28}I', o.read(self.objectives, OBJECTIVES * 0x70))
        out += struct.unpack(f'<{AREAS * 4}I', o.read(self.areas, AREAS * 16))
        return out

    def port_words(self):
        arr = (ctypes.c_uint32 * GAME_WORDS)()
        self.p.probe_sc_get(arr)
        return list(arr)

    def port_timers(self):
        arr = (ctypes.c_uint32 * 800)()
        n = self.p.probe_sc_timers(arr)
        rest = list(arr)[:n]
        count = rest[0]
        out = []
        for i in range(count):
            r = rest[1 + 7 * i: 8 + 7 * i]
            if r[0] != 1:
                raise Fail('a timer for another object')
            out.append(r[1:])
        return out

    def call(self, fn, a=0, b=0, c=0, d=0):
        """Runs the function on both sides; returns (original's answer, port's answer)."""
        o = self.o
        self.last_now = ftol(self.scenario_time())
        self.p.probe_sc_clock(self.clock)
        args = {0: [], 1: [], 2: [a, b], 3: [a], 4: [a, b], 5: [a], 6: [a, b], 7: [a], 8: [a, b, c, d], 9: [],
                10: [], 11: [self.object, a], 12: [0]}[fn]
        o.write(STACK_TOP - 0x2000, b'\0' * 0x1000)
        ret = o.call(FUNCTIONS[fn], ecx=self.scenario, stack_args=args)
        st = None
        if fn == 3:
            st = o.st0()
        ret_p = ctypes.c_uint32()
        fret = ctypes.c_double()
        self.p.probe_sc_object(*self.pos)
        self.p.probe_sc_call(fn, a if fn != 11 else a, b, c, d, ctypes.byref(ret_p), ctypes.byref(fret))
        return ret, st, ret_p.value, fret.value

    def scenario_time(self):
        return struct.unpack('<f', struct.pack('<I', self.o.r32(0x007f09c4)))[0]


MISSION_OVER = 0  # set below


def main():
    global MISSION_OVER
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 4000
    rng = random.Random(135)
    t = Both()
    MISSION_OVER = t.mission + 0x44
    counts = {}
    try:
        for n in range(rounds):
            words = draw_world(rng, t)
            if rng.random() < 0.3:
                words[18] = AREAS
            t.clock = rng.choice([0, 1000, 20000, 5000000, rng.getrandbits(32)])
            t.p.probe_sc_timers_reset()
            t.model = []
            t.load(words)
            fn = rng.choice([0, 1, 2, 2, 3, 3, 4, 5, 6, 7, 8, 9, 10, 11, 11, 11, 11, 12])
            if fn == 12:
                words[8] = rng.choice([-5 & 0xffffffff, 0, 1])
                t.load(words)
            count = words[17]
            idx = rng.choice([-1, 0, 1, count - 1, count, count + 1, rng.randrange(-2, 13)])
            if fn in (1, 3) or (fn == 2):
                # timers: sometimes some there already, put on both sides the way the function does
                for k in range(rng.randrange(0, 4)):
                    pre = rng.randrange(0, 12)
                    ms = rng.choice([0.0, 1500.0, 90000.0, 2.0e9, -4.0])
                    t.call(2, pre, bits(f32(ms)))
            a, b, c, d = idx, 0, 0, 0
            if fn == 2:
                b = bits(f32(draw_float(rng) * rng.choice([1, 1000, 1e6])))
            elif fn in (4, 6):
                b = draw_status(rng)
            elif fn == 8:
                b, c, d = (bits(f32(draw_float(rng))) for _ in range(3))
            elif fn == 11:
                small = [0.0, 1.0, -1.0, 0.5, 2.0, float('nan'), float('inf')]
                t.pos = tuple(f32(rng.choice(small)) for _ in range(3))
                a = rng.randrange(-1, AREAS + 1)
                if 0 <= a < AREAS and rng.random() < 0.7:
                    base = 27 + OBJECTIVES * 28 + a * 4
                    t.pos = tuple(struct.unpack('<f', struct.pack('<I', words[base + k]))[0] +
                                  rng.choice([0.0, 0.0, 0.5, -0.5, 1.0]) for k in range(3))
                    if words[base + 3] & 0xff == 1 and rng.random() < 0.85:
                        ax = rng.choice([-1.0, -0.5, 0.0])
                        px = ax + rng.choice([0.0, 0.5, 1.0, 2.0])
                        py = px - ax + rng.choice([0.0, 0.5, 1.0])
                        ay = py - px + rng.choice([-1.0, -1.0, 0.0, 1.0])
                        pz = py - ay + rng.choice([-0.5, 0.0, 0.5, 0.5])
                        words[base], words[base + 1] = bits(f32(ax)), bits(f32(ay))
                        t.pos = (f32(px), f32(py), f32(pz))
                        t.load(words)
                    ay = struct.unpack('<f', struct.pack('<I', words[base + 1]))[0]
                    if rng.random() < 0.4:
                        t.pos = (t.pos[0], f32(t.pos[0] + ay), t.pos[2])
                    if rng.random() < 0.4:
                        t.pos = (t.pos[0], t.pos[1], f32(t.pos[1] + ay))
            if fn == 10:
                # a free slot below 9 (setupBonus asserts without one)
                free = rng.randrange(0, 9)
                words2 = t.port_words()
                for k in range(OBJECTIVES):
                    if k < free:
                        words2[27 + k * 28 + 22] = rng.choice([1, 0, 3])
                words2[27 + free * 28 + 22] = 0xffffd8f1
                t.load(words2)
            if fn == 10 and __import__('os').environ.get('SC_TRACE'):
                print([hex(t.port_words()[27 + k * 28 + 22]) for k in range(OBJECTIVES)], flush=True)
            before_o = t.original_words()
            before_p = t.port_words()
            if before_o != before_p:
                raise Fail(f'round {n}: the two sides differ before the call')
            print("round", n, "fn", fn, flush=True) if __import__("os").environ.get("SC_TRACE") else None
            ro, st, rp, fp = t.call(fn, a, b, c, d)
            counts[fn] = counts.get(fn, 0) + 1
            if fn == 3:
                want = float(st) if not isinstance(st, float) else st
                if not close(want, fp):
                    raise Fail(f'round {n}: checkObjectiveTimer({a}): original {want!r}, port {fp!r}')
            elif fn not in (1, 8, 10) and ro != rp:
                raise Fail(f'round {n}: function {fn} args {(a, b, c, d)}: original {ro:#x}, port {rp:#x}')
            wo, wp = t.original_words(), t.port_words()
            if wo != wp:
                for k, (x, y) in enumerate(zip(wo, wp)):
                    if x != y:
                        raise Fail(f'round {n}: function {fn} args {(a, b, c, d)}: word {k}: original {x:#x}, port {y:#x}')
            tp = t.port_timers()
            to = [[tid, iv, last, typ, par, fl] for tid, iv, last, typ, par, fl in t.model]
            if [list(x) for x in tp] != to:
                raise Fail(f'round {n}: function {fn} args {(a, b, c, d)}: the timers differ: original {to}, port {tp}')
    except Fail as e:
        finish(False, f'FAIL: {e}')
    finish(True, f'ok: {rounds} rounds, calls {sorted(counts.items())}, every function compared on its answer, globals, '
                 f'fields, objectives, areas and timers')


def close(a, b):
    if math.isnan(a) and math.isnan(b):
        return True
    return a == b or abs(a - b) <= abs(a) * 2e-7 + 1e-9


def draw_world(rng, t):
    count = rng.choice([0, 1, 3, 5, 9, 10, rng.randrange(0, 11)])
    areas = rng.randrange(0, AREAS + 1)
    g = [bits(f32(rng.choice([0.05, 0.0, -1.0, 0.3, 0.001, float('nan'), 0.2, 0.25, 0.5]))),
         bits(f32(rng.choice([0.25, 0.1, 0.0, 0.05, 0.5]))),
         rng.choice([0, 1, 2]),
         bits(f32(rng.choice([0.0, 5.0, 20.0, 100.0, 119.5, 3000.0, float('nan'), 29.75, 29.5, 29.0, 119.75, 119.5, 29.25]))),
         rng.choice([0, 0, 1, 1000, 5000, 0xfffffff0]),
         bits(f32(rng.choice([0.0, 12.5, 700.0]))),
         bits(f32(rng.choice([0.0, 30.0, 90.0, 118.0]))),
         0 if rng.random() < 0.7 else 1,
         rng.choice([0, 1, 2, 5, 100, 0x7fffffff, -3 & 0xffffffff]),
         rng.randrange(0, 3), rng.randrange(0, 3),
         0,
         rng.choice([0, 1, 2, 3, 4, 5, 0x7fffffff]),
         rng.choice([0, 1]),
         rng.choice([0, 900000, 872552, -5 & 0xffffffff]),
         rng.choice([0, 872480, 100, 3]),
         rng.choice([5, 5, 3, 1, 7, -2 & 0xffffffff])]
    if g[7] and g[4] == 0:
        g[3] = bits(f32(rng.choice([0.0, 5.0, 9.0])))  # MPlayer, no start: Fatal past 10 seconds
    f = [count, areas, rng.randrange(0, 256), rng.choice([0, 0, 1, 60, 150, 150, 300, 1800, 61, 151, -5 & 0xffffffff]),
         rng.choice([0, 1]), rng.choice([0, 1]), rng.choice([0, 1]), rng.choice([0, 7]),
         rng.choice([0, 3, 10, 100]), rng.choice([0, 3, 50, 0x7fffffff])]
    objs = []
    for i in range(OBJECTIVES):
        name = bytes(rng.randrange(0x20, 0x7f) for _ in range(0x50))
        w = list(struct.unpack('<20I', name))
        w += [rng.choice([0, 1, 2, 3, 4]), bits(f32(draw_float(rng))), draw_status(rng),
              bits(f32(draw_float(rng))), bits(f32(draw_float(rng))), bits(f32(draw_float(rng))),
              rng.choice([0, 100, 2500, -7 & 0xffffffff, rng.getrandbits(32)]), rng.getrandbits(32)]
        objs += w
    ar = []
    small = [0.0, 1.0, -1.0, 0.5, 2.0, float('nan'), float('inf')]
    for i in range(AREAS):
        ar += [bits(f32(rng.choice(small))), bits(f32(rng.choice(small))), bits(f32(rng.choice(small))),
               rng.choice([0, 0, 1, 1, 2, 0xff])]
    return g + f + objs + ar


if __name__ == '__main__':
    main()
