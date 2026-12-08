"""Turrets, part 2 (docs/turrets.md, MC1-185): the turret's weapon against the original x86: fireWeapon, handleWeaponFire,
calcAttackChance (through fireWeapon's roll), lineOfFire, the fire chunk lists and updateWeaponFireChunks.

    .venv/bin/python tests/differential/test_turretfire.py [worlds [steps]]

test_gvfire.py's world (the real map, real pilots, vehicles as targets, the master parts list, the visibility
bits, the sight lists, the network's roster). Each round a bare turret (the original's 0x168 bytes with the
type's weapon and pilot skill; the port's Turret with a TurretType) is put where a vehicle stands and given a weapon
drawn from the master list, its recycle, fire time and chunk counts, and one call is made on both: fireWeapon at a
vehicle (its class, position, velocity and anti-missile systems drawn; as a server, a client or offline), the fired
chunks replayed (grabWeaponFireChunks, then updateWeaponFireChunks of the list they were fired into or of the other
list through addWeaponFireChunks), handleWeaponFire as another machine's shot (a hit, with its missiles and the
anti-missile count, or a miss at a point), or one of the small functions (isWeaponReady, isWeaponMissile,
isWeaponStreak, lineOfFire, recordWeaponFireTime, startWeaponRecycle, clearWeaponFireChunks). createObject is stood in
for on both sides as test_gvfire.py does. Compared after each call: the answer, the types createObject was asked for,
the object made, the weapon list, the turret's bytes from +0x108, the vehicles, pilots, cells, the network's chunks,
the Fatal reports and the random seed. Every branch of the 14 functions (taken from the original's code by capstone)
must have run in the original.

Not asked (the original's crashes, the port's FIX (A)s: tests/test_turrets_bounds.cpp): a weapon outside the master
list, a target with no pilot, a side that is neither 1 nor -1, a chunk list past its eight words, a null point.
"""
import ctypes
import math
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import capstone  # noqa: E402
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP, UC_X86_REG_ESP # noqa: E402
import random  # noqa: E402

import netchunks  # noqa: E402
import test_gvfire as gf  # noqa: E402
import test_gvhits  # noqa: E402
from original import finish  # noqa: E402
from terrain import GAME_MAP, Fail, bits, f32  # noqa: E402
from test_effects import I32, P, U64  # noqa: E402
from test_elementals import u32  # noqa: E402
from test_elemfire import ANTI_STATS, CLAN_ANTI  # noqa: E402
from test_refit import TMAP_GLOBAL  # noqa: E402
from test_elemshoot import WATCHER_SET  # noqa: E402
from fastfiles import s32  # noqa: E402
from test_gvfire import FILE_NEW, FILE_CTOR, FILE_WRITE_STRING, FILE_DTOR, FILE_DELETE  # noqa: E402

VTABLE, TURRET_CLASS = 0x0077ffe8, 0x1e
MAX_VISUAL_RADIUS = 0x008093fc
READY, MISSILE, STREAK, LINE, RECORD, RECYCLE, CLEAR, ADD1, ADDN, GRAB, UPDATE, FIRE, HANDLE = (
    0x0069e680, 0x0069e6b0, 0x0069e6e0, 0x0069e850, 0x0069e990, 0x0069e9a0, 0x0069e9d0, 0x0069e9f0, 0x0069ea50, 0x0069eb20,
    0x0069eb50, 0x0069ee80, 0x0069ff30)
CHANCE = 0x0069e700
ROSTER = 0x007a9e2c
WEAPON_RANGE, FIRE_MODIFIERS = 0x00791888, 0x00790cb8
EXTENTS = ((READY, 0x69e6b0), (MISSILE, 0x69e6e0), (STREAK, 0x69e700), (CHANCE, LINE), (LINE, RECORD), (RECORD, RECYCLE),
           (RECYCLE, CLEAR), (CLEAR, ADD1), (ADD1, ADDN), (ADDN, GRAB), (GRAB, UPDATE), (UPDATE, 0x69edc0),
           (FIRE, HANDLE), (HANDLE, 0x6a0990))
