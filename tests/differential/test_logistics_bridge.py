"""The force written into the next mission (logistics\\misslog.cpp, docs/logistics.md, L9): MissionLogisticsBridge::
logisticsMechProfileWriter (0x00713ca0), logisticsVehicleProfileWriter (0x007144c0), logisticsWarriorProfileWriter
(0x00714990) and logisticsStartingFitWriter (0x00712b30) and logisticsSaveGame (0x00714cf0, with Logistics::saveCampaign 0x006f4dc0) against the original x86, on test_logistics_pilots.py's world.

    .venv/bin/python tests/differential/test_logistics_bridge.py [rounds] [seed]

Each of `rounds` (default 12) rounds makes the world of test_logistics_pilots.py (the components' table, warrior,
vehicle and mech profiles), two lists of each kind (A and B, made with the adds of the L6 and L7 tests, the profiles'
random items), sets the flags the writers sort the force by (assigned, deployed, not-mine-yet, sold, health, the
pilot's number, each from a few values) on both sides, an inventory list and a purchase components list of random
items, the purchase lists' rows and the purchase file's name, then calls on both sides: each profile writer on random
members of the lists (required or not), the starting FIT (skip-deployed or not) and the save on a planet with a number of resource
points. After each call: its result, every file under the two sides' folders (the same names, the same bytes: the
profiles, the packet file with every packet, the files left over), and the state the writers change (the mechs' items,
critical slots and counts, the file names the profiles left in the lists). A folder that is not there (the first file
fails to create) for each writer.

What the port stands in for (docs/fixes.md, LogBridgeHooks): the three purchase lists' counts and rows (PurMechList::
getMechInfo 0x00720c50, PurVehicleList::getVehicleInfo 0x007237b0, PurPilotList::getPilotInfo 0x00726f40: stubs on the
original, tables on the port); the blocks the L7 adds make are the L7 test's stand-ins on both sides.
"""
import ctypes
import os
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_inventory as ti  # noqa: E402
import test_logistics_mechs as tm  # noqa: E402
import test_logistics_pilots as tp  # noqa: E402
import test_widgets as tw  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_widgets import Fail, u  # noqa: E402

I32, S = ctypes.c_int32, ctypes.c_char_p
START, MECH, VEHICLE, WARRIOR, SAVE = 0x00712b30, 0x00713ca0, 0x007144c0, 0x00714990, 0x00714cf0
SCENARIO_TIME, LOGISTICS_TIME = 0x008087b0, 0x008087b4
GET_MECH_INFO, GET_VEHICLE_INFO, GET_PILOT_INFO = 0x00720c50, 0x007237b0, 0x00726f40
SAVE_TEMP, SAVE_PATH, MISSION, CUR_PLANET, RESOURCE_POINTS = 0x0079451c, 0x007aa828, 0x008087a8, 0x00807fe8, 0x00808638
COMPONENT_ID = 0x0079f9d4
SIGNATURES = {
    'probe_br_rows': ([I32, ctypes.POINTER(I32), S, I32, ctypes.POINTER(I32), S, I32, S, ctypes.POINTER(I32),
                       ctypes.POINTER(I32)], None),
    'probe_br_bind': ([I32] * 8 + [S, I32, I32], None), 'probe_br_write': ([I32, S, I32, I32, I32], I32),
    'probe_br_poke': ([I32] * 5, None), 'probe_ml_paths': ([S, S], None), 'probe_br_save_state': ([I32] * 3, None),
}


