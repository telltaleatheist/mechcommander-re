"""A building's marines (MC1-91, docs/buildings.md "Marines"): Building::createBuildingMarines and
TreeBuilding::createBuildingMarines against the original x86. On test_elementals.py's world (test_buildings.py's
buildings, the sides, OBJECT2.PAK's types with the marines' ElementalType "Hicks", real pilots, the parts table and
MISSION.FST's profiles), with the real object map, the path manager and the overlay weights added on both sides.

    .venv/bin/python tests/differential/test_marines.py [rounds]

A dozen pilots of the test's stand as the mission's (the scenario's +0x214 count and +0x218 table on the original's
side, scenarioHooks.warriors on the port's). Each round draws a building or tree building, its type's NumMarines
(0, a few, 10, or -1), the mission's pilot count and table (some empty), each pilot's side (the home team's or
another) and vehicle (none, or an elemental with status 0, 1 or 2), the random seed and NextIdNumber; then calls the
building's createBuildingMarines on both sides and compares: NumMarines, the seed, NextIdNumber, the mech lists, each
marine made (its 0x8d8 bytes, inventory, control and orders, its actor with the colors the building's side gives, its
place on the object map) and its pilot (its vehicle, lobotomy, orders and move request), every pilot, the Fatal
reports, the sides, and the heaps every 20 rounds. Marines stay where they are made: later rounds' pilots find them
as their vehicles, and objectCache fills; the run ends at the round it runs out (the original's Fatal, "Too many
Objects in World", then the port's "Couldnt create Marine", FIX (A); that round's marines made before it compared,
and the heaps), or at its last.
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
from fastfiles import s32  # noqa: E402
from objtypes import GameEnded  # noqa: E402
from original import finish  # noqa: E402
from terrain import GAME_MAP, Fail, f32  # noqa: E402
from test_effects import I32, P, U64  # noqa: E402
from test_elementals import ELEMENTAL, PACKET_KIND, PILOT_VEHICLE, Elementals, u32  # noqa: E402
from test_gameobj import CLAN_LIST, IS_LIST, OBJECT_MAP  # noqa: E402
from test_move import (MPWU, OM_INIT, OM_NEW, PATH_MANAGER, PM_INIT, PM_NEW,  # noqa: E402
                       SIGNATURES as MOVE_SIGNATURES, WEIGHT_INDEX, WEIGHT_TABLE, WUPM)
from test_terrobjs import terrobj_world  # noqa: E402

SCENARIO, RAND_SEED, PROFILE_PATH, NUM_MARINES = 0x00809404, 0x007a7074, 0x007aae88, 0x007de524
CFLTCVT_INIT = 0x0075f92b  # the runtime's float conversions (updateObject's sprintf %f), set up by its startup
NEXT_ID = fx.NEXT_ID
PILOT_ALIGNMENT, PILOT_ALARM_FNS, NUM_ALARMS = 0x68, 0x38c, 0x11
PILOTS = 12
LATE = 250  # the round from which every building asks for 10 marines
SIGNATURES = {
    'probe_mr_scenario': ([I32, ctypes.POINTER(P), I32], None), 'probe_mr_unhook': ([], None),
    'probe_mr_make': ([P], None), 'probe_mr_num_marines': ([I32, I32], I32),
    'probe_mr_seed': ([I32, ctypes.c_uint32], ctypes.c_uint32), 'probe_mr_profile_path': ([ctypes.c_char_p], None),
    'probe_mr_list': ([I32, ctypes.POINTER(P), I32], I32),
    'probe_ar_fatal_report': ([I32, ctypes.c_char_p, I32], I32),
    'probe_art_set_next_id': ([ctypes.c_uint32], None), 'probe_art_next_id': ([], ctypes.c_uint32),
}


class Marines(Elementals):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in {**SIGNATURES, **{k: v for k, v in MOVE_SIGNATURES.items()
                                                    if k in ('probe_mv_world', 'probe_mv_objmap',
                                                             'probe_mv_manager')}}.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.marines = []
        self.mission = []

    # The world past test_elementals.py's.
    def marine_world(self, rng):
        o, p = self.o, self.probe
        self.call(CFLTCVT_INIT)
        # The overlay weights (bounceToAdjCell asks the map's), as test_mover_paths.py draws them.
        index = [rng.randrange(0, 0x2a3 - 9) for _ in range(75)]
        table = [rng.choice((0, 0, 0, rng.randrange(-5, 3000), 20000)) for _ in range(5 * 0x2a3)]
        o.write(WEIGHT_INDEX, struct.pack('<75i', *index))
        o.write(WEIGHT_TABLE, struct.pack(f'<{len(table)}i', *table))
        mpwu, wupm = (struct.unpack('<f', o.read(a, 4))[0] for a in (MPWU, WUPM))
        p.probe_mv_world(mpwu, wupm, (I32 * 75)(*index), (I32 * len(table))(*table))
        # The object map on the mission's map, and the path manager.
        gm = o.r32(GAME_MAP)
        self.height, self.width = s32(o.r32(gm + 4)), s32(o.r32(gm + 8))
        a = self.call(OM_NEW, args=(0x10,)) & 0xffffffff
        c = p.probe_mv_objmap(0, None, 0, 0) & 0xffffffff
        self.check('the object map\'s block', hex(a), hex(c))
        self.call(OM_INIT, ecx=a, args=(gm,))
        o.u32(OBJECT_MAP, a)
        a = self.call(PM_NEW, args=(0x2a3c,)) & 0xffffffff
        self.call(PM_INIT, ecx=a)
        self.check('the path manager\'s block', hex(a), hex(p.probe_mv_manager(0, None, 0, 0, 0.0, 0) & 0xffffffff))
        o.u32(PATH_MANAGER, a)
        # The scenario (only its pilots are read), the profiles' path; the marines real on both sides.
        self.scenario = o.alloc(0x300)
        o.write(self.scenario, bytes(0x300))
        o.u32(SCENARIO, self.scenario)
        self.table = o.alloc(4 * (PILOTS + 2))
        path = b'data\\missions\\profiles\\'
        o.write(PROFILE_PATH, path + b'\0')
        p.probe_mr_profile_path(path)
        for addr in tb.MARINES.values():
            o.stubs.pop(addr, None)
        p.probe_bd_unhook()
        o.u32(NUM_MARINES, 0)
        p.probe_mr_num_marines(1, 0)
        # The mission's pilots, and elementals for them to have been in.
        self.mission = [self.make_pilot(f'mission pilot {i}') for i in range(PILOTS)]
        self.wrecks = []
        for k in range(4):
            a = self.make(653 if 653 in self.idents[ELEMENTAL] else rng.choice(self.idents[ELEMENTAL]),
                          f'a vehicle {k}', rng)
            if a:
                self.give_profile(a, 'data\\missions\\profiles\\Pem00001.fit', f'a vehicle {k}')
                self.wrecks.append(a)
        if not self.wrecks:
            raise Fail('no elemental made for the pilots\' vehicles (test bug)')

    def inside(self, a, margin):
        """Whether the object stands margin tiles or more inside the map (bounceToAdjCell's cells on it)."""
        x, y = struct.unpack('<2f', self.o.read(a + 0x18, 8))
        h, cs = self.half(), self.mpv() / 3
        R, C = int((h - y) // cs), int((x + h) // cs)
        return margin <= R // 3 < self.height - margin and margin <= C // 3 < self.width - margin

    # A round.
    def draw_mission(self, rng, what):
        """The mission's pilot count and table, each pilot's side and vehicle; on both sides."""
        o, p = self.o, self.probe
        home = s32(o.r32(self.team + 8))
        for a in self.mission:
            side = rng.choice((home, home, 1, -1, 0, 2))
            self.pilot_write(a, PILOT_ALIGNMENT, struct.pack('<b', ((side + 0x80) & 0xff) - 0x80))
            if rng.random() < 0.4:  # alarm handlers (lobotomy clears them)
                self.pilot_write(a, PILOT_ALARM_FNS, struct.pack(f'<{NUM_ALARMS}i', *[
                    rng.choice((0, 0, rng.randrange(1, 40))) for _ in range(NUM_ALARMS)]))
            roll = rng.random()
            if roll < 0.3:
                self.pilot_write_pointer(a, PILOT_VEHICLE, 0, None)
            elif roll < 0.8:
                v = rng.choice(self.wrecks + [m for m in self.marines if m in self.kind])
                self.write_fields(v, [(0x30, struct.pack('<i', rng.choice((0, 1, 2, 2, 3))))])
                self.pilot_write_pointer(a, PILOT_VEHICLE, v, self.o2p[v])
        count = rng.choice((0, 1, 2, 5, PILOTS - 1, PILOTS, PILOTS))
        entries = [0] + [rng.choice(self.mission + [0]) if rng.random() < 0.15 else rng.choice(self.mission)
                         for _ in range(count)]
        o.write(self.table, struct.pack(f'<{len(entries)}I', *entries))
        o.u32(self.scenario + 0x214, count)
        o.u32(self.scenario + 0x218, self.table)
        ports = (P * len(entries))(*[self.o2p[x] if x else None for x in entries])
        p.probe_mr_scenario(1, ports, count)
        return count

    def mech_list(self, which):
        o, out = self.o, []
        node = o.r32(CLAN_LIST if which == 1 else IS_LIST)
        a = o.r32(node + 0xc) if node else 0
        while a and len(out) < 10000:
            out.append(a)
            a = o.r32(a + 0x10)
        n = 10000
        buf = (P * n)()
        k = self.probe.probe_mr_list(which, buf, n)
        return out, [buf[i] or 0 for i in range(k)]

    def round(self, rng, r):
        o, p = self.o, self.probe
        what = f'round {r}'
        live = [a for a in self.buildings if a in self.kind and self.inside(a, 3)]
        if not live:
            raise Fail(f'{what}: no building inside the map (test bug)')
        b = rng.choice(live)
        kind = self.kind[b]
        wanted = rng.choice((0, 1, 1, 2, 3, 5, 10, -1))
        if r >= LATE:
            wanted = 10  # (objectCache nearly full: a round's marines made before it runs out, compared)
        self.type_field(b, 'marines', wanted)
        count = self.draw_mission(rng, what)
        seed, next_id = rng.randrange(1 << 32), rng.randrange(1 << 20)
        o.u32(RAND_SEED, seed)
        p.probe_mr_seed(1, seed)
        o.u32(NEXT_ID, next_id)
        p.probe_art_set_next_id(next_id)
        before = {w: self.mech_list(w) for w in (1, -1)}
        what = f'{what}: {fx.NAMES[kind]} {b:#x} ({wanted} marines, {count} pilots)'
        try:
            self.call(tb.MARINES[kind], ecx=b)
            ended = False
        except GameEnded:
            ended = True
        p.probe_mr_make(self.o2p[b])
        if ended:
            # objectCache full: the original's operator new reports "Too many Objects in World" (0xeeeffeee) and its
            # game ends there, inside createObject for the next marine; the port's returns, so its createObject
            # answers none and it reports "Couldnt create Marine" and stops (FIX (A)). The marines made before it
            # are whole on both sides and compared below; then the run ends (the original's call never returned).
            orig, self.orig_fatals = [u32(f) for f in self.orig_fatals], []
            reports = []
            text = ctypes.create_string_buffer(512)
            while p.probe_ar_fatal_report(len(reports), text, 512) >= 0:
                reports.append(text.value.decode('latin-1'))
            p.probe_ar_fatals(text)
            if (orig != [0xeeeffeee] or len(reports) != 2 or 'EEEFFEEE' not in reports[0]
                    or 'Too many Objects in World' not in reports[0] or 'FFFFFFFF' not in reports[1]
                    or 'Couldnt create Marine' not in reports[1]):
                raise Fail(f'{what}: Fatal reports: original {[hex(f) for f in orig]}, port {reports!r}')
            self.counts[f'objectCache full at round {r}: Fatal on both sides'] = 1
        else:
            self.compare_fatals(what)
        self.check(f'{what}: NumMarines', s32(o.r32(NUM_MARINES)), p.probe_mr_num_marines(0, 0))
        self.check(f'{what}: the random seed', o.r32(RAND_SEED), p.probe_mr_seed(0, 0))
        self.check(f'{what}: NextIdNumber', o.r32(NEXT_ID), p.probe_art_next_id())
        made = 0
        for w in (1, -1):
            orig, port = self.mech_list(w)
            old_orig, old_port = before[w]
            if orig[:len(old_orig)] != old_orig or port[:len(old_port)] != old_port:
                raise Fail(f'{what}: a mech list changed before its end')
            new_orig, new_port = orig[len(old_orig):], port[len(old_port):]
            if len(new_orig) != len(new_port):
                raise Fail(f'{what}: list {w}: the original added {len(new_orig)}, the port {len(new_port)}')
            for a, c in zip(new_orig, new_port):
                self.add_marine(a, c, what)
                made += 1
        for a in self.marines[len(self.marines) - made:]:
            self.compare_elemental(a, f'{what}: marine {a:#x}')
        self.compare_pilots(what)
        key = f'{fx.NAMES[kind]} marines made {min(made, 3)}{"+" if made > 3 else ""}'
        self.counts[key] = self.counts.get(key, 0) + 1
        self.counts['marines'] = self.counts.get('marines', 0) + made
        if ended:
            self.counts['marines made in the last round'] = made
        return not ended

    def add_marine(self, a, c, what):
        """A marine made on both sides: paired, its parts known (its pilot, its place's record on the object
        map, its orders' block)."""
        if self.probe.probe_el_kind(c) != ELEMENTAL:
            raise Fail(f'{what}: the port\'s new mech isn\'t an elemental')
        self.add_object(a, c, what)
        self.elementals.append(a)
        self.marines.append(a)
        pilot = self.o.r32(a + 0x124)
        if pilot not in self.o2p:
            raise Fail(f'{what}: marine {a:#x}\'s pilot {pilot:#x} isn\'t one of the test\'s')
        self.pilot_of[a] = pilot
        self.settle_items(a, False)  # (init(FitIniFile)'s unwritten item bytes)
        img, ptrs = ctypes.create_string_buffer(0x8a0), (U64 * 64)()
        self.probe.probe_mo_get(c, img, ptrs)
        rec = self.o.r32(a + 0x3c)
        if rec and ptrs[fx.POINTERS[0x3c]]:
            self.pair(rec, ptrs[fx.POINTERS[0x3c]])
        control = self.o.r32(a + 0x1c8)
        if control and self.o.r32(control + 8) and self.o.r32(control + 8) not in self.orders:
            self.orders.append(self.o.r32(control + 8))


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    start = time.time()
    rng = random.Random(1091)
    t = Marines(rng)
    o, p = t.o, t.probe
    counts = t.counts
    t.ident_of = {}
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
        t.compare_all('the marines\' world made')
        t.compare_heaps('the marines\' world made')
        done = 0
        for r in range(rounds):
            if not t.round(rng, r):
                break
            done += 1
            if r % 20 == 19:
                t.compare_sides(f'after round {r}')
                t.compare_heaps(f'after round {r}')
        t.compare_heaps('the end')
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