# Blocks the original's tests cannot reach, each with its reason.
NOT_REACHED = {
    0x69e8ad: 'a side that is neither 1 nor -1: the original takes the tile column as the map\'s address (FIX (A))',
    0x69ea08: 'a list at 0x80 chunks: its words lie past the object (FIX (A))', 0x69ea74: 'the same, addWeaponFireChunks',
    0x69ebd5: 'a chunk whose mover is not on the roster: the original goes on with a null target and stops',
    0x69ec27: 'a terrain or special target needs objectList, which this harness does not build',
    0x69ec3c: 'the same', 0x69ec57: 'the same', 0x69ec8e: 'the same', 0x69eca3: 'the same', 0x69ecbe: 'the same',
    0x69ed6a: 'a chunk target type past 3: the type is two bits',
    0x69f0b8: 'no weapon FX made: Fatal, then the original uses the null', 0x69f634: 'the same', 0x69f842: 'the same',
    0x69fb76: 'the same', 0x69ffcd: 'the same', 0x6a0265: 'the same', 0x6a055c: 'the same', 0x6a0736: 'the same',
    0x69f1f2: 'a target of class 0x1d, which this harness does not make', 0x69f516: 'the same',
    0x69fa56: 'the chunk just built is compared with its own word unpacked: 300 worlds never differ (an assert, not a branch)',
    0x69fc85: 'the same',
}

U32P = ctypes.POINTER(ctypes.c_uint32)
TYPES, OTHERS = gf.TYPES, gf.OTHERS


def blocks_of(o):
    """Each function's branch targets and the instruction after each branch, from the original's code."""
    cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    cs.detail = True
    found = {}
    for start, end in EXTENTS:
        code = bytes(o.read(start, end - start))
        for ins in cs.disasm(code, start):
            if ins.mnemonic.startswith('j') and ins.operands and ins.operands[0].type == capstone.x86.X86_OP_IMM:
                target = ins.operands[0].imm
                if start <= target < end:
                    found[target] = f'{start:#x} target of {ins.address:#x}'
                if ins.mnemonic != 'jmp' and ins.address + ins.size < end:
                    found[ins.address + ins.size] = f'{start:#x} after {ins.address:#x}'
    return found


