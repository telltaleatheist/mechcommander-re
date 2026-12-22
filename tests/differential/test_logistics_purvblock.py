"""The vehicle purchase block (logistics\\purchase.cpp, docs/logistics.md, L24: VehiclePurchaseBlock::drawBackground and
handleEvent) against the original x86 running the real functions, on test_logistics_repair.py's world: the purchase screen's
info picture it copies from (random pixels), the vehicle pane it draws into, shape tables for the vehicle pictures, three
vehicles (random weight, armor, speed, stock, cost, an inventory of weapons, ammo and equipment with names, a description or
none) and a real block for each, made by the original's init.

    python3 -I tests/differential/test_logistics_purvblock.py [rounds] [seed]

Each round draws the blocks at rows, changes their stock, and sends mouse events (hovers, clicks on the picture and off it,
drags, drops on and off the panes, the double click) with the resource points high or low. After each call: the vehicle pane's
pixels, the blocks' state, the drag, the sounds and dialogs' calls (logged on both sides), the ticker and the logistics heap.

Each round ends with test_logistics_purblock.py's corners (MC1-405).

What the port stands in for: VehiclePurchaseCallback (L24b, test_logistics_unitcb.py) is only logged, as are the dialogs' calls.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_invblock as bl  # noqa: E402
import test_logistics_purblock as pb  # noqa: E402
import test_logistics_brief as br  # noqa: E402
import test_logistics_repair as l19  # noqa: E402
import test_widgets as tw  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_logistics_panes import LOBJ_NEW  # noqa: E402
from test_widgets import Fail, u  # noqa: E402

I32, S = ctypes.c_int32, ctypes.c_char_p
PI32 = ctypes.POINTER(I32)
BLOCK_VTABLE, BLOCK_INIT, BLOCK_DRAW, BLOCK_EVENT = 0x00783ddc, 0x007237f0, 0x00724270, 0x00723aa0
DRAG, GLOBAL_BLOCK = 0x00808704, 0x008086ec
RESOURCE = pb.RESOURCE
VEHICLE_PURCHASE_CALLBACK = 0x0071fa30
NAMES = [1, 2, 3, 5]
SIGS = {
    'probe_pvb_info': ([I32, I32, S, I32, S], None), 'probe_pvb_shapes': ([I32, I32, S, I32], None),
    'probe_pvb_lookaside': ([S], None), 'probe_pvb_vehicle': ([I32] * 6 + [I32, S, S], None),
    'probe_pvb_item': ([I32, I32, I32, S], None), 'probe_pvb_block': ([I32] * 2, None), 'probe_pvb_draw': ([I32] * 2, None),
    'probe_pvb_event': ([I32] * 5, None), 'probe_pvb_set': ([I32] * 3, None), 'probe_pvb_globals': ([I32] * 3, None),
    'probe_pvb_dump': ([PI32], I32), 'probe_pvb_parent': ([I32, I32], None), 'probe_pvb_destroy': ([I32, I32], None), 'probe_pvb_rect': ([I32, PI32], None), 'probe_pvb_port_read': ([ctypes.c_char_p, I32], I32),
}
ITEM_NAMES = pb.ITEM_NAMES
W, H = 0x19a, 0x70


class L24(pb.L23):
    KIND, DRAG, DESTROY, DTOR = 'pvb', DRAG, 0x00723a10, 0x00723760

    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for name, (args, res) in SIGS.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        o.stubs.pop(BLOCK_DRAW, None)
        o.stub_function(bl.SET_CALLBACK, lambda o_: (self.log.extend([32, {bl.MECH_CALLBACK: 1, bl.PILOT_CALLBACK: 2,
                                                                          pb.MECH_PURCHASE_CALLBACK: 5,
                                                                          VEHICLE_PURCHASE_CALLBACK: 6}.get(o_.arg(0), 99), 0, 0,
                                                                          -1, -1, -1]), 0)[1], 4)
        art = Path(self.art_dir.name)
        made = random.Random(24)
        for k in NAMES:
            for prefix in ('lspflv', 'lspfdv'):
                l19.tga(art / 'logart' / f'{prefix}{k:02d}.tga', 0x76, 0x64, made)
        self.seen.update(vdraws=0, vnodes=0)

    def build(self, r):
        super(pb.L23, self).build(r)
        o, p, lg = self.o, self.probe, self.logistics
        port, pixels = self.new_port(r, W, H)
        pane, pane_pixels = self.new_port(r, W, 3 * H)
        o.u32(self.purchase + 0x4e8, port)
        o.u32(self.purchase + 0x4d8, pane)
        p.probe_pvb_info(W, H, bytes(pixels), 3 * H, bytes(pane_pixels))
        table = bytes(r.randrange(256) for _ in range(256))
        a = o.alloc(256)
        o.write(a, table)
        o.write(lg + 0x6e8, table)
        p.probe_pvb_lookaside(table)
        for kind, base in ((0, 0x570), (1, 0x65c)):
            for t in range(35):
                data = br.shape_table(r)
                a = o.alloc(len(data) + 8)
                o.write(a, data)
                o.u32(lg + base + 4 * t, a)
                p.probe_pvb_shapes(kind, t, data, len(data))
        self.nodes = []
        pool = list(range(256))
        for n in range(3):
            node = o.alloc(0xc)
            o.write(node, bytes(0xc))
            name = r.choice(NAMES)
            rec = o.alloc(0x40)
            o.write(rec, bytes(0x40))
            tonnage = struct.pack('<f', r.choice([10.0, 25.0, 39.9, 40.0, 55.0, 60.0, 75.0, 80.0, 100.0]))
            armor = struct.pack('<f', r.choice([0.0, 2.0, 2.5, 7.0, 8.0, 12.0, 13.0, 17.0, 18.0, 25.0]))
            stock = r.choice([-1, 0, 0, 1, 5, 30])
            desc = r.choice((b'', b'', pb.TEXTS[0], pb.TEXTS[1], pb.TEXTS[2]))
            cost = r.choice([0, 100, 4000, 30000])
            speed = r.randrange(0, 256)
            label = f'Vehicle{n}'.encode()
            o.write(rec + 0x10, tonnage), o.u32(rec + 0x14, name), o.u32(rec + 0x1c, cost), o.write(rec + 0x28, bytes([speed]))
            o.write(rec + 0x2c, armor), o.u32(rec + 0x34, u(stock))
            o.u32(rec + 0xc, self.heap_text(label.decode()))
            lst = self.heap_alloc(0xc)
            o.u32(rec + 0x38, lst)
            if desc:
                o.u32(rec + 0x24, self.heap_text(desc.decode()))
            o.u32(node, rec)
            p.probe_pvb_vehicle(n, struct.unpack('<i', tonnage)[0], name, cost, speed, struct.unpack('<i', armor)[0], stock, desc,
                                label)
            tail = 0
            for _ in range(r.randrange(0, 9)):
                mid = r.choice(pool)
                count = r.choice([1, 1, 2, 5])
                text = r.choice(ITEM_NAMES)
                item = self.heap_alloc(0x48)
                o.write(item, bytes([mid])), o.write(item + 0xc, text.encode() + b'\0'), o.u32(item + 0x2c, count)
                if tail:
                    o.u32(tail + 0x44, item)
                else:
                    o.u32(lst, item)
                tail = item
                o.u32(lst + 4, o.r32(lst + 4) + 1)
                p.probe_pvb_item(n, mid, count, text.encode())
            row = r.randrange(0, 3)
            block = o.call(LOBJ_NEW, stack_args=(0x4d4,))
            o.call(tw.OBJ_CTOR, ecx=block)
            o.u32(block, BLOCK_VTABLE)
            o.write(block + 0x4bc, bytes(0x4d4 - 0x4bc))
            o.u32(block + 0x4bc, row)
            o.call(BLOCK_INIT, ecx=block, stack_args=(node,))
            o.u32(node + 4, block)
            p.probe_pvb_block(n, row)
            self.nodes.append((node, block, row))
            self.seen['vnodes'] += 1
        o.u32(lg + 0x189c, 0)
        points = r.choice([0, 500, 5000, 100000])
        o.u32(RESOURCE, points)
        for k in range(4):
            o.u32(DRAG + 4 * k, 0)
        o.u32(GLOBAL_BLOCK, 0)
        p.probe_pvb_globals(0, 0, points)
        self.log.clear()
        p.probe_ivs_log((I32 * 4000)(), 4000)

    def orig_pb(self):
        o = self.o
        r = lambda a: s32(o.r32(a))  # noqa: E731
        v = []
        for node, block, _ in self.nodes:
            d = o.r32(node)
            v += [r(block + 0x4bc), r(block + 0x4c4), r(block + 0x14), r(block + 0x18), int(o.r32(block + 0x4c8) != 0),
                  int(o.r32(block + 0x4cc) != 0), int(o.r32(block + 0x4d0) != 0), r(d + 0x34), int(o.r32(d + 0x24) != 0)]
        v += [r(DRAG), r(DRAG + 0xc), r(DRAG + 4), r(DRAG + 8), r(RESOURCE)]
        held = o.r32(GLOBAL_BLOCK)
        v.append(next((i for i, (_, block, _) in enumerate(self.nodes) if block == held), -1) if held else -1)
        icon = o.r32(self.logistics + 0x189c)
        v.append(int(icon != 0))
        if icon:
            v += [r(icon + 0x14), r(icon + 0x18)]
        return v

    def check(self, what):
        out = (I32 * 4000)()
        n = self.probe.probe_pvb_dump(out)
        got, want = list(out[:n]), self.orig_pb()
        if got != want:
            k = next((i for i in range(min(len(got), len(want))) if got[i] != want[i]), min(len(got), len(want)))
            self.fail(f'{what} (last call {getattr(self, "last", None)}): the blocks\' state differs at {k} of {len(got)}/{len(want)}: '
                      f'port {got[max(0, k - 6):k + 6]}, original {want[max(0, k - 6):k + 6]}')
        buf = ctypes.create_string_buffer(0x40000)
        m = self.probe.probe_pvb_port_read(buf, 0x40000)
        _, _, pixels = self.orig_pixels(self.o.r32(self.purchase + 0x4d8))
        if buf.raw[:m] != pixels:
            at = next((j for j in range(min(m, len(pixels))) if buf.raw[j] != pixels[j]), None)
            self.fail(f'{what} (last call {getattr(self, "last", None)}): the vehicle pane\'s pixels differ at {at} '
                      f'(row {None if at is None else at // W}, column {None if at is None else at % W})')
        self.seen['ports'] += 1
        super(pb.L23, self).check(what)

    def pdraw(self, n, row):
        self.o.call(BLOCK_DRAW, ecx=self.nodes[n][1], stack_args=(u(row),))
        self.probe.probe_pvb_draw(n, row)
        self.last = ('draw', n, row)

    def pevent(self, n, typ, x, y, key=0):
        o = self.o
        ev = o.alloc(0x28)
        o.write(ev, bytes(0x28))
        o.u32(ev, typ), o.u32(ev + 0x14, u(x)), o.u32(ev + 0x18, u(y))
        o.write(ev + 0xe, bytes([key]))
        self.last = ('event', n, typ, x, y, key)
        o.call(BLOCK_EVENT, ecx=self.nodes[n][1], stack_args=(ev,))
        self.probe.probe_pvb_event(n, typ, x, y, key)
        self.seen['pevents'] += 1
        self.seen['sounds'] = self.seen.get('sounds', 0) + self.log.count(20)
        self.seen['dialogs'] = self.seen.get('dialogs', 0) + self.log.count(36)
        self.seen['drags'] = self.seen.get('drags', 0) + int(self.o.r32(self.logistics + 0x189c) != 0)

    def point(self, r, n):
        rect = (I32 * 4)()
        self.probe.probe_pvb_rect(n, rect)
        gx, gy, w, h = rect
        if r.random() < 0.3:
            x, y = r.choice([(0x94, 5), (0x93, 6), (0xc9, 0x15), (0xca, 0x15), (0xc9, 0x16), (0xa0, 4), (0x94, 0x15), (0xc0, 0x10),
                             (0xe0, 0x69), (0xe1, 0x6a), (0x50, 0x50), (0, 0)])
            return gx + x, gy + y
        if r.random() < 0.7:
            return gx + r.randrange(0, w + 1), gy + r.randrange(0, h + 1)
        return r.randrange(-4, 0x290), r.randrange(-4, 0x1f0)

    def run(self, r, rnd):
        self.build(r)
        self.check(f'round {rnd}: built')
        for step in range(r.randrange(25, 50)):
            what = f'round {rnd} step {step}'
            roll = r.random()
            n = r.randrange(3)
            if roll < 0.25:
                self.pdraw(n, r.choice([0, 0, 1, 2, self.nodes[n][2]]))
                self.seen['vdraws'] += 1
            elif roll < 0.35:
                value = r.choice([-1, 0, 1, 6, 40])
                self.o.u32(self.o.r32(self.nodes[n][0]) + 0x34, u(value))
                self.probe.probe_pvb_set(n, 0, value)
            elif roll < 0.42:
                points = r.choice([0, 50, 500, 5000, 100000])
                self.o.u32(RESOURCE, points)
                self.probe.probe_pvb_globals(s32(self.o.r32(DRAG)), s32(self.o.r32(DRAG + 0xc)), points)
            elif roll < 0.55:
                self.pevent(n, 7, *self.point(r, n))
            else:
                down = r.choice([1, 1, 3])
                up = 4 if down == 1 else 6
                self.pevent(n, 7, *self.point(r, n))
                self.pevent(n, down, *self.point(r, n))
                self.check(what + ' (pressed)')
                for _ in range(r.randrange(0, 3)):
                    self.pevent(n, 7, *self.point(r, n))
                    self.check(what + ' (dragged)')
                self.pevent(n, r.choice([up, up, 4, 6]), *self.point(r, n))
                self.seen['clicks'] += 1
            self.check(what)
        self.corners(rnd)

    def stock(self, n, value):
        self.o.u32(self.o.r32(self.nodes[n][0]) + 0x34, u(value))
        self.probe.probe_pvb_set(n, 0, value)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 10
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 255)
    total = {}
    try:
        for rnd in range(rounds):
            t = L24()
            t.run(r, rnd)
            for k, v in t.seen.items():
                total[k] = total.get(k, 0) + v
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = total
    finish(True, f'OK: the vehicle purchase blocks, {rounds} rounds ({s["vnodes"]} blocks, {s["vdraws"]} draws, {s["pevents"]} events '
                 f'({s.get("sounds", 0)} sounds, {s.get("dialogs", 0)} dialogs, {s.get("drags", 0)} with a drag icon) in '
                 f'{s["clicks"]} clicks, {s["corners"]} rounds of corners, {s["ports"]} port compares, {s["screens"]} screen compares, {s["heaps"]} heap compares), '
                 f'against the original')


if __name__ == '__main__':
    main()