class Bridge(tp.Pilots):
    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        self.ids = list(o.read(COMPONENT_ID, 50))
        self.rows = {'mech': [], 'vehicle': [], 'pilot': []}
        o.stub_function(GET_MECH_INFO, lambda o_: o_.u32(o_.arg(1), self.rows['mech'][s32(o_.arg(0))]), 8)
        o.stub_function(GET_VEHICLE_INFO, lambda o_: o_.u32(o_.arg(1), self.rows['vehicle'][s32(o_.arg(0))]), 8)
        o.stub_function(GET_PILOT_INFO, lambda o_: o_.u32(o_.arg(1), self.rows['pilot'][s32(o_.arg(0))]), 8)
        self.bridge = o.alloc(16)
        self.mission = o.alloc(0x100)
        self.seen.update(writes=0, files=0, starts=0, failed=0, saves=0)
        self.new_folders()

    # --- the folders ---
    def new_folders(self):
        import shutil
        for side in ('orig', 'port'):
            shutil.rmtree(self.dir / side, ignore_errors=True)
            (self.dir / side / 'temp').mkdir(parents=True)
            (self.dir / side / 'save').mkdir(parents=True)
        self.set_paths('temp', 'save')

    def set_paths(self, temp, save):
        self.o.write(SAVE_TEMP, f'orig/{temp}/\0'.encode())
        self.o.write(SAVE_PATH, f'orig/{save}/\0'.encode())
        self.probe.probe_ml_paths(f'port/{temp}/'.encode(), f'port/{save}/'.encode())

    def tree(self, side):
        root = self.dir / side
        return {str(f.relative_to(root)): f.read_bytes() for f in sorted(root.rglob('*')) if f.is_file()}

    def compare_files(self, what, clear=True):
        a, b = self.tree('orig'), self.tree('port')
        if a != b:
            for name in sorted(set(a) | set(b)):
                if a.get(name) != b.get(name):
                    got = b.get(name)
                    at = next((k for k in range(min(len(a.get(name) or b''), len(got or b''))) if a[name][k] != got[k]), 0)
                    self.fail(f'{what}: {name}: the original has {None if name not in a else len(a[name])} bytes, the port '
                              f'{None if got is None else len(got)} (first difference at {at}): {(a.get(name) or b"")[at:at + 40]!r} / {(got or b"")[at:at + 40]!r}')
        self.seen['files'] += len(a)
        if clear:
            for side in ('orig', 'port'):
                for sub in ('temp', 'save'):
                    for f in (self.dir / side / sub).glob('*'):
                        f.unlink()

    # --- the force ---
    def make_force(self, r, rnd):
        o, p = self.o, self.probe
        self.make_world(r)
        names = self.make_profiles(r, 12)
        lg = self.logistics
        self.warrior_handles = [self.new_list(0) for _ in range(2)]
        self.vehicle_handles = [self.new_list(1) for _ in range(2)]
        self.mech_handles = [self.new_mech_list() for _ in range(2)]
        for h in self.warrior_handles:
            for _ in range(r.randrange(1, 8)):
                self.run_warrior_op(h, 0, 0, r.choice((0, 1, 1)), name=r.choice(self.wnames).encode(), what=f'round {rnd}: addWarrior')
        for h in self.vehicle_handles:
            for _ in range(r.randrange(1, 8)):
                self.run_vehicle_op(h, 0, r.choice((0, 1)), r.choice((0, 1)), r.choice((0, 1)), name=r.choice(self.vnames).encode(),
                                    what=f'round {rnd}: addVehicle')
        for h in self.mech_handles:
            for _ in range(r.randrange(1, 8)):
                self.run_mech_op(h, 0, r.choice((0, 1, 2)), r.choice((0, 1)), name=r.choice(names).encode(), what=f'round {rnd}: addMech')
        self.pokes(r)
        inv = self.new_inventory(r)
        comp = self.new_inventory(r)
        self.purchase_rows(r)
        planet, points = r.choice((0, 1)), r.choice((0, 10, 3200, 99999, -4))
        pfile = r.choice(('purchase', 'xpur', 'a' * 30))
        o.write(lg + 0x10, pfile.encode() + b'\0')
        o.u32(lg + 0x1bc, self.lists[0][self.warrior_handles[0]])
        o.u32(lg + 0x1c0, self.lists[0][self.warrior_handles[1]])
        o.u32(lg + 0x1c4, self.mlists[self.mech_handles[0]])
        o.u32(lg + 0x1cc, self.mlists[self.mech_handles[1]])
        o.u32(lg + 0x1c8, self.lists[1][self.vehicle_handles[0]])
        o.u32(lg + 0x1d0, self.lists[1][self.vehicle_handles[1]])
        o.u32(lg + 0x214, inv[0])
        o.u32(lg + 0x218, comp[0])
        for off, key in ((0x208, 'mech'), (0x20c, 'vehicle'), (0x210, 'pilot')):
            lst = o.alloc(16)
            o.write(lst, bytes(16))
            o.u32(lst + 4, len(self.rows[key]))
            o.u32(lg + off, lst)
        o.u32(self.mission + 0x40, lg)
        o.u32(MISSION, self.mission)
        o.u32(CUR_PLANET, planet)
        o.u32(RESOURCE_POINTS, points & 0xffffffff)
        number = r.choice((0, 1, 5, 23, -1))
        times = [struct.unpack('<i', struct.pack('<f', r.choice((0.0, 12.5, 1234.5678, -3.25, 99999.0))))[0] for _ in range(2)]
        o.u32(lg + 0xc, number & 0xffffffff)
        o.u32(SCENARIO_TIME, times[0] & 0xffffffff)
        o.u32(LOGISTICS_TIME, times[1] & 0xffffffff)
        p.probe_br_save_state(number, times[0], times[1])
        p.probe_br_bind(self.handles[0][self.warrior_handles[0]], self.handles[0][self.warrior_handles[1]],
                        self.phandles[self.mech_handles[0]], self.phandles[self.mech_handles[1]],
                        self.handles[1][self.vehicle_handles[0]], self.handles[1][self.vehicle_handles[1]], inv[1], comp[1],
                        pfile.encode(), planet, points)

    def poke(self, kind, h, index, field, value):
        o = self.o
        if kind == 0:
            a = self.node_at(0, h, index)
            off = (0x8c, 0x94, 0x74, 0x3c)[field]
            handle = self.handles[0][h]
        elif kind == 1:
            a = self.node_at(1, h, index)
            off = (0x74, 0x78, 0x80)[field]
            handle = self.handles[1][h]
        else:
            a = self.mech_at(h, index)
            off = (0x74, 0x78, 0x80, 0xb4)[field]
            handle = self.phandles[h]
        o.u32(a + off, value & 0xffffffff)
        self.probe.probe_br_poke(kind, handle, index, field, value)

    def pokes(self, r):
        def flag():
            return r.choice((0, 0, 1, 1, 7))
        for h in self.warrior_handles:
            for i in range(s32(self.o.r32(self.lists[0][h] + 4))):
                self.poke(0, h, i, 0, flag())
                self.poke(0, h, i, 1, flag())
                self.poke(0, h, i, 2, struct.unpack('<i', struct.pack('<f', r.choice((-2.0, 0.0, 0.5, 3.0, 6.0))))[0])
                self.poke(0, h, i, 3, r.choice((0, 1, 2, 3, 40, 100, 159)))
        for h in self.vehicle_handles:
            for i in range(s32(self.o.r32(self.lists[1][h] + 4))):
                for field in range(3):
                    self.poke(1, h, i, field, flag())
        for h in self.mech_handles:
            for i in range(s32(self.o.r32(self.mlists[h] + 4))):
                for field in range(3):
                    self.poke(2, h, i, field, flag())
                self.poke(2, h, i, 3, r.choice((-8, -1, 0, 3, 11)))

    def new_inventory(self, r):
        o, p = self.o, self.probe
        lst = o.call(ti.LIST_NEW, stack_args=(0xc,))
        o.call(ti.LIST_CTOR, ecx=lst)
        h = p.probe_inv_new()
        for _ in range(r.randrange(0, 40)):
            mid = r.choice(self.ids + [r.randrange(0, tm.N)])
            ammo = self.forms[mid] == 10 if mid < tm.N else False
            args = (r.randrange(0, 6), r.randrange(0, 2), r.randrange(-50, 50), r.randrange(0, 4), r.randrange(-30, 30),
                    r.randrange(1, 6) if ammo else 1, r.randrange(0, 12))
            stat = o.call(ti.CREATE_STAT, ecx=lst, stack_args=tuple(u(a) for a in args))
            out = (I32 * 0x400)()
            ps = p.probe_inv_op(h, 0, *args, out)
            count = r.choice([-1, -1, -1, 0, 3])
            a = s32(o.call(ti.ADD_ITEM, ecx=lst, stack_args=(mid, stat, u(count))))
            b = p.probe_inv_op(h, 1, mid, ps, count, 0, 0, 0, 0, out)
            if a != b:
                self.fail(f'addItem {mid}: the original gave {a}, the port {b}')
        return lst, h

    def purchase_rows(self, r):
        o, p = self.o, self.probe
        nm, nv, np_ = r.randrange(0, 5), r.randrange(0, 5), r.randrange(0, 6)

        def name():
            return ''.join(r.choice('abcdefgh_') for _ in range(r.randrange(1, 40)))

        def slot(text):
            return text.encode().ljust(64, b'\0')
        mech_avail = [r.choice((0, 1, 2, 9, -1)) for _ in range(nm * 3)]
        mech_files = [name() for _ in range(nm * 3)]
        veh_avail = [r.choice((0, 1, 5, -1)) for _ in range(nv)]
        veh_files = [name() for _ in range(nv)]
        pil_files = [name() for _ in range(np_)]
        # (the pilots' description numbers are the warriors' too: some match one, some none)
        pil_desc = [r.choice((0, 1, 2, 3, 40, 100, 159, 77)) for _ in range(np_)]
        pil_status = [r.choice((0, 1, 2, 3, 4)) for _ in range(np_)]
        self.rows = {'mech': [], 'vehicle': [], 'pilot': []}
        for i in range(nm):
            pointers = []
            for k in range(3):
                rec = o.alloc(0x140)
                o.write(rec, bytes(0x140))
                o.write(rec, mech_files[i * 3 + k].encode() + b'\0')
                o.u32(rec + 0x130, mech_avail[i * 3 + k] & 0xffffffff)
                pointers.append(rec)
            row = o.alloc(16)
            o.write(row, struct.pack('<3I', *pointers))
            self.rows['mech'].append(row)
        for i in range(nv):
            rec = o.alloc(0x40)
            o.write(rec, bytes(0x40))
            o.write(rec, veh_files[i].encode() + b'\0')
            o.u32(rec + 0x34, veh_avail[i] & 0xffffffff)
            row = o.alloc(8)
            o.u32(row, rec)
            self.rows['vehicle'].append(row)
        for i in range(np_):
            rec = o.alloc(0x150)
            o.write(rec, bytes(0x150))
            o.write(rec, pil_files[i].encode() + b'\0')
            o.u32(rec + 0x134, pil_desc[i])
            o.u32(rec + 0x13c, pil_status[i])
            self.rows['pilot'].append(rec)
        p.probe_br_rows(nm, (I32 * max(1, nm * 3))(*mech_avail), b''.join(slot(t) for t in mech_files) or b'\0', nv,
                        (I32 * max(1, nv))(*veh_avail), b''.join(slot(t) for t in veh_files) or b'\0', np_,
                        b''.join(slot(t) for t in pil_files) or b'\0', (I32 * max(1, np_))(*pil_desc),
                        (I32 * max(1, np_))(*pil_status))

    # --- the calls ---
    def write(self, op, name, h, index, flag, what):
        o = self.o
        text = self.cstr(name)
        if op == 0:
            want = s32(o.call(START, ecx=self.bridge, stack_args=(text, u(flag))))
        elif op == 1:
            want = s32(o.call(MECH, ecx=self.bridge, stack_args=(text, self.mech_at(h, index), u(flag))))
        elif op == 2:
            want = s32(o.call(VEHICLE, ecx=self.bridge, stack_args=(text, self.node_at(1, h, index), u(flag))))
        elif op == 4:
            want = s32(o.call(SAVE, ecx=self.bridge, stack_args=(text,)))
        else:
            want = s32(o.call(WARRIOR, ecx=self.bridge, stack_args=(text, self.node_at(0, h, index))))
        handle = self.phandles[h] if op == 1 else 0
        if op == 2:
            handle = self.handles[1][h]
        if op == 3:
            handle = self.handles[0][h]
        got = self.probe.probe_br_write(op, name.encode(), handle, index, flag)
        if want != got:
            self.fail(f'{what}: the original gave {want}, the port {got}')
        self.seen['writes'] += 1
        return want

    def check_all(self, what):
        for h in self.warrior_handles:
            self.check(0, h, what)
        for h in self.vehicle_handles:
            self.check(1, h, what)
        saved, self.log = self.log, []  # (the block log is the L7 dumps'; the mech dump has none)
        for h in self.mech_handles:
            self.check_mechs(h, what)
        self.log = saved