class TurretFire(gf.GVFire):
    def __init__(self):
        super().__init__()
        p, o = self.probe, self.o
        sigs = {'probe_tf_make': ([I32, I32], P), 'probe_tf_visual': ([ctypes.c_float], None),
                'probe_tf_fire': ([P, P, I32], None), 'probe_tf_handle': ([P, P, I32, ctypes.POINTER(U64)], I32),
                'probe_tf_call': ([P, I32, P, ctypes.POINTER(U64), U32P], I32),
                'probe_tu_get': ([P, ctypes.c_char_p, ctypes.POINTER(U64)], None),
                'probe_tu_set': ([P, ctypes.c_char_p], None), 'probe_tf_chance': ([P, P, ctypes.POINTER(I32)], ctypes.c_float),
                'probe_tf_begin': ([], None), 'probe_tf_missiles': ([I32, I32], None),
                'probe_tf_world': ([ctypes.POINTER(ctypes.c_float), ctypes.POINTER(ctypes.c_float)], None)}
        for name, (args, res) in sigs.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        self.reached_t = {}
        self.cover = blocks_of(o)
        self.trail = None

        def reach(uc, address, size, user):
            self.reached_t[address] = self.reached_t.get(address, 0) + 1
        for a in self.cover:
            o.uc.hook_add(UC_HOOK_CODE, reach, None, begin=a, end=a)
        self.visual = 0.0
        self.roll = None

        def roll(uc, address, size, user):
            from unicorn.x86_const import UC_X86_REG_ECX, UC_X86_REG_EAX
            self.roll = (uc.reg_read(UC_X86_REG_ECX), uc.reg_read(UC_X86_REG_EAX))
        o.uc.hook_add(UC_HOOK_CODE, roll, None, begin=0x69efce, end=0x69efce)

    def compare_fatals(self, what):
        text = ctypes.create_string_buffer(512)
        n = self.probe.probe_ar_fatals(text)
        orig, self.orig_fatals = self.orig_fatals, []
        if len(orig) != n:
            raise Fail(f'{what}: Fatal: original {len(orig)} times, port {n} ({text.value!r})')
        self.fatals += len(orig)

    def world_made(self, rng, w):
        super().world_made(rng, w)
        ranges = [f32(rng.uniform(0, 300)) for _ in range(3)]
        ranges[1] = f32(ranges[0] + rng.uniform(0, 400))
        mods = [f32(rng.uniform(-100, 100)) for _ in range(30)]
        self.o.write(WEAPON_RANGE, struct.pack('<3f', *ranges))
        self.o.write(FIRE_MODIFIERS, struct.pack('<30f', *mods))
        self.probe.probe_tf_world((ctypes.c_float * 3)(*ranges), (ctypes.c_float * 30)(*mods))
        self.saved_visual = self.o.r32(MAX_VISUAL_RADIUS)

    def world_ending(self, rng, w):
        self.o.u32(MAX_VISUAL_RADIUS, self.saved_visual)
        self.probe.probe_tf_visual(0.0)
        super().world_ending(rng, w)

    def make_turret(self, rng, master_id, skill, at, side):
        """The two turrets, paired. The original's bytes: vtable, class, part id, type, position, side, the weapon's
        timers and chunk counts."""
        o, p = self.o, self.probe
        addr, typ = o.alloc(0x168), o.alloc(0x80)
        o.write(addr, bytes(0x168))
        o.write(typ, bytes(0x80))
        o.u32(typ + 0x64, master_id & 0xffffffff)
        o.u32(typ + 0x68, skill & 0xffffffff)
        port = p.probe_tf_make(master_id, skill)
        clock = struct.unpack('<f', o.read(test_gvhits.SCENARIO_TIME, 4))[0]
        img = bytearray(0x168)
        struct.pack_into('<IiiIf', img, 0, VTABLE, TURRET_CLASS, 0, 0, 0)
        struct.pack_into('<i', img, 0xc, netchunks.terrain_part(addr))
        struct.pack_into('<I', img, 0x14, typ)
        struct.pack_into('<3f', img, 0x18, *at)
        struct.pack_into('<i', img, 0x34, side)
        struct.pack_into('<i', img, 0xe4, rng.choice((0, 1, 1, 1)))
        struct.pack_into('<i', img, 0xf0, rng.choice((0, 1, 1, 1)))
        struct.pack_into('<f', img, 0x108, f32(clock + rng.choice((-5.0, -1.0, 0.0, 0.5, 4.0))))
        struct.pack_into('<f', img, 0x110, f32(rng.choice((0.0, clock, clock - 3.0))))
        struct.pack_into('<ii', img, 0x120, rng.choice((0, 0, 0, 1, 3)), rng.choice((0, 0, 1, 4)))
        for k in range(16):
            if rng.random() < 0.5:
                struct.pack_into('<I', img, 0x128 + 4 * k, rng.getrandbits(32))
        o.write(addr, bytes(img))
        p.probe_tu_set(port, bytes(img))
        self.o2p[addr], self.p2o[port] = port, addr
        return addr, port

    def compare_turret(self, addr, port, what):
        img, ptrs = ctypes.create_string_buffer(0x168), (U64 * 12)()
        self.probe.probe_tu_get(port, img, ptrs)
        orig = bytes(self.o.read(addr, 0x168))
        for off in [0x34] + list(range(0x108, 0x168, 4)):
            a, c = orig[off:off + 4], img.raw[off:off + 4]
            if off in (0x108, 0x110):
                if abs(struct.unpack('<f', a)[0] - struct.unpack('<f', c)[0]) > 1e-3:
                    raise Fail(f'{what}: turret +{off:#x}: original {a.hex()}, port {c.hex()}')
            elif a != c:
                raise Fail(f'{what}: turret +{off:#x}: original {a.hex()}, port {c.hex()}')

    def turret_step(self, rng, w):
        prep = self.prepare(rng, w)
        if prep is None:
            self.counts['idle: no vehicle'] = self.counts.get('idle: no vehicle', 0) + 1
            return
        m, _pilot = prep
        o, p = self.o, self.probe
        if not self.weapons:
            return
        what = f'{w} round {sum(self.rounds.values())}: turret near {m:#x}'
        self.environment(rng)
        clock = struct.unpack('<f', o.read(test_gvhits.SCENARIO_TIME, 4))[0]
        parts = o.r32(gf.MASTER_LIST)
        master_id = rng.choice(self.weapons)
        master = parts + 0x84 * master_id
        fxn = o.read(master + 0x7c, 1)[0]
        form = s32(o.r32(master + 8))
        damage = struct.unpack('<f', o.read(master + 0x58, 4))[0]
        nmiss = s32(o.r32(master + 0x60))
        flags = o.read(master + 0x78, 1)[0]
        if not 0 <= damage * max(nmiss, 1) <= 255:
            self.counts['idle: damage past 255'] = self.counts.get('idle: damage past 255', 0) + 1
            return
        if form == 9 and nmiss > 15:
            self.counts['idle: more than 15 missiles'] = self.counts.get('idle: more than 15 missiles', 0) + 1
            return
        if fxn == 6 or fxn >= 32:
            self.counts['idle: no FX number'] = self.counts.get('idle: no FX number', 0) + 1
            return
        skill = rng.choice((rng.randrange(-5, 20), rng.randrange(60, 127), 100, 127))
        side = rng.choice((1, -1))
        at = struct.unpack('<3f', o.read(m + 0x18, 12))
        turret, tport = self.make_turret(rng, master_id, skill, at, side)
        saved_missiles = nmiss
        if form == 9 and rng.random() < 0.3:
            nmiss = rng.choice((0, 1, 2, 3))
            o.u32(master + 0x60, nmiss)
            p.probe_tf_missiles(master_id, nmiss)
        try:
            self.turret_round(rng, what, turret, tport, master, master_id, form, flags, damage, clock)
        finally:
            o.u32(master + 0x60, saved_missiles)
            p.probe_tf_missiles(master_id, saved_missiles)
            self.o2p.pop(turret, None)
            self.p2o.pop(tport, None)

    def turret_round(self, rng, what, t, tp, master, master_id, form, flags, damage, clock):
        o, p = self.o, self.probe
        visual = f32(rng.choice((0.0, 50.0, 300.0, 3000.0, 100000.0)))
        o.write(MAX_VISUAL_RADIUS, struct.pack('<f', visual))
        p.probe_tf_visual(visual)
        stats = [rng.choice((0, 1, 2, 3)), rng.randrange(1, 3), rng.choice((0, 1, 2)), rng.randrange(1, 3)]
        clan = rng.choice([master_id, 255, 0])
        o.write(ANTI_STATS, struct.pack('<4i', *stats))
        o.u32(CLAN_ANTI, clan)
        p.probe_em_anti((I32 * 4)(*stats), clan, clock)
        sight, reveal = rng.choice((0.0, 100.0, 500.0, 5000.0)), rng.choice((0.0, 30.0, 300.0))
        o.write(self.scenario_block + 0x278, struct.pack('<2f', sight, reveal))
        p.probe_ef_world(sight, reveal)
        target, cls_before, _, _aim = self.draw_target(rng, t, master, -1)
        if target and rng.random() < 0.3:
            self.mover_set(target, [(0x94, bytes(12))])
        members = list(self.mine)
        clan_list, inner_list = rng.sample(members, rng.randrange(0, 4)), rng.sample(members, rng.randrange(0, 4))
        for lst, at in ((clan_list, self.nodes['clan']), (inner_list, self.nodes['inner'])):
            for k, mm in enumerate(lst):
                o.u32(mm + 0x10, lst[k + 1] if k + 1 < len(lst) else 0)
            o.u32(at + 0xc, lst[0] if lst else 0)
            o.u32(at + 0x10, lst[-1] if lst else 0)
        p.probe_gf_lists(len(clan_list), (P * 4)(*[self.ports[x] for x in clan_list]), len(inner_list),
                         (P * 4)(*[self.ports[x] for x in inner_list]))
        seed = rng.randrange(1 << 32)
        o.u32(test_gvhits.RAND_SEED, seed)
        p.probe_mr_seed(1, seed)
        kind = rng.choice((0x12, 0x12, 0xe, 0x1a))
        mode = rng.choice(('fire', 'fire', 'fire', 'replay', 'replay', 'handle', 'small'))
        if mode in ('fire', 'replay') and not target:
            mode = 'handle'
        point = (0, 0, 0)
        pt = o.alloc(12)
        use_point = False
        handle_args = None
        small = None
        if mode == 'handle':
            streak = flags & 1
            hit = 1 if rng.random() < 0.7 or streak else 0
            if not target or (hit == 0 and rng.random() < 0.5):
                target, use_point = 0, True
            if use_point or rng.random() < 0.05:
                x, y, z = at_ = struct.unpack('<3f', o.read(t + 0x18, 12))
                d = rng.choice((rng.uniform(0, 30), rng.uniform(0, 400)))
                angle = rng.uniform(0, 6.283)
                point = (f32(x + d * math.cos(angle)), f32(y + d * math.sin(angle)), f32(z))
                use_point = True
            if not target and not use_point:
                use_point = True
            o.write(pt, struct.pack('<3f', *point))
            nm = rng.choice((0, 1, 4, 10, 20))
            nh = rng.choice((0, 1, 3, max(nm, 0)))
            nh = min(nh, max(0, int(255 / max(damage, 0.001))))
            nm = min(nm, max(0, int(255 / max(damage, 0.001))))
            na = rng.choice((0, 0, 1, 3))
            if na > 0 and (not target or not self.draw_ams(rng, target, True)):
                na = 0
            loc = rng.choice((-1, 0, 1, 2, 3, 4))
            if target and o.r32(target + 4) == 2:
                loc = rng.randrange(0, 5)
            angle = f32(rng.choice((0.0, 0.5, -1.0, 3.0, rng.uniform(-180, 180))))
            handle_args = (hit, angle, nm, nh, na, loc)
        elif mode == 'small':
            small = rng.choice((0, 1, 2, 3, 4, 5, 6, 7, 8))
            if small == 3 and not target:
                small = 0
        self.fire_on, self.kind_next, self.made, self.made_types = True, kind, 0, []
        p.probe_tf_begin()
        self.hlog = []
        self.fatals_logged()
        self.rounds[mode] = self.rounds.get(mode, 0) + 1
        net_force = None if rng.random() < 0.5 else True
        replay = rng.choice(('same', 'other'))
        which = rng.choice((0, 1))
        if small == 8 and s32(o.r32(t + 0x120 + 4 * which)) > 0:
            small = 0
        out = {}

        def replayable(words):
            for w in words:
                cb = o.alloc(0x40)
                o.write(cb, bytes(0x40))
                o.u32(cb + 0x24, w)
                o.call(0x663230, ecx=cb, stack_args=(t,))
                kind_, ident = o.read(cb, 1)[0], o.r32(cb + 4)
                if kind_ == 3:
                    continue
                if kind_ != 0 or ident >= 64 or o.r32(o.r32(ROSTER) + 0x64 + 4 * ident) != target:
                    return False
            return True

        def clear_both(which):
            a = s32(self.call(CLEAR, ecx=t, args=(which,)) & 0xffffffff)
            c = p.probe_tf_call(tp, 6, None, (U64 * 1)(which), None)
            self.check(f'{what}: clearWeaponFireChunks({which})', a, c)

        def grab_both(which):
            buf = o.alloc(0x40)
            o.write(buf, bytes(0x40))
            a = s32(self.call(GRAB, ecx=t, args=(which, buf)) & 0xffffffff)
            cbuf = (ctypes.c_uint32 * 16)()
            c = p.probe_tf_call(tp, 7, None, (U64 * 1)(which), cbuf)
            self.check(f'{what}: grabWeaponFireChunks({which}) (trail {self.trail}, form {form}, kind {kind}, port chance {self.chance_text(tp, target)}, original roll and chance {self.roll}, inputs {self.inputs_text(t, target, master, master_id)}; all words: original {bytes(o.read(t + 0x120, 0x48)).hex()}, port {self.port_turret_hex(tp)})', (a, bytes(o.read(buf, 4 * max(a, 0))).hex() if a > 0 else ''),
                       (c, struct.pack(f'<{max(c, 0)}I', *cbuf[:max(c, 0)]).hex() if c > 0 else ''))
            return a, list(struct.unpack(f'<{max(a, 0)}I', bytes(o.read(buf, 4 * max(a, 0))))) if a > 0 else []

        def update_both(which):
            cb = o.alloc(0x40); o.write(cb, bytes(0x40)); o.write(cb + 0x20, b'\xff'); o.u32(cb + 0x24, o.r32(t + 0x128 + 0x20 * which))
            o.call(0x663230, ecx=cb, stack_args=(t,))
            self.cdbg = (hex(o.r32(cb + 0x24)), o.read(cb, 0x28).hex())
            a = s32(self.call(UPDATE, ecx=t, args=(which,)) & 0xffffffff)
            c = p.probe_tf_call(tp, 9, None, (U64 * 2)(which, kind), None)
            bb = (U64 * 8)(); pn2 = p.probe_gf_types(bb, 8)
            self.dbg = self.dbg + (self.cdbg, which, len(self.made_types), pn2, s32(o.r32(t + 0x120)), self.port_turret_hex(tp)[:16])
            self.check(f'{what}: updateWeaponFireChunks({which})', a, c)

        def both():
            if mode in ('fire', 'replay'):
                before = dict(self.reached_t)
                again = 2 if rng.random() < 0.25 else 1
                for _ in range(again):
                    self.call(FIRE, ecx=t, args=(target,))
                self.trail = sorted(hex(a) for a in self.reached_t if self.reached_t[a] != before.get(a, 0))
                n1 = len(self.made_types)
                for _ in range(again):
                    p.probe_tf_fire(tp, self.ports[target], kind)
                bb = (U64 * 8)(); pn1 = p.probe_gf_types(bb, 8)
                self.dbg = (n1, pn1, s32(o.r32(t + 0x120)), s32(o.r32(t + 0x124)))
                if mode == 'replay':
                    count = s32(o.r32(t + 0x120))
                    if count > 0:
                        n, words = grab_both(0)
                        self.dbg = (replay, n, [hex(x) for x in words], self.dbg)
                        if not replayable(words):
                            clear_both(0)
                            return 0, 0
                        if replay == 'other':
                            clear_both(1)
                            buf = words[:8]
                            a = s32(self.call(ADDN, ecx=t, args=(1, len(buf)) if False else (1, self.words_at(buf), len(buf))) & 0xffffffff)
                            c = p.probe_tf_call(tp, 8, None, (U64 * 10)(1, len(buf), *buf, *([0] * (8 - len(buf)))), None)
                            self.check(f'{what}: addWeaponFireChunks', a, c)
                            update_both(1)
                        else:
                            update_both(0)
                return 0, 0
            if mode == 'handle':
                hit, angle, nm, nh, na, loc = handle_args
                ans = s32(self.call(HANDLE, ecx=t, args=(0, target, pt if use_point else 0, hit, bits(angle), u32(nm), u32(nh),
                                                         u32(na), u32(loc))) & 0xffffffff)
                words = (U64 * 10)(*[bits(x) for x in point], int(use_point), hit, bits(angle), u32(nm), u32(nh), u32(na), u32(loc))
                c = p.probe_tf_handle(tp, self.ports[target] if target else None, kind, words)
                return ans, c
            args = {3: (target,), 6: (which,), 7: (which, self.words_at([])), 8: (which,)}.get(small, ())
            a = s32(self.call((READY, MISSILE, STREAK, LINE, RECORD, RECYCLE, CLEAR, GRAB, UPDATE)[small], ecx=t, args=args) & 0xffffffff)
            return a, None

        def run():
            if mode == 'small':
                ans, _ = both()
                c = p.probe_tf_call(tp, 9 if small == 8 else small, self.ports[target] if target else None, (U64 * 2)(which, kind), (ctypes.c_uint32 * 16)())
                return ans, c
            if mode == 'handle':
                return self.with_net(rng, both, net_force)
            return self.with_roster(rng, both, [target])
        if target and mode != 'handle':
            rc_buf = o.alloc(4)
            o.call(CHANCE, ecx=t, stack_args=(target, rc_buf))
            orig_chance = o.st0()
            rc = I32()
            port_chance = p.probe_tf_chance(tp, self.ports[target], ctypes.byref(rc))
            near = abs(float(orig_chance) - port_chance) <= 1e-4 * max(1.0, abs(port_chance))
            self.check(f'{what}: calcAttackChance (inputs {self.inputs_text(t, target, master, master_id)})',
                       (near, s32(o.r32(rc_buf))), (True, rc.value))
            self.counts['chance'] = self.counts.get('chance', 0) + 1
        try:
            ans, c = run()
        except UcError as e:
            raise Fail(f'{what}: the original stopped ({e}) at {o.uc.reg_read(UC_X86_REG_EIP):#x}; target {target:#x}, mode {mode} {small}, dbg {self.dbg_text()}, trail {self.trail[-3:]}, stack {o.read(o.uc.reg_read(UC_X86_REG_ESP), 32).hex()}')
        finally:
            self.fire_on = False
            self.fatals_ended()
        if mode == 'handle' or (mode == 'small' and small not in (4, 5)):
            self.check(f'{what}: the answer ({mode} {small} weapon {master_id} form {form}, handle args {handle_args}, '
                       f'target {target:#x}, net {self.network})', ans, c)
        buf = (U64 * 64)()
        n = p.probe_gf_types(buf, 64)
        self.check(f'{what}: the types createObject was asked for ({mode} {small} weapon {master_id} form {form}, handle args {handle_args}, kind {kind:#x}, target {target:#x}, dbg {self.dbg_text()})', self.made_types, list(buf[:n]))
        ports = ctypes.c_void_p()
        listed = p.probe_gf_listed(ctypes.byref(ports))
        orig_listed, first = self.made_list()
        self.check(f'{what}: the weapon list', (orig_listed, first if orig_listed == 1 else 0), (listed, self.made if listed == 1 else 0))
        made = p.probe_gf_made()
        self.check(f'{what}: an object made', bool(self.made), bool(made))
        if self.made:
            self.compare_fx_gv(f'{what} ({mode}, form {form}, a {gf.fx_names[kind]}, target {target:#x})', kind, made)
            key = f'{mode} form {form}, a {gf.fx_names[kind]}'
            self.counts[key] = self.counts.get(key, 0) + 1
        self.check(f'{what}: the chunks sent', *self.sent) if self.sent != ((0, []), (0, [])) else None
        self.compare_turret(t, tp, what)
        if self.made and kind == 0xe:
            self.call(WATCHER_SET, ecx=self.made + 0x94, args=(0,))
            self.call(WATCHER_SET, ecx=self.made + 0x9c, args=(0,))
        p.probe_gf_clear()
        o.u32(self.nodes['weapons'] + 0xc, 0)
        o.u32(self.nodes['weapons'] + 0x10, 0)
        for mm in set(clan_list + inner_list):
            o.u32(mm + 0x10, 0)
            p.probe_gf_unlink(self.ports[mm])
        for name in ('clan', 'inner'):
            o.u32(self.nodes[name] + 0xc, 0)
            o.u32(self.nodes[name] + 0x10, 0)
        if target:
            self.mover_set(target, [(4, struct.pack('<i', cls_before))])
        self.check(f'{what}: the random seed', o.r32(test_gvhits.RAND_SEED), p.probe_mr_seed(0, 0))
        self.compare_everything(what)

    def dbg_text(self):
        return getattr(self, 'dbg', None)

    def inputs_text(self, t, target, master, master_id):
        o = self.o
        f = lambda a: struct.unpack('<3f', o.read(a, 12))
        return (s32(o.r32(o.r32(t + 0x14) + 0x68)), master_id, struct.unpack('<4f', o.read(master + 0x68, 16)), f(t + 0x18),
                f(target + 0x18) if target else None, f(target + 0x94) if target else None)

    def chance_text(self, tp, target):
        rc = I32()
        return (self.probe.probe_tf_chance(tp, self.ports[target], ctypes.byref(rc)), rc.value) if target else None

    def port_turret_hex(self, port):
        img, ptrs = ctypes.create_string_buffer(0x168), (U64 * 12)()
        self.probe.probe_tu_get(port, img, ptrs)
        return img.raw[0x120:0x168].hex()

    def words_at(self, words):
        buf = self.o.alloc(0x40)
        self.o.write(buf, bytes(0x40))
        for k, v in enumerate(words[:8]):
            self.o.u32(buf + 4 * k, v)
        return buf

    def step(self, rng, what):
        self.turret_step(rng, what)


