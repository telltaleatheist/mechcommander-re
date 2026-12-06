"""The shared weapon-fire rules (MC1-162, docs/movers.md "Weapons"), against the original x86: Mover::weaponInRange,
isWeaponReady, reduceAmmo, deductWeaponShot, reduceAntiMissileAmmo, fireAntiMissileSystem, MechWarrior::
updateAttackerStatus and MoverGroup::handleMateFiredWeapon (Mover::calcAttackChance is test_elementals.py's and
test_gvhits.py's, real on both sides). On test_elemmove.py's world (the real map and Terrain, the sides, real pilots,
the elementals made from type 653 "Hicks" with a profile).

    .venv/bin/python tests/differential/test_elemfire.py [rounds]

Each round draws one elemental's state (its inventory's items, ammo totals and pilot), the clock, the anti-missile
systems' figures and the random seed, then calls one function on both sides and compares the answer, the whole
elemental, its pilot, the Fatal reports and the seed. A weapon index outside the inventory is not drawn (the original
reads the block's neighbors); an anti-missile item has an ammo type the totals hold.
"""
import ctypes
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
from original import finish  # noqa: E402
from terrain import Fail, bits, f32  # noqa: E402
from test_effects import I32, U64  # noqa: E402
from test_elemmove import ElemMove  # noqa: E402
from test_elementals import PACKET_KIND, u32  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402
from fastfiles import s32  # noqa: E402

IN_RANGE, IS_READY, REDUCE_AMMO, DEDUCT_SHOT = 0x0068b390, 0x0068c1e0, 0x0068c3f0, 0x0068c4f0
REDUCE_ANTI, FIRE_ANTI, UPDATE_ATTACKER, MATE_FIRED = 0x00687290, 0x006872e0, 0x006a3060, 0x00668c00
SCENARIO_TIME, CLAN_ANTI, ANTI_STATS = 0x007f09c4, 0x0078ebc0, 0x007918cc
ATTACKERS, ATTACKER_COUNT = 0x128, 0x2b8
NAMES = {37: 'weaponInRange', 38: 'isWeaponReady', 39: 'reduceAmmo', 40: 'deductWeaponShot',
         41: 'reduceAntiMissileAmmo', 42: 'fireAntiMissileSystem', 43: 'updateAttackerStatus',
         44: 'handleMateFiredWeapon'}


