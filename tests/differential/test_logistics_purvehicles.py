"""The purchase vehicle list (logistics\\purchase.cpp, docs/logistics.md, L24: PurVehicleList, PurVehicleData, calcVehicleCost and
the block's init and destroy) against the original x86, on test_logistics_mechs.py's world: a table of 160 components, a
description file and a dozen vehicle profiles (.fit: every key addVehicle reads, a few optional ones dropped, a random 0 to 8
items of each kind), half of them moved to data/save/temp where the third try finds them. (A file with no General block is the
binary format: the original reads 0xd0 bytes into its 0xc byte node there and the port's FIX (A) does not; it is in the guards.
The test's vbin.fit is one whose count, the FIT header's first long, is 0 or below, so neither reads a record: the only other
count a FIT header allows is 0x01010101 or more.)

    .venv/bin/python tests/differential/test_logistics_purvehicles.py [rounds] [seed]

Each of `rounds` (default 20) rounds makes a few lists and calls addVehicle (the profile names and their stock), modVehicle (by
name, the deltas negative too), getVehicleInfo, getVehicleCount, calcVehicleCost, loadDescription and removeVehicle, with the
stock changed between calls, modVehicle on an empty list, then destroy, destroy again (the list empty) and delete. After each call: its result, every vehicle's record (name, numbers, stock,
cost, the description and the inventory list with its copies, the block's name index, picture, weight and armor class) and
every 4 calls the logistics heap.
"""
import ctypes
import os
import random
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_mechs as tm  # noqa: E402
import test_logistics_pilots as tpl  # noqa: E402
import test_logistics_purmechs as tpm  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_widgets import Fail, u  # noqa: E402

I32, S = ctypes.c_int32, ctypes.c_char_p
LIST_CTOR, LIST_DESTROY, MOD, REMOVE, INFO, COUNT = 0x00722d60, 0x00722d80, 0x00722e60, 0x007237a0, 0x007237b0, 0x007237e0
ADD, CALC_COST, LOAD_DESC = 0x00722f00, 0x007273d0, 0x00727410
SIGS = {
    'probe_pv_new_list': ([], I32), 'probe_pv_dump': ([I32, ctypes.POINTER(I32), I32], I32),
    'probe_pv_op': ([I32] * 6 + [S], I32),
}


