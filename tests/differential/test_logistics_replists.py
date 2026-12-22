"""The mech lab's vehicle repair blocks and the repair screen's lists (logistics\\mrblock.cpp and logrep.cpp, docs/logistics.md, L22):
VehicleRepairBlock::init, drawBackground, drawDamageDiagram and setBar, and RepairScreen::selectMech, selectVehicle, addMechToList,
addVehicleToList, removeMechFromList and removeVehicleFromList against the original x86 running the real functions, on
test_logistics_repair.py's world, where every vehicle also has a real repair block made by the original's init, an inventory of
weapons (hit and whole) and armor on its five sides.

    python3 -I tests/differential/test_logistics_replists.py [rounds] [seed]

Each round draws the vehicle blocks whole (at a row, or on a port of their own), their damage diagram and their bar, selects mechs
and vehicles, and adds to and removes from the lists, with armor, hits and the selection changed between the calls. After each: the
blocks' rows, places and depths, the selection, the pane's port and scroll, the vehicles' inventories, the lab pane's and the ports'
pixels and the logistics heap.

Left out: a vehicle with no armor on a side other than the fifth (the original divides by zero and the x87 gives a NaN; the port's
double does the same) is drawn only through the whole-bar compare, not on its own.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_invblock as bl  # noqa: E402
import test_logistics_invblock2 as l17  # noqa: E402
import test_logistics_repair as l19  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_widgets import Fail, u  # noqa: E402
import test_widgets as tw  # noqa: E402

I32, S = ctypes.c_int32, ctypes.c_char_p
PI32 = ctypes.POINTER(I32)
VBLOCK_VTABLE, VBLOCK_INIT = 0x0078351c, 0x0071d4d0
V_DRAW, V_DIAGRAM, V_BAR, V_EVENT = 0x0071df00, 0x0071ddc0, 0x0071e410, 0x0071d530
DRAG = 0x008086c4  # dragging, x, y, selling, grabbed, then the pilot at 0x008086d8
SELECT_MECH, SELECT_VEHICLE = 0x00707650, 0x00707710
ADD_MECH, ADD_VEHICLE, REMOVE_MECH, REMOVE_VEHICLE = 0x007077d0, 0x007079d0, 0x00707cf0, 0x00707fe0
SIGS = {
    'probe_rv_setup': ([], None), 'probe_rv_vehicle': ([I32, I32, I32, I32, S], I32), 'probe_rv_item': ([I32, I32, I32, I32, S, S], None),
    'probe_rv_armor': ([I32] * 4, None), 'probe_rv_hit': ([I32] * 4, None), 'probe_rv_call': ([I32] * 4, None),
    'probe_rv_dump': ([PI32], I32), 'probe_rv_shapes': ([], None), 'probe_rv_event': ([I32] * 5, None), 'probe_rv_drag': ([I32] * 2, None),
    'probe_rv_rect': ([I32, PI32], None), 'probe_rv_brief': ([I32] * 2, None), 'probe_rv_brief_read': ([I32, PI32], None),
    'probe_rv_parent': ([I32] * 2, None), 'probe_rv_held': ([I32] * 5, None), 'probe_rv_slot': ([I32] * 2, None),
    'probe_rv_assign': ([I32] * 2, None), 'probe_rv_no_items': ([I32], None), 'probe_rv_no_mechs': ([I32], None), 'probe_rv_clear_drag': ([], None), 'probe_rv_in_pane': ([I32], None), 'probe_rv_pilot_vehicle': ([I32], I32),
    'probe_ck_no_icon': ([], None), 'probe_pb_parent_events': ([], I32), 'probe_pb_ticker': ([S], None),
}
ADD_CHILD, REMOVE_CHILD, REORDER_VEHICLES = 0x0060f1f0, 0x2c, 0x006fb080
BLOCK_W, BLOCK_H = 0x19a, 0x70
DRAW_SCREEN = 0x007082d0


class L22(l19.L19):
    hooks = [h for h in l19.L19.hooks if h[1] != 2]

    def __init__(self):
        super().__init__()
        p = self.probe
        for at in (bl.ADD_MECH, bl.SELECT_MECH, l17.ADD_VEHICLE, l17.SELECT_VEHICLE):  # the lists' own functions run
            self.o.stubs.pop(at, None)
        for name, (args, res) in SIGS.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        p.probe_rv_setup()
        self.o.u32(0x007ab180, self.fonts_at[0])  # the green and blue fonts the vehicle block writes in
        self.o.u32(0x007ab188, self.fonts_at[1])
        p.probe_br_font()
        art = Path(self.art_dir.name)
        made = random.Random(22)
        for name, w, h in (('lsrupv00', 0x19d, 0x70), ('lsbbkv00', 0x1ab, 0x6f)):
            l19.tga(art / 'logart' / f'{name}.tga', w, h, made)
        l19.tga(art / 'logart' / 'lsrbk00.tga', 0x280, 0x1e0, random.Random(221))
        for name in ('lsciip', 'lsciic'):  # the info block's empty pictures
            l19.tga(art / 'logart' / f'{name}.tga', 0xcf, 0x54, random.Random(name))
        for k in l19.NAMES:
            for prefix, w, h in (('lscflv', 0x78, 0xc), ('vmask', 0x4b, 0x64)):
                l19.tga(art / 'logart' / f'{prefix}{k:02d}.tga', w, h, made)
        self.seen.update(vdraws=0, selects=0, lists=0, events=0, drags=0, corners=0, dropped=0, long=0)
        self.vblocks = []
        self.cr = random.Random(2531)  # the corners' own stream
        # off the logistics heap, as the port's: the brief blocks' parent, and a repair block's whose handleEvent (+0x54) logs
        self.brief_parent, self.parent = self.plain_object(), self.plain_object()
        table = self.o.alloc(0x100)
        self.o.write(table, bytes(self.o.read(self.o.r32(self.parent), 0x100)))
        self.o.u32(self.parent, table)
        self.handed = 0
        self.o.stub_import(table + 0x54, self.on_parent, 4)
        self.briefs = []

    def plain_object(self):
        a = self.o.alloc(0x4ec)
        self.o.write(a, bytes(0x4ec))
        self.o.call(tw.OBJ_CTOR, ecx=a)
        self.o.u32(a + 8, self.o.alloc(0x14))  # its frame, which moveTo writes
        return a

    def on_parent(self, o):
        self.handed = self.handed * 16 + o.r32(o.arg(0))
        return 0

    def set_brief(self, v, mode):
        """The vehicle's brief block (+0xc8), shown, in its parent (mode 1) or in none (0)."""
        o = self.o
        while len(self.briefs) <= v:
            self.briefs.append(self.plain_object())
        brief = self.briefs[v]
        if o.r32(brief + 0x474):
            o.call(o.r32(o.r32(self.brief_parent) + REMOVE_CHILD), ecx=self.brief_parent, stack_args=(brief,))
        if mode:
            o.call(ADD_CHILD, ecx=self.brief_parent, stack_args=(brief,))
        o.u32(brief + 0x54, u(-1))
        o.u32(self.vblocks[v][1] + 0xc8, brief)
        self.probe.probe_rv_brief(v, mode)

    def build(self, r):
        super().build(r)
        o, p, lg = self.o, self.probe, self.logistics
        self.vblocks = []
        for t in l19.NAMES:  # the vehicles' shapes are the mechs' tables
            o.u32(lg + 0x570 + 4 * t, o.r32(lg + 0x510 + 4 * t))
        p.probe_rv_shapes()
        shapes = random.Random(65)
        for t in l19.NAMES:  # their body pictures, on the drag icon
            data = l19.lab.shape_table(shapes, 5)
            at = self.o.alloc(len(data))
            o.write(at, data)
            o.u32(lg + 0x65c + 4 * t, at)
            p.probe_lab_shapes(1, t, data, len(data))
        rows = len(self.mechs)
        for vi, a in enumerate(self.vehicles):
            name = r.choice(l19.NAMES)
            speed = r.randrange(0, 60)
            maximum = [r.choice([0, r.randrange(1, 200), r.randrange(1, 40)]) if k == 4 else r.randrange(1, 200) for k in range(5)]
            current = [r.choice([0, m, m // 2, m // 4, r.randrange(0, 256)]) for m in maximum]
            armor = bytes(maximum + current)
            o.u32(a + 0x1c, name), o.write(a + 0xa5, bytes([speed])), o.write(a + 0xab, armor)
            lst = self.heap_alloc(0xc)
            o.u32(a + 0x8c, lst)
            ids = sorted(set(r.sample(range(256), r.randrange(2, 7))), reverse=True)
            tail = 0
            items = []
            for mid in ids:
                if struct.unpack_from('<i', self.masters, mid * 0x84 + 8)[0] in (8, 9) and self.masters[mid * 0x84 + 0x65] in ids:
                    continue
                count = r.choice([1, 1, 2, 3])
                stats = count if r.random() < 0.95 else 0
                hits = bytes(r.choice([0, 0, 0, 1, 2]) for _ in range(stats))
                sids = bytes(r.sample(range(256), stats))
                item = self.heap_alloc(0x48)
                o.write(item, bytes([mid])), o.u32(item + 0x2c, count)
                prev = 0
                for k in range(stats):
                    stat = self.heap_alloc(0x1c)
                    o.write(stat, bytes([sids[k], hits[k]]))
                    if prev:
                        o.u32(prev + 0x18, stat)
                    else:
                        o.u32(item + 0x38, stat)
                    prev = stat
                if tail:
                    o.u32(tail + 0x44, item)
                else:
                    o.u32(lst, item)
                tail = item
                o.u32(lst + 4, o.r32(lst + 4) + 1)
                p.probe_rv_item(vi, mid, count, stats, hits, sids)
                items.append(stats)
            block = self.real_block(l19.R_KIND, 0x4e0, VBLOCK_VTABLE, VBLOCK_INIT, a)
            o.u32(block + 0x4bc, rows + vi)
            o.u32(a + 0xc0, block)
            p.probe_rv_vehicle(vi, rows + vi, name, speed, armor)
            self.vblocks.append((block, a, items))
            self.seen['blocks'] += 1
            self.set_brief(vi, r.choice([0, 1]))
        for k in range(12):  # a brief slot's vehicle: none, or one no block here has (the corners match)
            value = r.choice([-1, -1, 50 + k])
            o.u32(lg + 0x2a4 + 8 * k, u(value))
            p.probe_rv_drag(1, (k << 8) | (value & 0xff))
        o.u32(DRAG + 0x14, 0)
        p.probe_rv_drag(0, -1)
        for k in range(5):
            o.u32(DRAG + 4 * k, 0)
        p.probe_rv_clear_drag()

    def rvcall(self, op, v, a, dest):
        o = self.o
        port = self.dests[dest] if dest >= 0 else 0
        block = self.vblocks[v][0] if v >= 0 else 0
        if op == 0:
            o.call(V_DRAW, ecx=block, stack_args=(a & 0xffffffff, port))
        elif op == 1:
            o.call(V_DIAGRAM, ecx=block, stack_args=(port,))
        elif op == 2:
            o.call(V_BAR, ecx=block, stack_args=(port, a))
        else:
            lab = self.lab
            mech = self.mechs[a] if op in (4, 7, 8) and a >= 0 else 0
            vehicle = self.vblocks[v][1] if op in (5, 6) else (self.vblocks[a][1] if op == 3 and a >= 0 else 0)
            fn = {3: SELECT_VEHICLE, 4: SELECT_MECH, 5: ADD_VEHICLE, 6: REMOVE_VEHICLE, 7: ADD_MECH, 8: REMOVE_MECH}[op]
            o.call(fn, ecx=lab, stack_args=(mech if op in (4, 7, 8) else vehicle,))
        self.last = (op, v, a, dest)
        self.probe.probe_rv_call(op, v, a, dest)

    def vevent(self, v, typ, x, y, key=0):
        o = self.o
        ev = o.alloc(0x28)
        o.write(ev, bytes(0x28))
        o.u32(ev, typ), o.u32(ev + 0x14, u(x)), o.u32(ev + 0x18, u(y))
        o.write(ev + 0xe, bytes([key]))
        self.last = ('event', v, typ, x, y, key)
        o.call(V_EVENT, ecx=self.vblocks[v][0], stack_args=(ev,))
        self.probe.probe_rv_event(v, typ, x, y, key)
        self.seen['events'] += 1

    def orig_rv(self):
        o = self.o
        r = lambda a: s32(o.r32(a))  # noqa: E731
        v = []
        for a in self.mechs:
            b = o.r32(a + 0x244)
            v += [r(b + 0x4bc), r(b + 0x14), r(b + 0x18), r(b + 0x1c), r(b + 0x54)]
        for block, a, _ in self.vblocks:
            v += [r(block + 0x4bc), r(block + 0x14), r(block + 0x18), r(block + 0x1c), r(block + 0x54),
                  self.vehicles.index(o.r32(block + 0x4c0)), int(o.r32(block + 0x4ac) != 0)]
            lst = o.r32(a + 0x8c)
            v.append(r(lst + 4))
            item = o.r32(lst)
            while item:
                v += [o.read(item, 1)[0], r(item + 0x2c)]
                stat = o.r32(item + 0x38)
                while stat:
                    v.append(o.read(stat + 1, 1)[0])
                    stat = o.r32(stat + 0x18)
                v.append(-1)
                item = o.r32(item + 0x44)
        v += [r(DRAG + 4 * k) for k in range(5)]
        pilot = o.r32(DRAG + 0x14)
        v.append(self.pilots.index(pilot) if pilot in self.pilots else (-1 if pilot == 0 else 99))
        v += [r(self.logistics + 0x2a4 + 8 * k) for k in range(12)]
        v.append(r(o.r32(self.logistics + 0x1d0) + 4))
        for a in self.vehicles:
            v += [r(a + 0x74), r(a + 0x78)]
        v += [r(w + 0x8c) for w in self.pilots]
        lab = self.lab
        sm, sv = o.r32(lab + 0x4cc), o.r32(lab + 0x4d0)
        v += [self.mechs.index(sm) if sm in self.mechs else (-1 if sm == 0 else 99),
              [b[1] for b in self.vblocks].index(sv) if sv in [b[1] for b in self.vblocks] else (-1 if sv == 0 else 99)]
        port = o.r32(o.r32(lab + 0x4c8) + 0x4f4)
        if port:
            w, h, _ = self.orig_pixels(port)
            v += [w, h]
        else:
            v += [-1, -1]
        return v

    def check(self, what):
        o, p = self.o, self.probe
        out = (I32 * 40000)()
        n = p.probe_rv_dump(out)
        got, want = list(out[:n]), self.orig_rv()
        got = got[:-1]  # the scroll offset is only the port's
        if got != want:
            k = next((i for i in range(min(len(got), len(want))) if got[i] != want[i]), min(len(got), len(want)))
            self.fail(f'{what} (last call {getattr(self, "last", None)}): the vehicle blocks\' state differs at {k} of {len(got)}/{len(want)}: port {got[max(0, k - 6):k + 6]}, '
                      f'original {want[max(0, k - 6):k + 6]}')
        for i, (block, a, _) in enumerate(self.vblocks):
            brief = self.o.r32(a + 0xc8)
            p.probe_rv_brief_read(i, out)
            got = list(out[:3])
            want = [int(o.r32(brief + 0x474) != 0), s32(o.r32(brief + 0x54)), int(o.r32(block + 0x474) != 0)]
            if got != want:
                self.fail(f'{what} (last call {getattr(self, "last", None)}): vehicle {i}: the brief block\'s parent and showing, the block\'s parent: '
                          f'port {got}, original {want}')
        for i, w in enumerate(self.pilots):
            at = o.r32(o.r32(w + 0x128) + 0x4d4)
            got, want = p.probe_rv_pilot_vehicle(i), self.vehicles.index(at) if at in self.vehicles else (-1 if at == 0 else 99)
            if got != want:
                self.fail(f'{what} (last call {getattr(self, "last", None)}): pilot {i}\'s vehicle: port {got}, original {want}')
        super().check(what)

    def current(self, which):
        self.o.u32(self.logistics + 0x4b4, self.purchase if which == 0 else self.lab)
        self.probe.probe_ivs_set(0, which)

    def set_pilot(self, k):
        self.o.u32(DRAG + 0x14, self.pilots[k] if k >= 0 else 0)
        self.probe.probe_rv_drag(0, k)

    def hold_mouse(self, v, dragging, selling, grabbed, hold):
        o = self.o
        o.u32(DRAG, u(dragging)), o.u32(DRAG + 0xc, selling), o.u32(DRAG + 0x10, u(grabbed))
        o.u32(o.r32(tw.APPLICATION) + 0xaa0, self.vblocks[v][0] if hold else 0)
        self.probe.probe_rv_held(v, dragging, selling, grabbed, int(hold))

    def ready(self, v):
        """The vehicle in the lab's list and selected."""
        o = self.o
        a = self.vblocks[v][1]
        if o.r32(a + 0x74) == 0:
            o.u32(a + 0x74, 1)
            o.call(REORDER_VEHICLES, ecx=self.logistics)
            self.probe.probe_rv_assign(v, 1)
            self.rvcall(5, v, 0, -1)
        if o.r32(self.lab + 0x4d0) != a:
            self.rvcall(3, 0, v, -1)

    def in_pane(self, v):
        """The vehicle's block a child of the lab's pane, as the lab screen has it."""
        o = self.o
        if o.r32(self.vblocks[v][0] + 0x474) == 0:
            o.call(ADD_CHILD, ecx=o.r32(self.lab + 0x4c8), stack_args=(self.vblocks[v][0],))
            self.probe.probe_rv_in_pane(v)

    def place(self, a):
        o = self.o
        return tuple(s32(o.call(o.r32(o.r32(a) + slot), ecx=a)) for slot in (0x38, 0x3c))

    def corner_event(self, v, typ, x, y, key=0):
        self.vevent(v, typ, x, y, key)
        self.check('corners')

    def corners(self):
        """handleEvent's cases the clicks don't reach for certain, on one vehicle, at the round's end."""
        o, p, x = self.o, self.probe, self.cr
        v = x.randrange(len(self.vblocks))
        block, a, _ = self.vblocks[v]
        gx, gy = self.place(block)
        spot = lambda: (gx + x.randrange(0, BLOCK_W), gy + x.randrange(0, BLOCK_H))  # noqa: E731
        o.write(self.ticker + 0x4bc, b'-\0')  # so a text the block sets again shows
        p.probe_pb_ticker(b'-')
        self.hold_mouse(v, 0, 0, 0, False)
        self.current(0)
        self.corner_event(v, 7, *spot())
        self.current(1)
        self.corner_event(v, 7, *spot(), x.choice([1, 0x20, 0x41]))
        for typ in (0, 2, 5, 8, 10):
            self.corner_event(v, typ, *spot())
        was = o.r32(block + 0x474)
        for on, address in ((0, 0), (1, self.parent)):
            o.u32(block + 0x474, address)
            p.probe_rv_parent(v, on)
            for typ, dragging, selling in ((8, 0, 0), (9, 0, 0), (8, 0, 1), (9, 0, 1), (8, -1, 0), (9, -1, 0), (5, 0, 0), (7, 0, 0)):
                self.hold_mouse(v, dragging, selling, 0, False)
                self.corner_event(v, typ, *spot())
                got, want, self.handed = p.probe_pb_parent_events(), self.handed, 0
                if got != want:
                    self.fail(f'corners: type {typ}, dragging {dragging} selling {selling}: the parent got {got:x}, the original\'s {want:x}')
        o.u32(block + 0x474, was)
        p.probe_rv_parent(v, 2)
        self.hold_mouse(v, 0, 0, 0, False)
        # presses: another vehicle or none selected, a drag on already, each side of the block's edges
        self.ready(v)
        self.rvcall(3, 0, -1, -1)
        self.corner_event(v, x.choice([1, 3]), *spot())
        gx, gy = self.place(block)
        for typ, dragging, selling in ((1, 0, 1), (1, -1, 0), (3, -1, 0)):
            self.hold_mouse(v, dragging, selling, 0, False)
            self.corner_event(v, typ, *spot())
        self.hold_mouse(v, 0, 0, 0, False)
        for px, py in ((gx - 1, gy + 0x20), (gx, gy + 0x20), (gx + 0x20, gy - 1), (gx + 0x20, gy), (gx + BLOCK_W, gy + 0x20),
                       (gx + BLOCK_W + 1, gy + 0x20), (gx + 0x20, gy + BLOCK_H), (gx + 0x20, gy + BLOCK_H + 1)):
            self.corner_event(v, 1, px, py)
            self.corner_event(v, 6, -3, -3)  # the right button let go in a left drag: nothing
            self.corner_event(v, 7, gx + 5, gy + 5)
            self.corner_event(v, 4, -3, -3)
        # the vehicle dropped on each side of the inventory pane's edges, and by the right button anywhere
        pane = o.r32(self.lab + 0x4c4)
        left, top = self.place(pane)
        right, low = left + bl.inv.INV_W - 0xd, top + bl.inv.INV_H
        edges = ((left, top + 0x20), (left + 1, top + 0x20), (left + 0x20, top), (left + 0x20, top + 1), (right - 1, top + 0x20),
                 (right, top + 0x20), (left + 0x20, low - 1), (left + 0x20, low))
        for n, (px, py) in enumerate(edges + ((-3, -3),)):
            self.ready(v)
            row = s32(o.r32(block + 0x4bc)) - s32(o.r32(o.r32(self.logistics + 0x1cc) + 4))
            for k in range(12):
                value = x.choice([-1, 0, 1, row, row + 1, 50 + k])
                o.u32(self.logistics + 0x2a4 + 8 * k, u(value))
                p.probe_rv_slot(k, value)
            self.set_brief(v, n % 2)
            if n % 3 != 1:
                self.in_pane(v)
            gx, gy = self.place(block)
            down = 1 if n < len(edges) else 3
            self.corner_event(v, down, gx + 0x20, gy + 0x20)
            if n in (3, 8):
                o.u32(self.logistics + 0x189c, 0)  # the mouse grabbed with no drag icon
                p.probe_ck_no_icon()
            if n == 8:
                self.corner_event(v, 4, px, py)  # the left button let go in a right drag: nothing
            self.corner_event(v, 4 if down == 1 else 6, px, py)
            self.seen['dropped'] += int(o.r32(a + 0x74) == 0)
        # a vehicle not selected, dropped
        self.ready(v)
        gx, gy = self.place(block)
        self.corner_event(v, 3, gx + 0x20, gy + 0x20)
        others = [i for i in range(len(self.vblocks)) if i != v]
        if others:
            self.rvcall(3, 0, x.choice(others), -1)
        else:
            o.u32(self.lab + 0x4d0, 0)
            self.probe.probe_rv_unselect()
        self.corner_event(v, 6, -3, -3)
        # let go with nothing grabbed, then a pilot held over the block, dropped on each side of the pane's edges
        self.ready(v)
        self.hold_mouse(v, 0, 1, 0, False)
        self.corner_event(v, 6, *spot())
        for typ, px, py in [(4, *at) for at in edges] + [(6, -3, -3), (4, -3, -3)]:
            if x.random() < 0.5:  # with the drag icon a press makes
                self.corner_event(v, 1, *(k + 0x20 for k in self.place(block)))
            self.set_pilot(x.randrange(len(self.pilots)))
            self.hold_mouse(v, -1 if typ == 4 else 0, 0, 0, True)
            self.corner_event(v, typ, px, py)
        self.set_pilot(-1)
        self.hold_mouse(v, -1, 0, 0, True)
        self.corner_event(v, 4, -3, -3)  # nobody held, off the pane
        self.hold_mouse(v, 0, 0, 0, False)
        self.screen_corners(v)
        # a vehicle with no weapons
        o.u32(o.r32(a + 0x8c), 0)
        p.probe_rv_no_items(v)
        self.rvcall(2, v, 5, 0)
        self.check('corners: no weapons')
        self.seen['corners'] += 1

    def set_mode(self, mode):
        self.o.u32(self.logistics + 0x490, mode)
        self.probe.probe_ivs_set(1, mode)

    def draw_screen(self, i, block):
        """The screen's drawBackground, mech i selected (-1 none); without its repair block when block is 0."""
        o = self.o
        kept = o.r32(self.mechs[i] + 0x244) if i >= 0 else 0
        if i >= 0 and not block:
            o.u32(self.mechs[i] + 0x244, 0)
        o.call(DRAW_SCREEN, ecx=self.lab)
        if i >= 0 and not block:
            o.u32(self.mechs[i] + 0x244, kept)
        self.last = ('drawBackground', i, block)
        self.probe.probe_rv_call(9, -1, -1 if block else i, -1)

    def screen_corners(self, v):
        """RepairScreen's own: the selection in the pilots' and the components' modes, drawBackground with a mech selected, and the
        vehicle's removal with no mechs."""
        o, p, x = self.o, self.probe, self.cr
        i = x.randrange(len(self.mechs)) if self.mechs else -1
        calls = ((3, v), (4, i), (3, -1), (4, -1))
        for mode, op, order in ((1, 9, calls), (2, 10, calls), (1, 9, calls[::-1]), (2, 10, calls[::-1]), (1, 9, calls), (3, 0, calls), (0, 0, calls)):
            for call, pick in order:
                self.set_mode(mode)
                self.rvcall(call, 0, pick, -1)
                if op:
                    self.model(op, 0)
                self.check(f'corners: mode {mode}')
        self.draw_screen(-1, 1)
        self.check('corners: the background, no mech selected')
        if i >= 0:
            self.rvcall(4, 0, i, -1)
            for odd in (0, 1):  # its armor and structure whole, then one point off: the repair button changes
                for off in [0x100 + 2 * k for k in range(8)] + [0xc9 + 2 * k for k in range(11)]:
                    value = o.read(self.mechs[i] + off, 1)[0]
                    if off == 0x100:
                        value ^= odd
                    o.write(self.mechs[i] + off + 1, bytes([value]))
                    p.probe_l19_part(i, off + 1, value)
                for block in (0, 1):
                    self.draw_screen(i, block)
                    self.check(f'corners: the background, a mech selected, off {odd}, its block {block}')
        self.long_lists(v, i)
        mechs = o.r32(self.logistics + 0x1cc)
        kept = bytes(o.read(mechs, 8))
        o.write(mechs, bytes(8))
        p.probe_rv_no_mechs(1)
        self.rvcall(6, v, 0, -1)
        self.check('corners: a vehicle removed, no mechs')
        o.write(mechs, kept)
        p.probe_rv_no_mechs(0)

    def long_lists(self, v, i):
        """Each list change with 4 units, which fit the pane (0x1cc high), and with 5, which don't: the lists' counts raised."""
        o, p = self.o, self.probe
        at = [o.r32(self.logistics + off) + 4 for off in (0x1cc, 0x1d0)]
        mechs, vehicles = (o.r32(a) for a in at)
        for total in (4, 5):
            for op in (5, 7, 6, 8):
                if op in (7, 8) and i < 0:
                    continue
                o.u32(at[0], total - min(vehicles, 2)), o.u32(at[1], min(vehicles, 2))
                p.probe_l17_counts(total - min(vehicles, 2), min(vehicles, 2))
                self.rvcall(op, v if op in (5, 6) else -1, 0 if op in (5, 6) else i, -1)
                self.check(f'corners: {total} units in the list')
                self.seen['long'] += int(total > 4)
        o.u32(at[0], mechs), o.u32(at[1], vehicles)
        p.probe_l17_counts(mechs, vehicles)
        self.rvcall(5, v, 0, -1)
        self.check('corners: the lists as they were')

    def events(self, r, nm, nv):
        """A click, a drag and a release, on one vehicle block: the selected one more often, inside its rectangle most of the time."""
        o = self.o
        sv = o.r32(self.lab + 0x4d0)
        mine = [i for i, b in enumerate(self.vblocks) if b[1] == sv]
        v = mine[0] if mine and r.random() < 0.7 else r.randrange(nv)
        rect = (I32 * 4)()
        self.probe.probe_rv_rect(v, rect)
        gx, gy, w, h = rect
        self.current(1 if r.random() < 0.9 else 0)
        if r.random() < 0.5 and self.pilots:
            self.set_pilot(r.randrange(len(self.pilots)))
        down = r.choice([1, 1, 3])
        up = 4 if down == 1 else 6

        def somewhere():
            if r.random() < 0.6:
                return gx + r.randrange(0, w + 1), gy + r.randrange(0, h + 1)
            return r.randrange(-4, 0x290), r.randrange(-4, 0x1f0)
        self.vevent(v, 7, *somewhere())
        self.vevent(v, down, *somewhere())
        for _ in range(r.randrange(0, 3)):
            self.vevent(v, 7, *somewhere())
            self.check('inside a drag')
        self.vevent(v, r.choice([up, up, 4, 6]), *somewhere())
        self.seen['drags'] += 1

    def run(self, r, rnd):
        self.build(r)
        self.dests = []
        for _ in range(2):
            self.new_dest(r, r.choice([0x19a, 0x1b0]), r.choice([0x70, 0x80]))
        self.check(f'round {rnd}: built')
        nm, nv = len(self.mechs), len(self.vblocks)
        for step in range(r.randrange(25, 50)):
            what = f'round {rnd} step {step}'
            roll = r.random()
            if roll < 0.35 and nv:
                v = r.randrange(nv)
                op = r.choice([0, 0, 0, 1, 2])
                dest = r.choice([-1, 0, 1]) if op else r.choice([-1, 0, 1])
                if op == 0:
                    row = r.choice([-1, nm + v, nm + v, r.randrange(0, 6)])
                    if row < 0 and dest < 0:
                        dest = r.randrange(2)
                    self.rvcall(0, v, row, dest)
                elif op == 1:
                    self.rvcall(1, v, 0, r.randrange(2))
                else:
                    self.rvcall(2, v, r.choice([0, 0x11d, 0x124, 5]), r.randrange(2))
                self.seen['vdraws'] += 1
            elif roll < 0.5:
                op = r.choice([3, 4])
                pick = r.randrange(-1, nv if op == 3 else nm)
                if pick >= 0 or r.random() < 0.5:
                    self.rvcall(op, 0, pick, -1)
                    self.seen['selects'] += 1
            elif roll < 0.62 and nv:
                self.events(r, nm, nv)
            elif roll < 0.8 and (nm or nv):
                op = r.choice([5, 6, 7, 8])
                if op in (5, 6) and nv:
                    self.rvcall(op, r.randrange(nv), 0, -1)
                    self.seen['lists'] += 1
                elif op in (7, 8) and nm:
                    self.rvcall(op, -1, r.randrange(nm), -1)
                    self.seen['lists'] += 1
            elif roll < 0.9 and nv:
                v = r.randrange(nv)
                side = r.randrange(5)
                maximum = r.choice([0, r.randrange(1, 200)]) if side == 4 else r.randrange(1, 200)
                value = r.choice([0, maximum, maximum // 2, r.randrange(0, 256)])
                self.o.write(self.vblocks[v][1] + 0xab + side, bytes([maximum]))
                self.o.write(self.vblocks[v][1] + 0xb0 + side, bytes([value]))
                self.probe.probe_rv_armor(v, side, value, maximum)
            elif nv:
                v = r.randrange(nv)
                stats = self.vblocks[v][2]
                live = [i for i, n in enumerate(stats) if n]
                if live:
                    i = r.choice(live)
                    k = r.randrange(stats[i])
                    hit = r.choice([0, 1, 2])
                    item = self.o.r32(self.o.r32(self.vblocks[v][1] + 0x8c))
                    for _ in range(i):
                        item = self.o.r32(item + 0x44)
                    stat = self.o.r32(item + 0x38)
                    for _ in range(k):
                        stat = self.o.r32(stat + 0x18)
                    self.o.write(stat + 1, bytes([hit]))
                    self.probe.probe_rv_hit(v, i, k, hit)
            self.check(what)
        self.corners()
        self.seen['rounds'] += 1


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 10
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 253)
    t = L22()
    try:
        for rnd in range(rounds):
            t.run(r, rnd)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the vehicle repair blocks and the repair lists, {rounds} rounds ({s["vdraws"]} draws, {s["selects"]} selects, '
                 f'{s["lists"]} list changes, {s["events"]} events in {s["drags"]} clicks, {s["corners"]} rounds of corners with {s["dropped"]} drops on the pane and {s["long"]} changes to lists longer than it, {s["blocks"]} blocks, {s["ports"]} port compares, {s["screens"]} screen compares, '
                 f'{s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
