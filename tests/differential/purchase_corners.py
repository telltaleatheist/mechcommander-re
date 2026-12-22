"""The events the random gestures of test_logistics_compblock.py and test_logistics_purblocks.py leave out, at each round's end, on
the component and pilot purchase blocks (0x00725050, 0x00725d20), as test_logistics_purblock.py's own do for the mechs' and vehicles'.
The class using it gives KIND (the probe's number for its blocks), LEFT and RIGHT (its drag globals), DESTROY,
DTOR, corner_blocks(), descriptions() and event().
"""
import ctypes
import random

import test_logistics_invscreen as inv
import test_widgets as tw
from heaps import s32

I32 = ctypes.c_int32
BLOCK_W, BLOCK_H = 0x19a, 0x70
TEXTS = ('%fc4A short text', '%fc4Armor and speed and some more words to wrap around the pane', '%fc4X')
SIGS = {
    'probe_ck_parent': ([I32] * 3, None), 'probe_ck_destroy': ([I32] * 3, None), 'probe_ck_drag': ([I32] * 3, None),
    'probe_ck_no_icon': ([], None), 'probe_ck_digit': ([I32] * 2, I32),
    'probe_ck_describe': ([I32, I32, ctypes.c_char_p], None),
    'probe_pb_parent_events': ([], I32), 'probe_pb_ticker': ([ctypes.c_char_p], None),
    'probe_pb_fonts': ([], None), 'probe_br_font': ([], None),
}


class Corners:
    def corner_setup(self, seed):
        o, p = self.o, self.probe
        for name, (args, res) in SIGS.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        o.u32(0x007ab180, self.fonts_at[0])
        p.probe_br_font()
        for k in range(30):  # SMUTI's font table, all the green font
            o.u32(0x007aadf8 + 4 * k, self.fonts_at[0])
        p.probe_pb_fonts()
        self.parent = o.alloc(0x4ec)  # off the logistics heap, as the port's
        o.write(self.parent, bytes(0x4ec))
        o.call(tw.OBJ_CTOR, ecx=self.parent)
        table = o.alloc(0x100)  # its own vtable, whose handleEvent (+0x54) logs the events the block hands on
        o.write(table, bytes(o.read(o.r32(self.parent), 0x100)))
        o.u32(self.parent, table)
        self.handed = 0
        o.stub_import(table + 0x54, self.on_parent, 4)
        self.xr = random.Random(seed)  # the corners' own stream: the gestures draw as before
        self.seen.update(corners=0, described=0, iconless=0)

    def on_parent(self, o):
        self.handed = self.handed * 16 + o.r32(o.arg(0))
        return 0

    def set_drag(self, left, right):
        self.o.u32(self.LEFT, left), self.o.u32(self.RIGHT, right)
        self.probe.probe_ck_drag(self.KIND, left, right)

    def release(self, k):
        """Lets go of what a press left held; the right button's release is a purchase"""
        if self.o.r32(self.LEFT) or self.o.r32(self.RIGHT) or self.o.r32(self.logistics + 0x189c):
            self.event(k, 6 if self.o.r32(self.RIGHT) else 4, -3, -3)

    def place(self, a):
        o = self.o
        return tuple(s32(o.call(o.r32(o.r32(a) + slot), ecx=a)) for slot in (0x38, 0x3c))  # its globalX, globalY

    def corners(self, rnd):
        o, p, x = self.o, self.probe, self.xr
        what = f'round {rnd} corners'
        n = x.randrange(len(self.corner_blocks()))
        block = self.corner_blocks()[n]
        self.release(n)
        o.u32(self.logistics + 0x4b4, self.purchase)
        p.probe_ivs_set(0, 0)
        gx, gy = self.place(block)
        spot = lambda: (gx + x.randrange(0, BLOCK_W), gy + x.randrange(0, BLOCK_H))  # noqa: E731
        o.write(self.ticker + 0x4bc, b'-\0')  # so a text the block sets again shows
        p.probe_pb_ticker(b'-')
        self.event(n, 7, *spot(), x.choice([1, 0x20, 0x41]))
        for typ in (0, 2, 5):
            self.event(n, typ, *spot())
        was = o.r32(block + 0x474)
        for on, address in ((0, 0), (1, self.parent)):
            o.u32(block + 0x474, address)
            p.probe_ck_parent(self.KIND, n, on)
            for typ, left, right in ((8, 0, 0), (9, 0, 0), (8, 1, 0), (9, 0, 1), (7, 0, 0)):
                self.set_drag(left, right)
                self.event(n, typ, *spot())
                got, want, self.handed = p.probe_pb_parent_events(), self.handed, 0
                if got != want:
                    self.fail(f'{what}: type {typ}, left {left} right {right}: the parent got {got:x}, the original\'s {want:x}')
        self.set_drag(0, 0)
        o.u32(block + 0x474, was)
        p.probe_ck_parent(self.KIND, n, 2)
        self.corner_ready(n)
        for px, py in ((gx - 1, gy + 0x20), (gx, gy + 0x20), (gx + 0x20, gy - 1), (gx + 0x20, gy), (gx + BLOCK_W, gy + 0x20),
                       (gx + BLOCK_W + 1, gy + 0x20), (gx + 0x20, gy + BLOCK_H), (gx + 0x20, gy + BLOCK_H + 1)):
            self.event(n, x.choice([1, 3]), px, py)
            self.release(n)
        for pane, w, h in ((o.r32(self.purchase + 0x4c4), inv.INV_W, inv.INV_H), (o.r32(self.purchase + 0x4c8), inv.PANE_W, inv.PANE_H)):
            left, top = self.place(pane)
            right, low = left + w - 0xd, top + h  # the scroll strip's left edge
            for px, py in ((left, top + 0x20), (left + 1, top + 0x20), (left + 0x20, top), (left + 0x20, top + 1), (right - 1, top + 0x20),
                           (right, top + 0x20), (left + 0x20, low - 1), (left + 0x20, low)):
                self.event(n, 1, gx + 0x20, gy + 0x20)
                self.event(n, 4, px, py)
        self.event(n, 1, gx + 0x20, gy + 0x20)
        if o.r32(self.logistics + 0x189c):
            o.u32(self.logistics + 0x189c, 0)  # the mouse grabbed with no drag icon
            p.probe_ck_no_icon()
            self.event(n, 4, -3, -3)
            self.seen['iconless'] += 1
        self.corner_more(rnd, n)
        for m, at in enumerate(self.descriptions()):  # the font digit a draw writes: the test's fonts are all one, so no pixel shows it
            got, want = p.probe_ck_digit(self.KIND, m), o.read(at + 3, 1)[0] if at else -1
            if got != want:
                self.fail(f'{what}: description {m}: the font digit is {got}, the original\'s {want}')
        for m, b in enumerate(self.corner_blocks()):  # the block's destroy, again on what it emptied, then its destructor
            for again in range(2):
                o.call(self.DESTROY, ecx=b)
                p.probe_ck_destroy(self.KIND, m, 0)
                self.check(what + f' (block {m} destroyed {again + 1} times)')
        self.compare_heap(self.lheap, 'logisticsHeap', what + ' (destroyed)')
        for m, b in enumerate(self.corner_blocks()):
            free = int(m > 0)  # the first keeps its memory
            o.call(self.DTOR, ecx=b, stack_args=(free,))
            p.probe_ck_destroy(self.KIND, m, 1 + free)
        self.compare_heap(self.lheap, 'logisticsHeap', what + ' (deleted)')
        self.seen['corners'] += 1
