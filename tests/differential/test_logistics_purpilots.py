"""The pilots for hire (logistics\\purpilot.cpp, docs/logistics.md, L24b: PurPilotList, PurPilotData, PilotPurchaseBlock::init and
destroy) against the original x86, on test_logistics_pilots.py's world (its profile files, its description file, its heap).

    .venv/bin/python tests/differential/test_logistics_purpilots.py [rounds] [seed]

Each round writes the pilot test's world (a dozen warrior profiles, the description file with some descriptions past a line's
0xfe bytes), puts a third of the profiles in warriors/ (warriorPath, addPilot's first try), a third in data/save/temp (its third)
and leaves a third in the folder (profilePath, its second), sets a rank scale whose last step is 999 or one a skill mean can pass,
then makes a few lists and calls, on both: addPilot (by profile name, with a status), removePilot, setPilotStatus,
getPilotInfo, getVisiblePilotCount (both on an empty list too), calcRank (the skills changed between calls), loadDescription
(the description forgotten or kept, the index changed), and at the end destroy, twice (the second on the empty list). After each
call: its result, every pilot's texts and numbers, the order of the list, whether each has its block and the block's pilot, and
every 4 calls the logistics heap.

What the port stands in for: nothing. The blocks are made by the original's own init (a lObject on the lab's port) and by the port's.
"""
import ctypes
import os
import random
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_pilots as tp  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_widgets import u  # noqa: E402

I32, S = ctypes.c_int32, ctypes.c_char_p
PF = ctypes.POINTER(ctypes.c_float)
PI32 = ctypes.POINTER(I32)
LIST_DESTROY, ADD_PILOT, REMOVE_PILOT, SET_STATUS, GET_INFO, VISIBLE = 0x00726960, 0x007269d0, 0x00726ea0, 0x00726f00, 0x00726f40, 0x00726f70
CALC_RANK, LOAD_DESC = 0x007271a0, 0x00727250
SKILL_WEIGHTINGS, WARRIOR_RANK_SCALE = 0x007932dc, 0x007932ec
SIGS = {
    'probe_pp_screen': ([I32], None), 'probe_pp_ranks': ([PF, PF, PI32], None), 'probe_pp_new_list': ([], I32), 'probe_pp_clear': ([], None),
    'probe_pp_op': ([I32] * 5 + [ctypes.c_void_p], I32), 'probe_pp_dump': ([I32, PI32, I32], I32),
    'probe_c14_str': ([I32, S], None),
}


def sb(x):
    return x - 256 if x > 127 else x