class PurVehicles(tpm.PurMechs):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGS.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.vlists = []
        self.seen.update(vadds=0, vmods=0, vinfos=0, vcosts=0, vdescs=0, vremoves=0, vdestroys=0)

    def make_vehicles(self, r, count):
        r_ = r
        names = []
        weapons = [i for i in range(tm.N) if self.forms[i] in (6, 7, 8, 9)]
        ammo = [i for i in range(tm.N) if self.forms[i] == 10]
        for k in range(count):
            n_other, n_weapons, n_ammo = r_.choice((0, 1, 3, 8)), r_.choice((0, 1, 2, 4, 6)), r_.choice((0, 0, 1, 2, 4))
            lines = ['[Header]', 'st FileType = "GroundVehicleProfile"', '[General]', f'l NameIndex = {r_.randrange(0, 24)}',
                     f'f CurTonnage = {tm.f32(r_.choice((5.0, 20.0, 35.0, 39.0, 40.0, 55.0, 60.0, 75.0, 80.0, 100.0)))!r}']
            if r_.random() < 0.7:
                lines.append(f'l ResourcePoints = {r_.choice((0, 50, 1000, 3200))}')
            if r_.random() < 0.8:
                lines.append(f'l DescIndex = {r_.choice((0, 5, 40, 100, 159, -1))}')
            lines += ['[Engine]', f'uc MaxMoveSpeed = {r_.choice((0, 3, 17, 54, 200))}', '[Armor]',
                      f'f Tonnage = {tm.f32(r_.choice((0.0, 1.5, 2.0, 5.0, 7.0, 9.0, 12.0, 14.0, 17.0, 18.0)))!r}',
                      '[InventoryInfo]', f'uc NumOther = {n_other}', f'uc NumWeapons = {n_weapons}', f'uc NumAmmo = {n_ammo}']
            for i in range(n_other):
                lines += [f'[Item:{i}]', f'uc MasterID = {r_.randrange(tm.N)}']
            for i in range(n_other, n_other + n_weapons):
                lines += [f'[Item:{i}]', f'uc MasterID = {r_.choice(weapons)}', f'uc FacesForward = {r_.choice((0, 1))}']
            for i in range(n_other + n_weapons, n_other + n_weapons + n_ammo):
                lines += [f'[Item:{i}]', f'uc MasterID = {r_.choice(ammo or [0])}',
                          r_.choice(('l Amount = -1', 'l Amount = 12', 'uc Amount = 7', 'l Amount = 0'))]
            name = f'v{k}'
            (self.dir / f'{name}.fit').write_bytes(('FITini\r\n' + '\r\n'.join(lines) + '\r\nFITend\r\n').encode())
            names.append(name)
        temp = self.dir / 'data' / 'save' / 'temp'
        temp.mkdir(parents=True, exist_ok=True)
        for k, name in enumerate(names):
            if k % 2 == 1:
                shutil.move(str(self.dir / f'{name}.fit'), str(temp / f'{name}.fit'))
        (self.dir / 'vbin.fit').write_bytes(tpl.BINARY_VEHICLE)
        return names

    def new_vlist(self):
        o = self.o
        lst = o.alloc(8)
        o.write(lst, bytes(8))
        o.call(LIST_CTOR, ecx=lst)
        self.vlists.append(lst)
        return self.probe.probe_pv_new_list()

    def orig_vehicle(self, node):
        o = self.o
        d = o.r32(node)

        def r32(off):
            return s32(o.r32(d + off))
        v = list(o.read(d, 0xc))
        name = o.r32(d + 0xc)
        v += [-7] if name == 0 else self.text_at(name, 0x80) + [-1]
        v += [r32(0x10), r32(0x14), r32(0x18), r32(0x1c), r32(0x20), o.read(d + 0x28, 1)[0], r32(0x2c)]
        v += list(o.read(d + 0x30, 3)) + [r32(0x34)]
        desc = o.r32(d + 0x24)
        v += [-7] if desc == 0 else self.text_at(desc, 0x400) + [-1]
        inv = o.r32(d + 0x38)
        v.append(int(inv != 0))
        if inv:
            v += self.orig_dump(inv)
        block = o.r32(node + 4)
        v.append(int(block != 0))
        if block:
            v += [s32(o.r32(block + 0x4c4)), int(o.r32(block + 0x4c0) == node), int(o.r32(block + 0x4c8) != 0),
                  int(o.r32(block + 0x4cc) != 0), int(o.r32(block + 0x4d0) != 0)]
            for off in (0x4cc, 0x4d0):
                v += self.text_at(o.r32(block + off), 0x20) + [-1]
        return v

    def orig_dump_vlist(self, h):
        o = self.o
        lst = self.vlists[h]
        v = [s32(o.r32(lst + 4))]
        a = o.r32(lst)
        while a:
            v += self.orig_vehicle(a)
            a = o.r32(a + 8)
        return v + [-99]

    def check_vlist(self, h, what, heap=False):
        want = self.orig_dump_vlist(h)
        out = (I32 * 600000)()
        n = self.probe.probe_pv_dump(h, out, 600000)
        if n < 0:
            self.fail(f'the port\'s dump is {-n} numbers')
        got = list(out[:n])
        if want != got:
            k = next((i for i in range(min(len(want), len(got))) if want[i] != got[i]), min(len(want), len(got)))
            if os.environ.get('MECH_DEBUG'):
                print('original', want[:k + 40], '\nport', got[:k + 40])
            self.fail(f'{what}: the list differs at number {k}: original {want[max(0, k - 6):k + 6]}, port {got[max(0, k - 6):k + 6]}')
        self.seen['dumps'] += 1
        if heap:
            self.compare_heap(self.lheap, 'logisticsHeap', what)
            self.seen['heaps'] += 1

    def vnode_at(self, h, index):
        a = self.o.r32(self.vlists[h])
        while a and index > 0:
            a = self.o.r32(a + 8)
            index -= 1
        return a

    def run_pv(self, h, op, a=0, c=0, name=b'', what=''):
        o = self.o
        lst = self.vlists[h]
        node = self.vnode_at(h, a) if op in (6, 7, 8, 11) else 0
        want = None
        if op == 0:
            want = s32(o.call(ADD, ecx=lst, stack_args=(self.text(name), u(a))))
        elif op == 1:
            want = s32(o.call(MOD, ecx=lst, stack_args=(self.text(name), u(a))))
        elif op == 2:
            out = o.alloc(8)
            want = -1
            if s32(o.call(INFO, ecx=lst, stack_args=(u(a), out))) == 0:
                found, index, x = o.r32(out), 0, o.r32(lst)
                while x and x != found:
                    x, index = o.r32(x + 8), index + 1
                want = index
        elif op == 3:
            want = s32(o.call(COUNT, ecx=lst))
        elif op in (4, 10):
            if op == 4:
                o.call(LIST_DESTROY, ecx=lst)
            want = 0
        elif op == 6:
            if node:
                o.call(CALC_COST, ecx=node)
                want = s32(o.r32(o.r32(node) + 0x1c))
            else:
                want = -9
        elif op == 7:
            if node:
                o.call(LOAD_DESC, ecx=o.r32(node), stack_args=(u(c),))
                want = 0
            else:
                want = -9
        elif op == 8:
            if node:
                o.u32(o.r32(node) + 0x34, u(c))
                want = 0
            else:
                want = -9
        elif op == 11:
            if node:
                o.u32(o.r32(node) + 0x20, u(c))
                want = 0
            else:
                want = -9
        elif op == 9:
            want = s32(o.call(REMOVE, ecx=lst, stack_args=(u(a) & 0xff,)))
        got = self.probe.probe_pv_op(h, op, a, 0, c, 0, name)
        if want != got:
            self.fail(f'{what}: the original gave {want}, the port {got}')
        return want


