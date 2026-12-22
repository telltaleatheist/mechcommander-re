"""The pilots for hire in the purchase screen (logistics\\purchase.cpp, docs/logistics.md, L24b): PilotPurchaseBlock's handleEvent and
drawBackground and PilotPurchaseCallback against the original x86 running the real functions, on test_logistics_invblock.py's world
(the purchase and lab screens, their panes, the dialogs, the ticker, the logistics heap).

    python3 -I tests/differential/test_logistics_purblocks.py [rounds] [seed]

Each round makes a few pilots for hire (the nodes written by hand, each with a block made by the block's own init, in the purchase
screen's pilot pane and the list L13's hooks and setPilotStatus walk), then random gestures on them: the two mouse buttons going
down on a block, moves, the buttons coming up over the lists, the panes, or off all, with points enough or too few, the lab or the
purchase screen showing; redraws of a block's picture (the wounds, cost and rank changed between), and the purchase callback, bought
or not. After each: the calls the blocks make into the dialogs, the other screens, the sound and the ticker (logged on both sides),
the drag globals, the drag icon, the points, the pilots' status and wounds, every port's pixels (the pilot list's among them) and
the logistics heap.

Some pilots have a description. Each round ends with the cases the gestures leave out (purchase_corners.py), a rank past 3 and
wounds below zero.
"""
import ctypes
import os
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_invblock as bl  # noqa: E402
import test_logistics_invblock2 as l17  # noqa: E402
import test_logistics_invscreen as inv  # noqa: E402
import test_widgets as tw  # noqa: E402
from heaps import s32  # noqa: E402
from purchase_corners import Corners, TEXTS  # noqa: E402
from original import finish  # noqa: E402
from test_widgets import Fail, u  # noqa: E402

I32, P, S = ctypes.c_int32, ctypes.c_void_p, ctypes.c_char_p
PI32 = ctypes.POINTER(I32)
PB_VTABLE, PB_INIT, PB_EVENT, PB_DRAW, PB_CALLBACK = 0x00783f14, 0x00725cd0, 0x00725d20, 0x00726510, 0x0071f760
ADD_WARRIOR, REORDER, CREATE_PILOT_INV, SETUP_PILOT_INV, REMOVE_PILOT, SETUP_PILOT_PURCHASE, SET_SCROLL = (
    0x006e9000, 0x006fb1f0, 0x00709840, 0x00709f60, 0x0070abc0, 0x0070a8f0, 0x00727b60)
LEFT, ICON_X, ICON_Y, RIGHT, GLOBAL_BLOCK = 0x0080872c, 0x00808730, 0x00808734, 0x00808738, 0x008086e4
LIST_W, ROW_H = 0x19a, 0x70
SIGS = {
    'probe_pk_setup': ([], None), 'probe_pk_ports': ([I32, I32, P, I32, I32, P], None), 'probe_pk_reset': ([I32], None),
    'probe_pk_add': ([S, S, I32, PI32], I32), 'probe_pk_event': ([I32] * 5, None), 'probe_pk_draw': ([I32, I32], None),
    'probe_pk_callback': ([I32] * 3, None), 'probe_pk_state': ([I32] * 3, None), 'probe_pk_dump': ([PI32], I32),
}


def sb(x):
    return x - 256 if x > 127 else x