class PurPilots(tp.Pilots):
    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for name, (args, res) in SIGS.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        for addr in (tp.A_CTOR, tp.A_DTOR, 0x006d46a0):
            o.stubs.pop(addr, None)
        self.seen.update(pilots=0, calls=0, dumps=0, heaps=0)
        self.plists = []
        self.phandles = []

    def make_world(self, r):
        super().make_world(r)
        o, p = self.o, self.probe
        lab = o.r32(self.logistics + 0x4e8)
        o.u32(self.logistics + 0x4e4, lab)
        p.probe_pp_screen(self.made.index(lab))
        weights = [1.0, r.choice([1.0, 0.5, 2.0]), r.choice([1.0, 3.0]), r.choice([1.0, 0.25])]
        # the shipped table's last step, 999, is past any skill mean; the file it is read from (0x006f0c1a, mover.cpp) can set a
        # lower one, which a mean at or past every step falls off (0x727231)
        scale = [60.0, 75.0, 85.0, r.choice((999.0, 999.0, 100.0, 90.0))]
        costs = [r.randrange(0, 5000) for _ in range(4)]
        for k in range(4):
            o.write(SKILL_WEIGHTINGS + 4 * k, struct.pack('<f', weights[k]))
            o.write(WARRIOR_RANK_SCALE + 4 * k, struct.pack('<f', scale[k]))
            o.u32(self.logistics + 0x4a0 + 4 * k, costs[k])
        p.probe_pp_ranks((ctypes.c_float * 4)(*weights), (ctypes.c_float * 4)(*scale), (I32 * 4)(*costs))
        # the profiles where addPilot's three tries look (0x726a43, 0x726a6d, 0x726a93): warriorPath, profilePath (the folder),
        # data/save/temp; the fourth (no extension) hands FullPathFileName::init a null extension the original's strlen faults on
        o.write(tp.WARRIOR_PATH, b'warriors/\0')
        p.probe_c14_str(1, b'warriors/')
        for sub in ('warriors', 'data/save/temp'):
            (self.dir / sub).mkdir(parents=True, exist_ok=True)
        for k, name in enumerate(self.wnames):
            if k % 3 != 0:
                shutil.move(str(self.dir / f'{name}.fit'), str(self.dir / ('warriors', 'data/save/temp')[k % 3 - 1] / f'{name}.fit'))

    def new_plist(self):
        o = self.o
        lst = o.alloc(8)
        o.write(lst, bytes(8))
        self.plists.append(lst)
        self.phandles.append(self.probe.probe_pp_new_list())
        return len(self.plists) - 1

    def pnodes(self, h):
        o, a, out = self.o, self.o.r32(self.plists[h]), []
        while a:
            out.append(a)
            a = o.r32(a + 0x144)
        return out

    def text(self, a, size):
        data = bytes(self.o.read(a, size))
        return [*data.split(b'\0')[0], -1]

    def orig_dump(self, h):
        o = self.o
        lst = self.plists[h]
        v = [s32(o.r32(lst + 4)), int(o.r32(lst) != 0)]
        for a in self.pnodes(h):
            v += self.text(a, 0x21) + self.text(a + 0xc, 0x15) + self.text(a + 0x21, 0xff)
            v.append(s32(o.r32(a + 0x120)))
            v += [sb(b) for b in o.read(a + 0x124, 5)]
            v += [s32(o.r32(a + 0x12c)), s32(o.r32(a + 0x130)), s32(o.r32(a + 0x134)), s32(o.r32(a + 0x13c))]
            desc = o.r32(a + 0x138)
            v += self.text(desc, 0x400) if desc else [-2]
            block = o.r32(a + 0x140)
            v.append(int(block != 0))
            if block:
                v.append(int(o.r32(block + 0x4c0) == a))
            v.append(int(o.r32(a + 0x144) != 0))
        return v

    def check(self, h, what, heap=False):
        want = self.orig_dump(h)
        out = (I32 * 600000)()
        n = self.probe.probe_pp_dump(self.phandles[h], out, 600000)
        if n < 0:
            self.fail(f'the port\'s dump is {-n} numbers')
        got = list(out[:n])
        if want != got:
            k = next((i for i in range(min(len(want), len(got))) if want[i] != got[i]), min(len(want), len(got)))
            self.fail(f'{what}: the pilots differ at number {k} of {len(want)}/{len(got)}: original {want[max(0, k - 6):k + 6]}, '
                      f'port {got[max(0, k - 6):k + 6]}')
        self.seen['dumps'] += 1
        if heap:
            self.compare_heap(self.lheap, 'logisticsHeap', what)
            self.seen['heaps'] += 1

    def op(self, h, op, a=0, b=0, c=0, name=b'', what=''):
        o = self.o
        lst = self.plists[h]
        io = ctypes.create_string_buffer(name + b'\0', 512)
        nodes = self.pnodes(h)
        node = nodes[a] if 0 <= a < len(nodes) else 0
        if op == 0:
            want = s32(o.call(ADD_PILOT, ecx=lst, stack_args=(self.cstr(name.decode('latin-1')), u(b))))
        elif op == 1:
            want = s32(o.call(REMOVE_PILOT, ecx=lst, stack_args=(u(a),)))
        elif op == 2:
            o.call(SET_STATUS, ecx=lst, stack_args=(u(a), u(b)))
            want = 0
        elif op == 3:
            out = o.alloc(8)
            r_ = s32(o.call(GET_INFO, ecx=lst, stack_args=(u(a), out)))
            want = -1 if r_ != 0 else nodes.index(o.r32(out))
        elif op == 4:
            want = s32(o.call(VISIBLE, ecx=lst))
        elif op == 5:
            o.call(LIST_DESTROY, ecx=lst)
            want = 0
        elif op == 6:
            if node:
                for i, s in enumerate((b, c, b + c, b - c)):
                    o.write(node + (0x124, 0x125, 0x126, 0x127)[i], struct.pack('<b', ((s + 128) & 0xff) - 128))
                o.u32(node + 0x12c, 0)
                o.call(CALC_RANK, ecx=node)
                want = s32(o.r32(node + 0x12c))
            else:
                want = -9
        elif op == 7:
            if node:
                o.u32(node + 0x138, 0)
                o.u32(node + 0x134, u(b))
                o.call(LOAD_DESC, ecx=node, stack_args=(u(c),))
                want = 0
            else:
                want = -9
        elif op == 9:
            if node:
                o.u32(node + 0x134, u(b))
                o.call(LOAD_DESC, ecx=node, stack_args=(u(c),))
                want = 0
            else:
                want = -9
        elif op == 8:
            if node:
                o.u32(node + 0x13c, u(b))
                want = 0
            else:
                want = -9
        got = self.probe.probe_pp_op(self.phandles[h], op, a, b, c, ctypes.cast(io, ctypes.c_void_p))
        if got != want:
            self.fail(f'{what}: the call returned {got}, the original {want}')
        self.seen['calls'] += 1
        return want


