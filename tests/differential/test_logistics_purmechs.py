"""The purchase mech list (logistics\\purchase.cpp, docs/logistics.md, L23: PurMechList, PurMechData and the block's init and
destroy) against the original x86, on test_logistics_mechs.py's world: a table of 160 components, a description file and a dozen
mech profiles (.fit: every key addMech reads, a few optional ones dropped, a random 0 to 12 items of each kind and the
components' hits), half of them moved to data/save/temp where the third try finds them. (The fourth try, the name with no
extension, hands FullPathFileName::init a null extension, which the original's strlen faults on and the port's FIX (bug) does not:
no profile is left to it.)

    .venv/bin/python tests/differential/test_logistics_purmechs.py [rounds] [seed]

Each of `rounds` (default 20) rounds makes a few lists and calls addMech (the three profile names and their counts, so the
block's state is every one of its three), modMech (by name, the counts negative too), getMechInfo, getMechCount, calcBR,
loadDescription and removeMech, with the variants' stock changed between calls, modMech on an empty list, then destroy,
destroy again (the list empty) and delete. After each call:
its result, every mech's three records (name, numbers, armor, structure, critical slots, stock, battle value, the
description and the inventory list with its copies) and every 4 calls the logistics heap.

The purchase screen is a bare lObject with a port on both sides (what MechPurchaseBlock::init asks of it); the block's
drawing and events are in test_logistics_purblock.py.
"""
import ctypes
import os
import random
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_mechs as tm  # noqa: E402
import test_logistics_panes as tp  # noqa: E402
import test_widgets as tw  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_widgets import Fail, u  # noqa: E402

I32, S = ctypes.c_int32, ctypes.c_char_p
LIST_CTOR, LIST_DESTROY, MOD, REMOVE, INFO, COUNT = 0x0071faf0, 0x0071fb10, 0x00720b40, 0x00720c40, 0x00720c50, 0x00720c80
ADD, CALC_BR, LOAD_DESC = 0x007209e0, 0x00727140, 0x00726f90
CRT_NEW, CRT_DELETE = 0x007602a4, 0x007602b2
SIGS = {
    'probe_pm_setup': ([], None), 'probe_pm_new_list': ([], I32), 'probe_pm_dump': ([I32, ctypes.POINTER(I32), I32], I32),
    'probe_pm_op': ([I32] * 6 + [S, S, S], I32),
}