def main():
    worlds = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    steps = int(sys.argv[2]) if len(sys.argv) > 2 else 50
    rng = random.Random(12207)
    t = TurretFire()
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
        t.load_components()
        for _ in range(worlds):
            t.world(rng, steps)
        t.drop_move_map()
        t.free_components()
        for a in (FILE_NEW, FILE_CTOR, FILE_WRITE_STRING, FILE_DTOR, FILE_DELETE):
            t.o.stubs.pop(a, None)
        t.o.u32(TMAP_GLOBAL, 0)
        t.unload(name)
        t.probe.probe_mo_unhook()
        t.probe.probe_tm_unhook()
        t.probe.probe_gn_unhook()
        t.probe.probe_gh_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    missed = sorted(f'{a:#x} {n}' for a, n in t.cover.items() if a not in t.reached_t and a not in NOT_REACHED)
    counts = ', '.join(f'{k}: {v}' for k, v in sorted(t.counts.items(), key=str))
    rounds = ', '.join(f'{k} {v}' for k, v in sorted(t.rounds.items(), key=str))
    finish(not missed, f'{"ok" if not missed else "NOT REACHED " + str(missed)}: {worlds} worlds of {steps} rounds ({rounds}; {counts}): as the original')


if __name__ == '__main__':
    main()