def run_round(t, r, rnd, calls):
    t.make_world(r)
    names = t.make_vehicles(r, 12)
    handles = [t.new_vlist() for _ in range(r.randrange(1, 3))]
    n = 0
    for step in range(r.randrange(40, 100)):
        h = r.choice(handles)
        what = f'round {rnd} call {step}'
        count = s32(t.o.r32(t.vlists[h] + 4))
        x = r.random()
        if count == 0 and r.random() < 0.15:
            t.run_pv(h, 1, 1, name=b'nobody', what=f'{what}: modVehicle on an empty list')  # 0x722e70
        elif x < 0.3 or count == 0:
            if count >= 8:
                continue
            # vbin has no General block: the saved-vehicles read (0x72301d), whose count from the FIT header is <= 0
            name = 'vbin' if r.random() < 0.08 else r.choice(names)
            t.run_pv(h, 0, r.choice((-1, 0, 1, 3, 20)), name=name.encode(), what=f'{what}: addVehicle')
            t.seen['vadds'] += 1
        elif x < 0.5:
            node = t.vnode_at(h, r.randrange(0, count))
            name = bytes(t.o.read(t.o.r32(node), 0xc)).split(b'\0')[0]
            if r.random() < 0.15:
                name = b'nobody'
            t.run_pv(h, 1, r.choice((-5, -1, 0, 1, 4)), name=name, what=f'{what}: modVehicle')
            t.seen['vmods'] += 1
        elif x < 0.6:
            t.run_pv(h, r.choice((2, 3)), r.randrange(0, count + 1) if r.random() < 0.2 else r.randrange(0, count),
                     what=f'{what}: query')
            t.seen['vinfos'] += 1
        elif x < 0.72:
            t.run_pv(h, 6, r.randrange(0, count), what=f'{what}: calcVehicleCost')
            t.seen['vcosts'] += 1
        elif x < 0.84:
            a = r.randrange(0, count)
            if r.random() < 0.5:
                t.run_pv(h, 11, a, r.randrange(-1, tm.N), what=f'{what}: descIndex')
            t.run_pv(h, 7, a, r.randrange(-1, tm.N), what=f'{what}: loadDescription')
            t.seen['vdescs'] += 1
        elif x < 0.92:
            t.run_pv(h, 8, r.randrange(0, count), r.choice((-1, 0, 1, 7, 99)), what=f'{what}: stock')
        else:
            t.run_pv(h, 9, r.randrange(0, count), what=f'{what}: removeVehicle')
            t.seen['vremoves'] += 1
        t.check_vlist(h, what, heap=(n % 4 == 0))
        n += 1
    for h in handles:
        t.run_pv(h, 4, what=f'round {rnd}: destroy')
        t.check_vlist(h, f'round {rnd}: destroyed')
        t.run_pv(h, 4, what=f'round {rnd}: destroy again')  # the empty list (0x722d8f)
        t.check_vlist(h, f'round {rnd}: destroyed again')
        t.run_pv(h, 10, what=f'round {rnd}: delete')
        t.seen['vdestroys'] += 1
    t.compare_heap(t.lheap, 'logisticsHeap', f'round {rnd}: the end')
    return calls + n


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 20
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 255)
    t = PurVehicles()
    # DescStrings cut at readLine's 0xfe with no closing quote: the original's copyString (0x64a9d0) reads on past the
    # line and still returns 0 here (0x7274e7 always taken), so FIT_TOO_LONG (0x7274ee) is left to the pilots' list
    t.long_descriptions = True
    calls = 0
    try:
        for rnd in range(rounds):
            calls = run_round(t, r, rnd, calls)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the purchase vehicles, {calls} calls in {rounds} rounds ({s["vadds"]} addVehicle, {s["vmods"]} modVehicle, '
                 f'{s["vinfos"]} queries, {s["vcosts"]} calcVehicleCost, {s["vdescs"]} descriptions, {s["vremoves"]} removeVehicle, '
                 f'{s["vdestroys"]} destroys, {s["dumps"]} state compares, {s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