def run_round(t, r, rnd):
    t.new_folders()
    t.make_force(r, rnd)
    n = 0
    counts = lambda kind, hs: [s32(t.o.r32((t.lists[kind] if kind < 2 else t.mlists)[h] + 4)) for h in hs]  # noqa: E731
    for step in range(r.randrange(12, 24)):
        what = f'round {rnd} call {step}'
        x = r.random()
        mechs, vehicles, warriors = (counts(2, t.mech_handles), counts(1, t.vehicle_handles), counts(0, t.warrior_handles))
        if x < 0.15 and any(mechs):
            k = r.choice([i for i, c in enumerate(mechs) if c])
            t.write(1, f'm{step}', t.mech_handles[k], r.randrange(0, mechs[k]), r.choice((0, 1)), f'{what}: mech profile')
        elif x < 0.27 and any(vehicles):
            k = r.choice([i for i, c in enumerate(vehicles) if c])
            t.write(2, f'v{step}', t.vehicle_handles[k], r.randrange(0, vehicles[k]), r.choice((0, 1)), f'{what}: vehicle profile')
        elif x < 0.39 and any(warriors):
            k = r.choice([i for i, c in enumerate(warriors) if c])
            t.write(3, f'w{step}', t.warrior_handles[k], r.randrange(0, warriors[k]), 0, f'{what}: pilot profile')
        elif x < 0.7:
            t.pokes(r)
            t.write(4, f'save{step}', 0, 0, 0, f'{what}: the save')
            t.seen['saves'] += 1
        else:
            t.pokes(r)
            t.write(0, f'start{step}', 0, 0, r.choice((0, 1)), f'{what}: the starting FIT')
            t.seen['starts'] += 1
        t.compare_files(what)
        t.check_all(what)
        n += 1
    # A folder that is not there: each writer's first file fails to create.
    t.set_paths('none', 'none')
    pools = {1: (t.mech_handles, 2), 2: (t.vehicle_handles, 1), 3: (t.warrior_handles, 0)}
    for op, name in ((0, 'start'), (4, 'save'), (1, 'm'), (2, 'v'), (3, 'w')):
        h = 0
        if op in pools:
            hs, kind = pools[op]
            cnt = counts(kind, hs)
            k = next((i for i, c in enumerate(cnt) if c), None)
            if k is None:
                continue
            h = hs[k]
        rc = t.write(op, name, h, 0, 0, f'round {rnd}: {name} into a folder that is not there')
        if rc == 0:
            t.fail(f'round {rnd}: {name} did not fail')
        t.seen['failed'] += 1
        t.compare_files(f'round {rnd}: {name} into a folder that is not there')
    t.set_paths('temp', 'save')
    t.check_all(f'round {rnd}: the end')
    t.compare_heap(t.lheap, 'logisticsHeap', f'round {rnd}: the end')
    t.lists = {0: [], 1: []}
    t.handles = {0: [], 1: []}
    t.dead = set()
    t.probe.probe_pil_clear()
    return n


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 12
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 237)
    t = Bridge()
    calls = 0
    try:
        for rnd in range(rounds):
            calls += run_round(t, r, rnd)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the profile writers and the starting FIT, {calls} calls in {rounds} rounds ({s["writes"]} writes, '
                 f'{s["starts"]} starting FITs, {s["saves"]} saves, {s["failed"]} into a folder that is not there, {s["files"]} files, '
                 f'{s["dumps"]} state compares), against the original')


if __name__ == '__main__':
    main()
