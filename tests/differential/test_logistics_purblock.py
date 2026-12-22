"""The mech purchase block (logistics\\purchase.cpp, docs/logistics.md, L23: MechPurchaseBlock::drawBackground and handleEvent)
against the original x86 running the real functions, on test_logistics_repair.py's world: the purchase screen's pane, the
info picture it copies from (random pixels), three mechs of three variants each (random weight, armor, structure, speed,
battle value, stock, cost, an inventory of weapons, ammo and equipment with names, a description or none) and a real block for
each, made by the original's init.

    python3 -I tests/differential/test_logistics_purblock.py [rounds] [seed]

Each round draws the blocks at rows, changes their stock and state, and sends mouse events (hovers, clicks on the tabs and on
the picture, drags, drops on and off the panes, the double click) with the resource points high or low. After each call: the
purchase pane's and the ports' pixels, the blocks' state, the drag, the sounds and dialogs' calls (logged on both sides), the
ticker and the logistics heap.

Each round ends with the cases the steps leave out (MC1-405): a hover with a key, the event types the block has no case for, those
it takes on to a parent, the lab screen current, presses at the tabs' top edge and just off the block, a press with the four lists
holding 50 units or more, and drops left of the lists, at the blocks' right edge, above the inventory's and on it with
more units in stock than there is room for. Then the blocks are destroyed, twice, and deleted.

What the port stands in for: MechPurchaseCallback (L24b, test_logistics_unitcb.py) is only logged, as are the dialogs' calls.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_invblock as bl  # noqa: E402
import test_logistics_repair as l19  # noqa: E402
import test_widgets as tw  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_logistics_panes import LOBJ_NEW  # noqa: E402
from test_widgets import Fail, u  # noqa: E402

I32, S = ctypes.c_int32, ctypes.c_char_p
PI32 = ctypes.POINTER(I32)
BLOCK_VTABLE, BLOCK_INIT, BLOCK_DRAW, BLOCK_EVENT = 0x00783ca8, 0x00720c90, 0x00721810, 0x00720dd0
DRAG = 0x008086f0
RESOURCE = 0x00808638
MECH_PURCHASE_CALLBACK = 0x0071f670
NAMES = [1, 2, 3, 5]
SIGS = {
    'probe_pb_info': ([I32, I32, S], None), 'probe_pb_variant': ([I32] * 9 + [I32, S, S], None) if False else
    ([I32] * 7 + [S, I32, I32, I32, S, S], None),
    'probe_pb_fonts': ([], None), 'probe_pb_item': ([I32, I32, I32, I32, S], None), 'probe_pb_block': ([I32] * 3, None), 'probe_pb_draw': ([I32] * 2, None),
    'probe_pb_event': ([I32] * 5, None), 'probe_pb_set': ([I32] * 4, None), 'probe_pb_globals': ([I32] * 3, None),
    'probe_pb_dump': ([PI32], I32), 'probe_pb_parent': ([I32, I32], None), 'probe_pb_destroy': ([I32, I32], None),
    'probe_pb_parent_events': ([], I32), 'probe_pb_ticker': ([S], None), 'probe_uc_counts': ([I32] * 4, None), 'probe_pb_rect': ([I32, PI32], None), 'probe_pb_pane_read': ([ctypes.c_char_p, I32], I32),
}
TEXTS = (b'%fc4A short text', b'%fc4Armor and speed and some more words to wrap around the pane', b'%fc4X')
ITEM_NAMES = ('Laser', 'Medium Pulse', 'PPC', 'Gauss', 'Ammo', 'Heat Sink', 'Jump Jet', 'Beagle')


class L23(l19.L19):
    hooks = l19.L19.hooks
    KIND, DRAG, DESTROY, DTOR = 'pb', DRAG, 0x00720d00, 0x00720b00  # the corners' block (test_logistics_purvblock.py has its own)

    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for name, (args, res) in SIGS.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        o.stubs.pop(BLOCK_DRAW, None)  # the screens' set-ups log the block's drawing; here it runs
        # the original's checkMaxUnits is the exe's (it counts the lists, which are short); the callback is only logged
        o.stub_function(bl.SET_CALLBACK, lambda o_: (self.log.extend([32, {bl.MECH_CALLBACK: 1, bl.PILOT_CALLBACK: 2,
                                                                          MECH_PURCHASE_CALLBACK: 5}.get(o_.arg(0), 99), 0, 0,
                                                                          -1, -1, -1]), 0)[1], 4)
        o.u32(0x007ab180, self.fonts_at[0])  # the green font the block writes its lines in
        o.u32(0x007ab188, self.fonts_at[1])
        p.probe_br_font()
        for k in range(30):  # SMUTI's font table, all the green font
            o.u32(0x007aadf8 + 4 * k, self.fonts_at[0])
        p.probe_pb_fonts()
        art = Path(self.art_dir.name)
        made = random.Random(23)
        for name, w, h in (('lspbim01', 0x20, 0x10), ('lspbim02', 0x20, 0x10), ('lspbim03', 0x20, 0x10), ('lspbim04', 0x20, 0x10),
                           ('lspbim05', 0x20, 0x10), ('lspbim06', 0x20, 0x10), ('lspbim07', 0x20, 0x10), ('lspbim08', 0x20, 0x10),
                           ('lspbim09', 0x20, 0x10)):
            l19.tga(art / 'logart' / f'{name}.tga', w, h, made)
        for k in NAMES:
            for prefix, w, h in (('lspflma', 0x76, 0x64), ('lspflmw', 0x76, 0x64), ('lspflmj', 0x70, 0x60), ('lscdsm', 0x2a, 0x1c),
                                 ('lspfdma', 0x76, 0x64), ('lspfdmw', 0x76, 0x64), ('lspfdmj', 0x70, 0x60)):
                l19.tga(art / 'logart' / f'{prefix}{k:02d}.tga', w, h, made)
        self.seen.update(draws=0, pevents=0, clicks=0, nodes=0, corners=0)
        self.nodes = []
        # the cases added by MC1-405 draw from streams of their own (the shared one builds the same worlds as before)
        forms = random.Random(2304)
        rest = [i for i in range(256) if i not in self.four]  # the repair blocks' mechs each need an engine
        picked = forms.sample(rest, 24)
        self.jets, self.plain = picked[:12], picked[12:]
        for i, form in zip(picked, [0xb] * 12 + [6] * 12):  # jump jets and plain weapons
            struct.pack_into('<i', self.masters, i * 0x84 + 8, form)
        o.write(o.r32(l19.MASTER_LIST), bytes(self.masters))
        p.probe_l17_masters(256, bytes(self.masters))
        self.parent = o.alloc(0x4ec)  # off the logistics heap, as the port's
        o.write(self.parent, bytes(0x4ec))
        o.call(tw.OBJ_CTOR, ecx=self.parent)
        table = o.alloc(0x100)  # its own vtable, whose handleEvent (+0x54) logs the events the block hands on
        o.write(table, bytes(o.read(o.r32(self.parent), 0x100)))
        o.u32(self.parent, table)
        self.handed = 0
        o.stub_import(table + 0x54, self.on_parent, 4)
        self.xr = random.Random(2305)

    def build(self, r):
        bl.inv.PANE_W = 0x19a + 0xd  # the whole block and the scroll strip: its item list starts at 0x14a
        super().build(r)
        o, p, lg = self.o, self.probe, self.logistics
        w, h = 0x19a, 0x70
        port, pixels = self.new_port(r, w, h)
        o.u32(self.purchase + 0x4dc, port)
        p.probe_pb_info(w, h, bytes(pixels))
        self.nodes = []
        pool = list(range(256))
        for n in range(3):
            node = o.alloc(0x14)
            o.write(node, bytes(0x14))
            name = r.choice(NAMES)
            for k in range(3):
                rec = self.heap_alloc(0x148)
                tonnage = struct.pack('<f', r.choice([10.0, 25.0, 39.9, 40.0, 55.0, 60.0, 75.0, 80.0, 100.0]))
                armor = struct.pack('<f', r.choice([0.0, 2.0, 2.5, 7.0, 8.0, 12.0, 13.0, 17.0, 18.0, 25.0]))
                internal = bytes(r.choice([0, 3, 8, 12, 20, 35, 60]) for _ in range(8))
                light = self.xr.random()
                if light < 0.3:  # under 0x24 in all, then 0x24 to 0x37: the two lightest classes
                    internal = bytes(self.xr.choice([0, 0, 1, 3] if light < 0.15 else [5, 6]) for _ in range(8))
                stock = r.choice([-1, 0, 0, 1, 5, 30])
                br = r.choice([0, 200, 4000, 9000, 17000, 20000])
                desc = r.choice((b'', b'', TEXTS[0], TEXTS[1], TEXTS[2]))
                cost = r.choice([0, 100, 4000, 30000])
                speed = r.randrange(0, 256)
                label = f'Mech{n}{k}'.encode()
                o.write(rec + 0xc, label.ljust(0x28, b'\0'))
                o.write(rec + 0x38, tonnage), o.u32(rec + 0x3c, name), o.u32(rec + 0x40, cost), o.write(rec + 0x44, bytes([speed]))
                o.write(rec + 0x48, armor), o.write(rec + 0x65, internal), o.u32(rec + 0x130, u(stock)), o.u32(rec + 0x134, br)
                lst = self.heap_alloc(0xc)
                o.u32(rec + 0x13c, lst)
                if desc:
                    o.u32(rec + 0x140, self.heap_text(desc.decode()))
                desc_index = self.xr.randrange(0, 256) if not desc and self.xr.random() < 0.3 else -1  # loaded on the draw
                o.u32(rec + 0x144, u(desc_index))
                o.u32(node + 4 * k, rec)
                p.probe_pb_variant(n, k, struct.unpack('<i', tonnage)[0], name, cost, speed, struct.unpack('<i', armor)[0], internal,
                                   stock, br, desc_index, desc, label)
                tail = 0
                for _ in range(r.randrange(0, 9)):
                    mid = r.choice(pool)
                    count = r.choice([1, 1, 2, 5])
                    if self.xr.random() < 0.15:  # the jump jets' count past the table's 0 to 5
                        count, mid = self.xr.choice([6, 8, 9, 12]), self.xr.choice(self.jets)
                    elif self.xr.random() < 0.15:
                        mid = self.xr.choice(self.plain)
                    text = r.choice(ITEM_NAMES)
                    item = self.heap_alloc(0x48)
                    o.write(item, bytes([mid])), o.write(item + 0xc, text.encode() + b'\0'), o.u32(item + 0x2c, count)
                    if tail:
                        o.u32(tail + 0x44, item)
                    else:
                        o.u32(lst, item)
                    tail = item
                    o.u32(lst + 4, o.r32(lst + 4) + 1)
                    p.probe_pb_item(n, k, mid, count, text.encode())
            state = r.randrange(3)
            row = r.randrange(0, 3)
            block = o.call(LOBJ_NEW, stack_args=(0x4e0,))
            o.call(tw.OBJ_CTOR, ecx=block)
            o.u32(block, BLOCK_VTABLE)
            o.write(block + 0x4bc, bytes(0x4e0 - 0x4bc))
            o.u32(block + 0x4bc, row), o.u32(block + 0x4c8, state)
            o.call(BLOCK_INIT, ecx=block, stack_args=(node,))
            o.u32(node + 0xc, block)
            p.probe_pb_block(n, state, row)
            self.nodes.append((node, block, row))
            self.seen['nodes'] += 1
        o.u32(lg + 0x189c, 0)
        points = r.choice([0, 500, 5000, 100000])
        o.u32(RESOURCE, points)
        for k in range(4):
            o.u32(DRAG + 4 * k, 0)
        p.probe_pb_globals(0, 0, points)
        self.log.clear()
        p.probe_ivs_log((I32 * 4000)(), 4000)

    def orig_pb(self):
        o = self.o
        r = lambda a: s32(o.r32(a))  # noqa: E731
        v = []
        for node, block, _ in self.nodes:
            v += [r(block + 0x4bc), r(block + 0x4c8), r(block + 0x4c4), r(block + 0x14), r(block + 0x18), int(o.r32(block + 0x4cc) != 0),
                  int(o.r32(block + 0x4d0) != 0), int(o.r32(block + 0x4d4) != 0), int(o.r32(block + 0x4d8) != 0),
                  int(o.r32(block + 0x4dc) != 0), r(o.r32(node) + 0x130), r(o.r32(node + 4) + 0x130), r(o.r32(node + 8) + 0x130)]
            v += [int(o.r32(o.r32(node + 4 * k) + 0x140) != 0) for k in range(3)]
        v += [r(DRAG), r(DRAG + 0xc), r(DRAG + 4), r(DRAG + 8), r(RESOURCE)]
        icon = o.r32(self.logistics + 0x189c)
        v.append(int(icon != 0))
        if icon:
            v += [r(icon + 0x14), r(icon + 0x18)]
        return v

    def check(self, what):
        out = (I32 * 4000)()
        n = self.probe.probe_pb_dump(out)
        got, want = list(out[:n]), self.orig_pb()
        if got != want:
            k = next((i for i in range(min(len(got), len(want))) if got[i] != want[i]), min(len(got), len(want)))
            self.fail(f'{what} (last call {getattr(self, "last", None)}): the blocks\' state differs at {k} of {len(got)}/{len(want)}: '
                      f'port {got[max(0, k - 6):k + 6]}, original {want[max(0, k - 6):k + 6]}')
        buf = ctypes.create_string_buffer(0x40000)
        m = self.probe.probe_pb_pane_read(buf, 0x40000)
        _, _, pixels = self.orig_pixels(self.o.r32(self.panes[3] + 0x4f4))
        if buf.raw[:m] != pixels:
            at = next((j for j in range(min(m, len(pixels))) if buf.raw[j] != pixels[j]), None)
            self.fail(f'{what} (last call {getattr(self, "last", None)}): the purchase pane\'s pixels differ at {at}')
        self.seen['ports'] += 1
        super().check(what)

    def pdraw(self, n, row):
        self.o.call(BLOCK_DRAW, ecx=self.nodes[n][1], stack_args=(u(row),))
        self.probe.probe_pb_draw(n, row)
        self.last = ('draw', n, row)

    def pevent(self, n, typ, x, y, key=0):
        o = self.o
        ev = o.alloc(0x28)
        o.write(ev, bytes(0x28))
        o.u32(ev, typ), o.u32(ev + 0x14, u(x)), o.u32(ev + 0x18, u(y))
        o.write(ev + 0xe, bytes([key]))
        self.last = ('event', n, typ, x, y, key)
        o.call(BLOCK_EVENT, ecx=self.nodes[n][1], stack_args=(ev,))
        self.probe.probe_pb_event(n, typ, x, y, key)
        self.seen['pevents'] += 1
        self.seen['sounds'] = self.seen.get('sounds', 0) + self.log.count(20)
        self.seen['dialogs'] = self.seen.get('dialogs', 0) + self.log.count(36)
        self.seen['drags'] = self.seen.get('drags', 0) + int(self.o.r32(self.logistics + 0x189c) != 0)

    def point(self, r, n):
        rect = (I32 * 4)()
        self.probe.probe_pb_rect(n, rect)
        gx, gy, w, h = rect
        if r.random() < 0.3:
            x, y = r.choice([(0x9b, 6), (0xab, 0x10), (0xac, 6), (0xbd, 0x15), (0xbe, 0x10), (0xd0, 0x15), (0x9a, 5), (0xcf, 0x16),
                             (0xd9, 5), (0xe0, 0x69), (0xe1, 0x6a), (0x99, 5), (0x50, 0x50)])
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
            if roll < 0.2:
                self.pdraw(n, r.choice([0, 0, 1, 2, self.nodes[n][2]]))
                self.seen['draws'] += 1
            elif roll < 0.3:
                k = r.randrange(3)
                value = r.choice([-1, 0, 1, 6, 40])
                if self.xr.random() < 0.2:  # more than the units left to buy
                    value = self.xr.choice([50, 60])
                self.o.u32(self.o.r32(self.nodes[n][0] + 4 * k) + 0x130, u(value))
                self.probe.probe_pb_set(n, k, 0, value)
            elif roll < 0.36:
                value = r.randrange(3)
                self.o.u32(self.nodes[n][1] + 0x4c8, value)
                self.probe.probe_pb_set(n, 0, 1, value)
            elif roll < 0.42:
                points = r.choice([0, 50, 500, 5000, 100000])
                self.o.u32(RESOURCE, points)
                self.probe.probe_pb_globals(s32(self.o.r32(DRAG)), s32(self.o.r32(DRAG + 0xc)), points)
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

    def on_parent(self, o):
        self.handed = self.handed * 16 + o.r32(o.arg(0))
        return 0

    def corners(self, rnd):
        """Each round's end: the events the steps above leave out"""
        o, p, x = self.o, self.probe, self.xr
        call = lambda name, *args: getattr(p, f'probe_{self.KIND}_{name}')(*args)  # noqa: E731
        what = f'round {rnd} corners'
        self.release()
        n = x.randrange(3)
        rect = (I32 * 4)()
        call('rect', n, rect)
        gx, gy, w, h = rect
        o.write(self.ticker + 0x4bc, b'-\0')  # so a text the block sets again shows
        p.probe_pb_ticker(b'-')
        self.pevent(n, 7, gx + x.randrange(0, w), gy + x.randrange(0, h), key=x.choice([1, 0x20, 0x41]))
        self.check(what + ' (hover with a key)')
        for typ in (0, 2, 5, 8, 9):
            self.pevent(n, typ, gx + x.randrange(0, w), gy + x.randrange(0, h))
            self.check(what + f' (type {typ})')
        o.u32(self.nodes[n][1] + 0x474, self.parent)
        call('parent', n, 1)
        for typ, dragging, pressed in ((8, 0, 0), (9, 0, 0), (8, 1, 0), (9, 0, 1), (7, 0, 0)):
            self.set_drag(dragging, pressed)
            self.pevent(n, typ, gx + x.randrange(0, w), gy + x.randrange(0, h))
            got, want, self.handed = p.probe_pb_parent_events(), self.handed, 0
            if got != want:
                self.fail(f'{what}: type {typ}, dragging {dragging} pressed {pressed}: the parent got {got:x}, the original\'s {want:x}')
            self.check(what + f' (type {typ} to the parent, dragging {dragging} pressed {pressed})')
        self.set_drag(0, 0)
        o.u32(self.nodes[n][1] + 0x474, 0)
        call('parent', n, 0)
        current = 0 if o.r32(self.logistics + 0x4b4) == self.purchase else 1
        o.u32(self.logistics + 0x4b4, self.lab)
        p.probe_ivs_set(0, 1)
        self.pevent(n, x.choice([1, 3, 4, 7]), gx + x.randrange(0, w), gy + x.randrange(0, h))
        self.check(what + ' (the lab screen current)')
        o.u32(self.logistics + 0x4b4, self.purchase if current == 0 else self.lab)
        p.probe_ivs_set(0, current)
        for px, py in ((gx + x.choice([0x9b, 0xa0, 0xc0, 0xcf]), gy + x.choice([4, 5])), (gx - 1, gy + 0x20), (gx + 0x20, gy - 1),
                       (gx + w + 1, gy + 0x20), (gx + 0x20, gy + h + 1)):
            self.pevent(n, x.choice([1, 3]), px, py)
            self.check(what + f' (pressed at {px - gx},{py - gy})')
            self.release()
        lists = [o.r32(self.logistics + off) for off in (0x1c4, 0x1cc, 0x1c8, 0x1d0)]
        saved = [s32(o.r32(a + 4)) for a in lists]
        full = [0, 0, 0, 0]
        for _ in range(x.choice([50, 51, 60])):
            full[x.randrange(4)] += 1
        for a, c in zip(lists, full):
            o.u32(a + 4, c)
        p.probe_uc_counts(*full)
        self.pevent(n, x.choice([1, 3]), gx + x.randrange(0, w), gy + x.randrange(0, h))
        self.check(what + f' (pressed with {sum(full)} units)')
        for a, c in zip(lists, saved):
            o.u32(a + 4, u(c))
        p.probe_uc_counts(*saved)
        self.release()
        pane = o.r32(o.r32(self.logistics + 0x4e4) + 0x4c4)
        at = [s32(o.call(o.r32(o.r32(pane) + slot), ecx=pane)) for slot in (0x38, 0x3c)]  # its globalX, globalY
        blocks = o.r32(o.r32(self.logistics + 0x4e4) + 0x4c8)
        edge, top = (s32(o.call(o.r32(o.r32(blocks) + slot), ecx=blocks)) for slot in (0x38, 0x3c))
        edge += bl.inv.PANE_W - 0xd  # the scroll strip's left edge
        for px, py, units in ((x.choice([-3, -1, 0]), x.randrange(0, 0x1e0), 5), (at[0] + x.randrange(1, 40), at[1] - x.randrange(0, 2), 5),
                              (at[0] + x.randrange(1, 40), at[1] + 1 + x.randrange(0, 40), 60), (edge, top + 0x20, 5), (edge - 1, top + 0x20, 5)):
            self.stock(n, units)
            self.pevent(n, 7, gx + 0x20, gy + 0x20)
            self.pevent(n, 1, gx + 0x20, gy + 0x20)
            self.pevent(n, 4, px, py)
            self.check(what + f' (dropped at {px},{py} with {units} to buy)')
            self.release()
        for m, (_, block, _) in enumerate(self.nodes):  # the block's destroy, again on what it emptied, then its destructor
            for again in range(2):
                o.call(self.DESTROY, ecx=block)
                call('destroy', m, 0)
                self.check(what + f' (destroyed {again + 1} times)')
        self.compare_heap(self.lheap, 'logisticsHeap', what + ' (destroyed)')
        for m, (_, block, _) in enumerate(self.nodes):
            free = int(m > 0)  # the first keeps its memory
            o.call(self.DTOR, ecx=block, stack_args=(free,))
            call('destroy', m, 1 + free)
        self.compare_heap(self.lheap, 'logisticsHeap', what + ' (deleted)')
        self.seen['corners'] += 1

    def stock(self, n, value):
        for k in range(3):
            self.o.u32(self.o.r32(self.nodes[n][0] + 4 * k) + 0x130, u(value))
            self.probe.probe_pb_set(n, k, 0, value)

    def set_drag(self, dragging, pressed):
        self.o.u32(self.DRAG, dragging)
        self.o.u32(self.DRAG + 0xc, pressed)
        getattr(self.probe, f'probe_{self.KIND}_globals')(dragging, pressed, s32(self.o.r32(RESOURCE)))

    def release(self):
        """Lets go of anything a press left held: the drag, the grab and its icon"""
        if self.o.r32(self.DRAG) or self.o.r32(self.DRAG + 0xc) or self.o.r32(self.logistics + 0x189c):
            self.pevent(0, 6 if self.o.r32(self.DRAG + 0xc) else 4, -3, -3)
            self.check('released')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 10
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 254)
    total = {}
    try:
        for rnd in range(rounds):
            t = L23()  # a fresh world each round: the lists are not freed, the heap would fill
            t.run(r, rnd)
            for k, v in t.seen.items():
                total[k] = total.get(k, 0) + v
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = total
    finish(True, f'OK: the mech purchase blocks, {rounds} rounds ({s["nodes"]} blocks, {s["draws"]} draws, {s["pevents"]} events ({s.get("sounds", 0)} sounds, {s.get("dialogs", 0)} dialogs, {s.get("drags", 0)} with a drag icon) in '
                 f'{s["clicks"]} clicks, {s["corners"]} rounds of corners, {s["ports"]} port compares, {s["screens"]} screen compares, {s["heaps"]} heap compares), '
                 f'against the original')


if __name__ == '__main__':
    main()