class ElemFire(ElemMove):
    def __init__(self, rng):
        super().__init__(rng)
        p = self.probe
        p.probe_em_anti.argtypes, p.probe_em_anti.restype = [ctypes.POINTER(ctypes.c_int32), I32, ctypes.c_float], None
        p.probe_em_group.argtypes, p.probe_em_group.restype = [I32, ctypes.POINTER(ctypes.c_void_p)], None
        p.probe_em_mate_fired.argtypes, p.probe_em_mate_fired.restype = [ctypes.c_uint32], None

    def items(self, a):
        o = self.o
        inv, (other, weapons, ammos) = o.r32(a + 0x114), self.item_counts(a)
        return [(i, bytes(o.read(inv + 0x1c * i, 0x1c))) for i in range(other + weapons + ammos)], other, weapons

    def set_item(self, a, i, change):
        """Item i's 0x18 bytes changed by `change` (a bytearray edit), on both sides."""
        o = self.o
        buf = ctypes.create_string_buffer(0x1c)
        self.probe.probe_el_item(self.o2p[a], i, buf)
        item = bytearray(buf.raw[:0x18])
        change(item)
        o.write(o.r32(a + 0x114) + 0x1c * i, bytes(item))
        self.probe.probe_el_set_item(self.o2p[a], i, bytes(item))

    def both(self, a, fn, address, args, words, what, ecx=None):
        """fn on both sides: (the original's answer, the port's, the port's out words)."""
        out = (U64 * 8)()
        ans = self.call(address, ecx=a if ecx is None else ecx, args=args)
        c = self.probe.probe_el_call(self.o2p[a], fn, (U64 * 12)(*words), out)
        return s32(ans & 0xffffffff), c, list(out)

    def round(self, rng, r):
        o, p = self.o, self.probe
        a = rng.choice(self.walkers)
        what = f'round {r}: elemental {a:#x}'
        self.draw(rng, a)
        self.random_fields(rng, a)
        items, other, weapons = self.items(a)
        counts = self.counts
        if not items:
            counts['idle: no items'] = counts.get('idle: no items', 0) + 1
            return
        clock = f32(rng.choice((0.0, 10.0, 200.0, rng.uniform(0, 400))))
        o.write(SCENARIO_TIME, struct.pack('<f', clock))
        stats = [rng.choice((0, 1, 2, 3)), rng.randrange(1, 8), rng.choice((0, 1, 2)), rng.randrange(1, 8)]
        clan = rng.choice([it[1][0] for it in items] + [255, 0])
        o.write(ANTI_STATS, struct.pack('<4i', *stats))
        o.u32(CLAN_ANTI, clan)
        p.probe_em_anti((I32 * 4)(*stats), clan, clock)
        fn = rng.choice(list(NAMES))
        counts[NAMES[fn]] = counts.get(NAMES[fn], 0) + 1
        index = rng.randrange(len(items))
        widx = other + rng.randrange(weapons) if weapons else index
        if fn == 37:
            ranges = list(struct.unpack('<4f', bytes(o.read(o.r32(fx.MASTER_LIST) + 0x84 * items[widx][1][0] + 0x68, 16)))) \
                if hasattr(fx, 'MASTER_LIST') else [0.0] * 4
            dist = rng.choice([0.0, -1.0, 1e9, float('nan'), float('inf')] + ranges +
                              [f32(v + d) for v in ranges for d in (-0.5, 0.5)] + [f32(rng.uniform(0, 400))])
            ans, c, _ = self.both(a, fn, IN_RANGE, (widx, bits(dist)), [widx, bits(dist)], what)
            self.check(f'{what}: weaponInRange({widx}, {dist})', ans, c)
        elif fn == 38:
            def change(item):
                struct.pack_into('<i', item, 4, rng.choice((0, 0, 1)))
                struct.pack_into('<f', item, 0x10, rng.choice((clock, clock + 1.0, clock - 1.0, 0.0, float('nan'),
                                                               f32(rng.uniform(0, 400)))))
            self.set_item(a, widx, change)
            ans, c, _ = self.both(a, fn, IS_READY, (widx,), [widx], what)
            self.check(f'{what}: isWeaponReady({widx})', ans, c)
        elif fn == 39:
            masters = [it[1][0] for it in items[other + weapons:]] or [0]
            master = rng.choice(masters + [rng.randrange(256)])
            amount = rng.choice((0, 1, 2, 5, 30, 200, -4, rng.randrange(0, 60)))
            ans, c, _ = self.both(a, fn, REDUCE_AMMO, (master, u32(amount)), [master, u32(amount)], what)
            self.check(f'{what}: reduceAmmo({master}, {amount})', ans, c)
        elif fn == 40:
            shots = rng.choice((0, 1, 2, 5, 30, -3))
            _, _, _ = self.both(a, fn, DEDUCT_SHOT, (widx, u32(shots)), [widx, u32(shots)], what)
        elif fn in (41, 42):
            types = s32(o.r32(a + 0x120) << 24) >> 24
            usable = [i for i, it in items if 0 <= struct.unpack_from('<h', it, 0xe)[0] < types]
            if fn == 42 and not usable:
                counts['idle: no item with an ammo type'] = counts.get('idle: no item with an ammo type', 0) + 1
                return
            pool = usable if fn == 42 else [i for i, _ in items]
            n = rng.randrange(0, 5) if fn == 42 else rng.randrange(1, 5)
            picks = [rng.choice(pool) for _ in range(4)]
            self.write_fields(a, [(0x150, bytes([n] + picks[:4]))])
            if fn == 41:
                shots = rng.choice((0, 1, 2, 5, 30, -3))
                self.both(a, fn, REDUCE_ANTI, (u32(shots),), [u32(shots)], what)
            else:
                missiles = rng.choice((0, 1, 3, 8, 20, -2))
                shot = o.alloc(4)
                o.u32(shot, u32(-7))
                out = (U64 * 8)()
                ans = s32(self.call(FIRE_ANTI, ecx=a, args=(u32(missiles), shot)) & 0xffffffff)
                c = p.probe_el_call(self.o2p[a], fn, (U64 * 12)(u32(missiles)), out)
                self.check(f'{what}: fireAntiMissileSystem({missiles})', (ans, s32(o.r32(shot))), (c, s32(out[0])))
        elif fn == 43:
            pilot = self.pilot_of[a]
            count = rng.choice((0, 1, 5, 49, 50))
            data = bytearray(0x190)
            ids = [rng.randrange(1, 8) for _ in range(50)]
            if rng.random() < 0.5:
                ids = rng.sample(range(1, 60), 50)
            for i in range(50):
                struct.pack_into('<If', data, 8 * i, ids[i], f32(rng.uniform(0, 300)))
            self.pilot_write(pilot, ATTACKERS, bytes(data))
            self.pilot_write(pilot, ATTACKER_COUNT, struct.pack('<i', count))
            who = rng.choice(ids[:max(count, 1)] + [rng.randrange(1, 70)])
            when = f32(rng.uniform(0, 400))
            out = (U64 * 8)()
            self.call(UPDATE_ATTACKER, ecx=pilot, args=(who, bits(when)))
            p.probe_el_call(self.o2p[a], fn, (U64 * 12)(who, bits(when)), out)
        else:
            group = rng.sample(self.walkers, rng.randrange(0, min(len(self.walkers), 6) + 1))
            block = o.alloc(0x50)
            o.write(block, bytes(0x50))
            o.u32(block + 8, len(group))
            for i, g in enumerate(group):
                o.u32(block + 0xc + 4 * i, g)
            array = (ctypes.c_void_p * 12)(*[self.o2p[g] for g in group])
            p.probe_em_group(len(group), array)
            cause = rng.choice((0, 1, 5, rng.randrange(0, 70)))
            self.call(MATE_FIRED, ecx=block, args=(cause,))
            p.probe_em_mate_fired(cause)
        self.compare_state(a, f'{what}: {NAMES[fn]}')
        self.compare_pilots(what)
        self.compare_fatals(what)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 1500
    start = time.time()
    rng = random.Random(1162)
    t = ElemFire(rng)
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
        o.stubs.pop(0x0068bc40, None)  # (Mover::calcOptimalRange is ported: real on both sides)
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