def pilot_round(t, r, rnd):
    handles = [t.new_plist() for _ in range(r.randrange(1, 3))]
    n = 0
    for step in range(r.randrange(40, 90)):
        h = r.choice(handles)
        what = f'round {rnd} call {step}'
        count = s32(t.o.r32(t.plists[h] + 4))
        x = r.random()
        if count == 0 and r.random() < 0.2:
            # an empty list (0x726f0d, 0x726f76)
            t.op(h, 2, 12345, r.choice((0, 2)), what=f'{what}: setPilotStatus on an empty list')
            t.op(h, 4, what=f'{what}: getVisiblePilotCount on an empty list')
        elif x < 0.4 or count == 0:
            if count >= 10:
                continue
            t.op(h, 0, b=r.choice((0, 0, 1, 2, 3, 4)), name=r.choice(t.wnames).encode(), what=f'{what}: addPilot')
            t.seen['pilots'] += 1
        elif x < 0.5:
            t.op(h, 1, r.randrange(0, count + 2), what=f'{what}: removePilot')
        elif x < 0.6:
            descs = [s32(t.o.r32(a + 0x134)) for a in t.pnodes(h)]
            t.op(h, 2, r.choice(descs + [12345]), r.choice((0, 2, 3, 4)), what=f'{what}: setPilotStatus')
        elif x < 0.7:
            t.op(h, 3, r.randrange(0, count + 2), what=f'{what}: getPilotInfo')
        elif x < 0.78:
            t.op(h, 4, what=f'{what}: getVisiblePilotCount')
        elif x < 0.86:
            t.op(h, 8, r.randrange(0, count), r.choice((0, 1, 3)), what=f'{what}: status')
        elif x < 0.95:
            t.op(h, 6, r.randrange(0, count), r.randrange(-30, 120), r.randrange(-30, 120), what=f'{what}: calcRank')
        else:
            # 9 keeps the description it has (0x727273)
            t.op(h, r.choice((7, 7, 9)), r.randrange(0, count), r.randrange(-1, tp.tm.N), r.randrange(-1, tp.tm.N),
                 what=f'{what}: loadDescription')
        t.check(h, what, heap=(n % 4 == 0))
        n += 1
    for h in handles:
        t.op(h, 5, what=f'round {rnd}: destroy')
        t.check(h, f'round {rnd}: destroyed')
        t.op(h, 5, what=f'round {rnd}: destroy again')  # the empty list (0x72696b)
        t.check(h, f'round {rnd}: destroyed again')
    return n


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 6
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 2564)
    t = PurPilots()
    # DescStrings of 1020 to 1100 characters: readLine cuts the line at 0xfe, so no closing quote, and copyString
    # (0x64a9d0) returns FIT_TOO_LONG (0x727334): the original after scanning on past the line, the port at its end
    t.long_descriptions = True
    calls = 0
    try:
        for rnd in range(rounds):
            t.make_world(r)
            calls += pilot_round(t, r, rnd)
            t.compare_heap(t.lheap, 'logisticsHeap', f'round {rnd}: the end')
            t.plists, t.phandles = [], []
            t.lists = {0: [], 1: []}
            t.handles = {0: [], 1: []}
            t.probe.probe_pp_clear()
    except tp.Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the pilots for hire, {calls} calls in {rounds} rounds ({s["pilots"]} added, {s["dumps"]} state compares, '
                 f'{s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