class PurMechs(tm.Mechs):
    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for name, (args, res) in SIGS.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res

        def crt_new(o_):
            a = o_.alloc((o_.arg(0) + 15) & ~15)
            o_.write(a, bytes((o_.arg(0) + 15) & ~15))
            return a
        o.stub_function(CRT_NEW, crt_new, 0)
        o.stub_function(CRT_DELETE, lambda o_: 0, 0)
        screen = o.call(tp.LOBJ_NEW, stack_args=(0x4ec,))
        o.call(tw.OBJ_CTOR, ecx=screen)
        o.u32(screen, tp.LOBJ_VTABLE)
        o.write(screen + 0x4bc, bytes(0x4ec - 0x4bc))
        if s32(o.call(tp.LOBJ_INIT, ecx=screen, stack_args=(0, 0, 0x20, 0x20, 0, 0))) != 0:
            raise SystemExit('FAIL: the original could not make the screen')
        o.u32(self.logistics + 0x4e4, screen)
        p.probe_pm_setup()
        self.plists = []
        self.pnames = []
        self.seen.update(padds=0, pmods=0, pinfos=0, pbrs=0, pdescs=0, premoves=0, pdestroys=0)

    def make_files(self, r):
        names = self.make_profiles(r, 12)
        temp = self.dir / 'data' / 'save' / 'temp'
        temp.mkdir(parents=True, exist_ok=True)
        for k, name in enumerate(names):
            if k % 2 == 1:
                shutil.move(str(self.dir / f'{name}.fit'), str(temp / f'{name}.fit'))
        return names

    # --- the lists ---
    def new_plist(self):
        o = self.o
        lst = o.alloc(16)
        o.write(lst, bytes(16))
        o.call(LIST_CTOR, ecx=lst)
        self.plists.append(lst)
        return self.probe.probe_pm_new_list()

    def orig_variant(self, d):
        o = self.o

        def r32(off):
            return s32(o.r32(d + off))
        if d == 0:
            return [-7]
        v = list(o.read(d, 0xb)) + list(o.read(d + 0xc, 0x29))
        v += [r32(0x38), r32(0x3c), r32(0x40), o.read(d + 0x44, 1)[0], r32(0x48)]
        v += list(o.read(d + 0x4c, 22)) + list(o.read(d + 0x62, 3)) + list(o.read(d + 0x65, 8))
        v += list(o.read(d + 0x6d, 0xc0))
        v += [r32(0x130), r32(0x134), r32(0x138), r32(0x144)]
        desc = o.r32(d + 0x140)
        v += [-7] if desc == 0 else self.text_at(desc, 0x400) + [-1]
        inv = o.r32(d + 0x13c)
        v.append(int(inv != 0))
        if inv:
            v += self.orig_dump(inv)
        return v

    def orig_dump_plist(self, h):
        o = self.o
        lst = self.plists[h]
        v = [s32(o.r32(lst + 4))]
        a = o.r32(lst)
        while a:
            for k in range(3):
                v += self.orig_variant(o.r32(a + 4 * k))
            block = o.r32(a + 0xc)
            v.append(int(block != 0))
            if block:
                v += [s32(o.r32(block + 0x4c8)), s32(o.r32(block + 0x4c4)), int(o.r32(block + 0x4c0) == a),
                      int(o.r32(block + 0x4cc) != 0), int(o.r32(block + 0x4d0) != 0)]
            a = o.r32(a + 0x10)
        return v + [-99]

    def check_plist(self, h, what, heap=False):
        want = self.orig_dump_plist(h)
        out = (I32 * 600000)()
        n = self.probe.probe_pm_dump(h, out, 600000)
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

    def node_at(self, h, index):
        a = self.o.r32(self.plists[h])
        while a and index > 0:
            a = self.o.r32(a + 0x10)
            index -= 1
        return a

    def text(self, name):
        a = self.o.alloc(32)
        self.o.write(a, name + b'\0')
        return a

    def run_pm(self, h, op, a=0, b=0, c=0, n=(b'', b'', b''), what=''):
        o = self.o
        lst = self.plists[h]
        node = self.node_at(h, a) if op in (6, 7, 8) else 0
        variant = o.r32(node + 4 * b) if node and 0 <= b < 3 else 0
        want = None
        if op == 0:
            o.call(ADD, ecx=lst, stack_args=(self.text(n[0]), u(a), self.text(n[1]), u(b), self.text(n[2]), u(c)))
            want = 0
        elif op == 1:
            want = s32(o.call(MOD, ecx=lst, stack_args=(self.text(n[0]), u(a), u(b), u(c))))
        elif op == 2:
            out = o.alloc(8)
            r_ = s32(o.call(INFO, ecx=lst, stack_args=(u(a), out)))
            want = -1
            if r_ == 0:
                found, index, x = o.r32(out), 0, o.r32(lst)
                while x and x != found:
                    x, index = o.r32(x + 0x10), index + 1
                want = index
        elif op == 3:
            want = s32(o.call(COUNT, ecx=lst))
        elif op == 4:
            o.call(LIST_DESTROY, ecx=lst)
            want = 0
        elif op == 5:
            o.call(LIST_DESTROY, ecx=lst)
            want = 0
        elif op == 6:
            want = s32(o.call(CALC_BR, ecx=variant)) if variant else -9
        elif op == 7:
            if variant:
                o.call(LOAD_DESC, ecx=variant, stack_args=(u(c),))
                want = 0
            else:
                want = -9
        elif op == 8:
            if variant:
                o.u32(variant + 0x130, u(c))
                want = 0
            else:
                want = -9
        elif op == 10:
            want = 0
        elif op == 9:
            want = s32(o.call(REMOVE, ecx=lst, stack_args=(u(a) & 0xff,)))
        got = self.probe.probe_pm_op(h, op, a, b, c, 0, n[0], n[1], n[2])
        if want != got:
            self.fail(f'{what}: the original gave {want}, the port {got}')
        return want