class PB(Corners, bl.Blocks):
    KIND, LEFT, RIGHT, DESTROY, DTOR = 1, LEFT, RIGHT, 0x00725d10, 0x00726e60
    hooks = [h for h in inv.HOOKS if h[1] not in (6, 7, 9)]

    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for name, (args, res) in SIGS.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        self.seen.update(presses=0, moves=0, drops=0, draws=0, callbacks=0, buys=0, denied=0, heaps=0)
        art = Path(self.art_dir.name)
        made = random.Random(256)
        for k in range(10):
            l17.tga(art / 'logart' / f'lspflp{k:02d}.tga', 0x30, 0x20, made)
            l17.tga(art / 'logart' / f'pilot{k:02d}.tga', 0x28, 0x20, made)
        os.chdir(art)
        o.stubs.pop(bl.SET_STATUS, None)
        callbacks = {bl.MECH_CALLBACK: 1, bl.PILOT_CALLBACK: 2, PB_CALLBACK: 3}
        o.stub_function(bl.SET_CALLBACK, lambda o_: (self.log.extend([32, callbacks.get(o_.arg(0), 99), 0, 0, -1, -1, -1]), 0)[1], 4)
        o.stub_function(ADD_WARRIOR, lambda o_: (self.log.extend([90, self.hash_at(o_.arg(0)), s32(o_.arg(1))]), 0)[1], 8, when=lambda _: self.stubbing)
        o.stub_function(REORDER, lambda o_: (self.log.extend([91]), 0)[1], 0, when=lambda _: self.stubbing)
        o.stub_function(CREATE_PILOT_INV, lambda o_: (self.log.extend([92]), 0)[1], 0, when=lambda _: self.stubbing)
        o.stub_function(SETUP_PILOT_INV, lambda o_: (self.log.extend([93]), 0)[1], 8, when=lambda _: self.stubbing)
        o.stub_function(REMOVE_PILOT, lambda o_: (self.log.extend([94, s32(o_.arg(0))]), 0)[1], 4, when=lambda _: self.stubbing)
        o.stub_function(SETUP_PILOT_PURCHASE, lambda o_: (self.log.extend([95]), 0)[1], 0, when=lambda _: self.stubbing)
        o.stub_function(SET_SCROLL, lambda o_: (self.log.extend([96, o_.arg(0) & 0xffffffff]), 0)[1], 4, when=lambda _: self.stubbing)
        o.stub_function(bl.R_TEXT, lambda o_: (self.log.extend([35, 0, 0, 0, self.hash_at(o_.arg(0)), -1, -1]),
                                               self.seen.update(denied=self.seen['denied'] + 1), 0)[2], 4)
        p.probe_pk_setup()
        self.nodes, self.blocks = [], []
        self.stubbing = False
        self.corner_setup(2564)

    # --- the world ---
    def build(self, r):
        inv.PANE_W = 0x1aa
        super().build(r)
        o, p, lg = self.o, self.probe, self.logistics
        self.nodes, self.blocks = [], []
        info, info_pixels = self.new_port(r, LIST_W, ROW_H)
        count = r.randrange(1, 6)
        listing, list_pixels = self.new_port(r, LIST_W, ROW_H * count)
        o.u32(self.purchase + 0x4e0, info)
        o.u32(self.purchase + 0x4d0, listing)
        p.probe_pk_ports(LIST_W, ROW_H, info_pixels, LIST_W, ROW_H * count, list_pixels)
        for off in (LEFT, ICON_X, ICON_Y, RIGHT, GLOBAL_BLOCK):
            o.u32(off, 0)
        points = r.choice([0, 100, 400, 3000, r.randrange(0, 5000)])
        o.u32(bl.RESOURCE, points)
        p.probe_pk_reset(points)
        o.u32(lg + 0x4e4, self.purchase)
        o.u32(lg + 0x4b4, self.purchase)
        descs = r.sample(range(0, 100), count)
        head = o.r32(lg + 0x210)
        prev = 0
        for k in range(count):
            profile, audio = f'w{k}'.encode(), ('aud%d' % r.randrange(0, 90)).encode()
            name_index = r.randrange(0, 10)
            skills = [r.randrange(0, 80) for _ in range(4)]
            v = skills + [r.randrange(0, 7), r.randrange(0, 4), r.choice([0, 50, 400, 2999, r.randrange(0, 4000)]), descs[k],
                          r.choice([0, 0, 0, 1])]
            node = o.alloc(0x148)
            o.write(node, bytes(0x148))
            o.write(node, profile + b'\0')
            o.write(node + 0x21, audio + b'\0')
            o.u32(node + 0x120, name_index)
            o.write(node + 0x124, bytes(skills + [v[4]]))
            o.u32(node + 0x12c, v[5]), o.u32(node + 0x130, v[6]), o.u32(node + 0x134, u(v[7])), o.u32(node + 0x13c, v[8])
            block = self.real_block(5, 0x4c4, PB_VTABLE, PB_INIT, node)
            o.u32(node + 0x140, block)
            o.u32(block + 0x4bc, k)
            o.call(0x0060f1f0, ecx=self.panes[3], stack_args=(block,))
            o.call(o.r32(o.r32(block) + 0x1c), ecx=block, stack_args=(0, k * ROW_H, 0))
            if prev:
                o.u32(prev + 0x144, node)
            else:
                o.u32(head, node)
            prev = node
            o.u32(head + 4, k + 1)
            self.nodes.append(node), self.blocks.append(block)
            arr = (I32 * 9)(*v)
            got = p.probe_pk_add(profile, audio, name_index, arr)
            if got != k:
                raise SystemExit('FAIL: the port made pilot %d as %d' % (k, got))
            if self.xr.random() < 0.4:
                text = self.xr.choice(TEXTS).encode()
                at = o.alloc(len(text) + 1)  # off the heap, as the pilot
                o.write(at, text + b'\0')
                o.u32(node + 0x138, at)
                p.probe_ck_describe(1, k, text)
                self.seen['described'] += 1
        self.log.clear()

    # --- the compare ---
    def orig_pb(self):
        o = self.o
        r = lambda a: s32(o.r32(a))  # noqa: E731
        v = [r(LEFT), r(ICON_X), r(ICON_Y), r(RIGHT), r(bl.RESOURCE)]
        held = o.r32(GLOBAL_BLOCK)
        v.append(self.blocks.index(held) if held in self.blocks else (-1 if held == 0 else 99))
        v.append(len(self.nodes))
        for node, block in zip(self.nodes, self.blocks):
            v += [r(node + 0x13c), sb(o.read(node + 0x128, 1)[0]), r(node + 0x130), r(block + 0x4bc), int(o.r32(block + 0x4ac) != 0)]
        return v

    def check(self, what):
        out = (I32 * 400)()
        n = self.probe.probe_pk_dump(out)
        got, want = list(out[:n]), self.orig_pb()
        if got != want:
            k = next((i for i in range(min(len(got), len(want))) if got[i] != want[i]), min(len(got), len(want)))
            self.fail(f'{what}: the pilots for hire differ at {k} of {len(got)}/{len(want)}: port {got[max(0, k - 5):k + 5]}, '
                      f'original {want[max(0, k - 5):k + 5]}')
        super().check(what)

    # --- the calls ---
    def event(self, k, typ, x, y, key=0):
        o = self.o
        self.last_event = (k, typ, x, y, key)
        ev = o.alloc(0x28)
        o.write(ev, bytes(0x28))
        o.u32(ev, typ), o.u32(ev + 0x14, u(x)), o.u32(ev + 0x18, u(y))
        o.write(ev + 0xe, bytes([key]))
        o.call(PB_EVENT, ecx=self.blocks[k], stack_args=(ev,))
        self.probe.probe_pk_event(k, typ, x, y, key)
        self.seen['events'] += 1
        self.check(f'event {self.last_event}')

    def draw(self, k, row):
        self.o.call(PB_DRAW, ecx=self.blocks[k], stack_args=(row,))
        self.probe.probe_pk_draw(k, row)
        self.seen['draws'] += 1
        self.check(f'draw {k} at row {row}')

    def callback(self, k, bought, price):
        o = self.o
        o.u32(self.purchase_dlg + 0x4f0, u(price))
        o.u32(GLOBAL_BLOCK, self.blocks[k])
        self.stubbing = True
        try:
            o.call(PB_CALLBACK, stack_args=(bought, 0))
        finally:
            self.stubbing = False
        self.probe.probe_pk_callback(k, bought, price)
        self.seen['callbacks'] += 1
        self.check(f'callback {k} bought {bought}')

    def state(self, k, what, value):
        o = self.o
        if what == 0:
            o.write(self.nodes[k] + 0x128, bytes([value & 0xff]))
        elif what == 1:
            o.u32(self.nodes[k] + 0x130, u(value))
        elif what == 2:
            o.u32(self.nodes[k] + 0x13c, u(value))
        else:
            o.u32(self.nodes[k] + 0x12c, u(value))
        self.probe.probe_pk_state(k, what, value)

    def corner_blocks(self):
        return self.blocks

    def descriptions(self):
        return [self.o.r32(a + 0x138) for a in self.nodes]

    def corner_ready(self, n):
        pass

    def corner_more(self, rnd, n):
        for rank, wounds in ((x, 3) for x in (4, 7, -1)):
            self.state(n, 3, rank), self.state(n, 0, wounds)
            self.draw(n, n)
        self.state(n, 3, 2), self.state(n, 0, -1)
        self.draw(n, n)

    def purchase_init(self, o_):
        self.seen['buys'] += 1
        return super().purchase_init(o_)

    def point(self, r, k):
        x = r.choice([r.randrange(-4, LIST_W + 4), r.randrange(0, LIST_W), r.randrange(0, 0x40)])
        y = k * ROW_H + r.choice([r.randrange(-4, ROW_H + 4), r.randrange(0, ROW_H), r.randrange(0, 0x20)])
        return x, y

    def far_point(self, r):
        return r.choice([(r.randrange(-4, 0xc0), r.randrange(-4, 0x118)), (r.randrange(0, 0xb8), r.randrange(0, 0x110)),
                         (r.randrange(0xe, 0xc0), r.randrange(0, 0x118)), (r.randrange(0xc2, 0x1a0), r.randrange(0, 0x140))])

    def gesture(self, r):
        k = r.randrange(len(self.blocks))
        x, y = self.point(r, k)
        self.event(k, r.choice([1, 3]), x, y)
        self.seen['presses'] += 1
        for _ in range(r.choice([0, 1, 2, 3])):
            x, y = self.far_point(r) if r.random() < 0.6 else self.point(r, k)
            self.event(k if r.random() < 0.8 else r.randrange(len(self.blocks)), 7, x, y, r.choice([0, 0, 0, 1]))
            self.seen['moves'] += 1
        if r.random() < 0.9:
            x, y = self.far_point(r) if r.random() < 0.7 else self.point(r, k)
            self.event(r.choice([k, k, r.randrange(len(self.blocks))]), r.choice([4, 6, 4]), x, y)
            self.seen['drops'] += 1

    def run(self, r, rnd):
        self.build(r)
        self.check(f'round {rnd}: built')
        for step in range(r.randrange(20, 50)):
            roll = r.random()
            n = len(self.blocks)
            k = r.randrange(n)
            if roll < 0.08:
                self.set_current(r)
            elif roll < 0.16:
                self.state(k, 0, r.randrange(0, 8))
            elif roll < 0.22:
                self.state(k, 1, r.choice([0, 50, 400, 2999, 5000]))
            elif roll < 0.26:
                self.state(k, 2, r.choice([0, 0, 1, 2]))
            elif roll < 0.38:
                self.draw(k, r.randrange(0, n))
            elif roll < 0.48:
                self.callback(k, r.choice([0, 1, 1]), r.randrange(0, 900))
            elif roll < 0.54:
                held = self.o.r32(LEFT) != 0 or self.o.r32(RIGHT) != 0  # a key goes on to the pane, whose own routine is tested apart
                self.event(k, r.choice([7, 7, 2, 5] + ([8, 9] if held else [])), *self.point(r, k), r.choice([0, 0, 1]))
            else:
                self.gesture(r)
        self.compare_heap(self.lheap, 'logisticsHeap', f'round {rnd}: the end')
        self.seen['heaps'] += 1
        self.corners(rnd)
        self.seen['rounds'] += 1


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 10
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 256)
    t = PB()
    try:
        for rnd in range(rounds):
            t.run(r, rnd)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the pilots for hire in the purchase screen, {rounds} rounds ({s["events"]} events, {s["presses"]} presses, '
                 f'{s["moves"]} moves, {s["drops"]} drops, {s["draws"]} redraws, {s["callbacks"]} callbacks, {s["buys"]} buy dialogs, '
                 f'{s["denied"]} too-poor dialogs, {s["described"]} descriptions, {s["corners"]} rounds of corners, {s["ports"]} port compares, '
                 f'{s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