def run_round(t, r, rnd, calls):
    t.make_world(r)
    names = t.make_files(r)
    handles = [t.new_plist() for _ in range(r.randrange(1, 3))]
    n = 0
    for step in range(r.randrange(40, 100)):
        h = r.choice(handles)
        what = f'round {rnd} call {step}'
        count = s32(t.o.r32(t.plists[h] + 4))
        x = r.random()
        if count == 0 and r.random() < 0.15:
            t.run_pm(h, 1, 1, 0, 0, (b'nobody', b'', b''), what=f'{what}: modMech on an empty list')  # 0x720b55
        elif x < 0.25 or count == 0:
            if count >= 8:
                continue
            counts = [r.choice((0, 0, 1, 3, 20)) for _ in range(3)]
            t.run_pm(h, 0, counts[0], counts[1], counts[2], tuple(r.choice(names).encode() for _ in range(3)), what=f'{what}: addMech')
            t.seen['padds'] += 1
        elif x < 0.45:
            node = t.node_at(h, r.randrange(0, count))
            name = bytes(t.o.read(t.o.r32(node), 0xb)).split(b'\0')[0]
            if r.random() < 0.15:
                name = b'nobody'
            t.run_pm(h, 1, r.choice((-5, -1, 0, 1, 4)), r.choice((-3, 0, 2)), r.choice((-9, 0, 1, 5)), (name, b'', b''),
                     what=f'{what}: modMech')
            t.seen['pmods'] += 1
        elif x < 0.55:
            t.run_pm(h, r.choice((2, 3)), r.randrange(0, count + 1) if r.random() < 0.2 else r.randrange(0, count),
                     what=f'{what}: query')
            t.seen['pinfos'] += 1
        elif x < 0.7:
            t.run_pm(h, 6, r.randrange(0, count), r.randrange(0, 3), what=f'{what}: calcBR')
            t.seen['pbrs'] += 1
        elif x < 0.8:
            t.run_pm(h, 7, r.randrange(0, count), r.randrange(0, 3), r.randrange(-1, tm.N), what=f'{what}: loadDescription')
            t.seen['pdescs'] += 1
        elif x < 0.9:
            t.run_pm(h, 8, r.randrange(0, count), r.randrange(0, 3), r.choice((-1, 0, 1, 7, 99)), what=f'{what}: stock')
        else:
            t.run_pm(h, 9, r.randrange(0, count), what=f'{what}: removeMech')
            t.seen['premoves'] += 1
        t.check_plist(h, what, heap=(n % 4 == 0))
        n += 1
    for h in handles:
        t.run_pm(h, 5, what=f'round {rnd}: destroy')
        t.check_plist(h, f'round {rnd}: destroyed')
        t.run_pm(h, 5, what=f'round {rnd}: destroy again')  # the empty list (0x71fb20)
        t.check_plist(h, f'round {rnd}: destroyed again')
        t.run_pm(h, 10, what=f'round {rnd}: delete')
        t.seen['pdestroys'] += 1
    t.compare_heap(t.lheap, 'logisticsHeap', f'round {rnd}: the end')
    return calls + n


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 20
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 254)
    t = PurMechs()
    # DescStrings cut at readLine's 0xfe with no closing quote: the original's copyString (0x64a9d0) reads on past the
    # line and still returns 0 here (0x727071 always taken), so FIT_TOO_LONG (0x727078) is left to the pilots' list
    t.long_descriptions = True
    calls = 0
    try:
        for rnd in range(rounds):
            calls = run_round(t, r, rnd, calls)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the purchase mechs, {calls} calls in {rounds} rounds ({s["padds"]} addMech, {s["pmods"]} modMech, '
                 f'{s["pinfos"]} queries, {s["pbrs"]} calcBR, {s["pdescs"]} descriptions, {s["premoves"]} removeMech, '
                 f'{s["pdestroys"]} destroys, {s["dumps"]} state compares, {s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
