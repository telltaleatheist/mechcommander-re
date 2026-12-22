"""The mech lab's inventory screen (logistics\\logscrn.cpp, docs/logistics.md, L18): LogInvScreen's createVehiclePane,
createPurVehiclePane, createMechInvBlock, createVhclInvBlock, createPilotInvBlock, createCompInvBlock, drawBlankInvInfoBlock,
the eight set-ups (mechs, pilots, components and vehicles, each for the inventory and the purchase panes), reIndexComponents and
removePilot against the original x86 running the real functions, on test_logistics_panes.py's heaps.

    python3 -I tests/differential/test_logistics_invscreen.py [rounds] [seed]

Each round builds a world on both sides: a purchase and a lab screen (with their inventory pane and list pane), the mech, vehicle
and pilot lists with their blocks, the component lists with their purchase and inventory blocks, the purchase lists (mechs with
three variants, vehicles, pilots hired or not), and the four pictures of the empty info block. The blocks are plain lObjects (the
real blocks belong to later stories); their drawing routines (MechRepairBlock::drawBackground and the nine others) are stood in for
on both sides and logged with the block's number and the arguments. Then the lists' ports are made as the game makes them, and a
random run of the screen's calls follows. After each: the log, the inventory mode, each pane's display port and children, each
block's parent, place, depth and numbers, every port's pixels, the two screens' pixels and the logistics heap. The corners then
run the same calls on lists longer than their panes, empty ones, and four and five pilots for hire.

Left out: a block, list or port that is missing (the original reads address 0; the port passes it, FIX (A), checked in
gui_logistics_l18_guards under the address sanitizer), and removePilot after a call that left the pane showing another port (the
original frees that port twice).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_panes as tp  # noqa: E402
import test_widgets as tw  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_logistics_panes import LOBJ_NEW, LOBJ_VTABLE, LOBJ_INIT, PANE_NEW, PANE_VTABLE, PANE_INIT0, PANE_INIT5, LPORT_INIT  # noqa: E402
from test_widgets import Fail, u  # noqa: E402
from unicorn.x86_const import UC_X86_REG_ECX  # noqa: E402

I32, P, S = ctypes.c_int32, ctypes.c_void_p, ctypes.c_char_p
PI32 = ctypes.POINTER(I32)
GLOBAL_LOG = 0x00808634
FRAME, WIPE = 0x0060cbe0, 0x0076f7cc
CREATE_VEHICLE_PANE, CREATE_PUR_VEHICLE_PANE, CREATE_MECH_INV, CREATE_VHCL_INV, CREATE_PILOT_INV = (
    0x00708e40, 0x00709040, 0x00709660, 0x00709750, 0x00709840)
BLANK_INFO, CREATE_COMP_INV, SETUP_MECH_INV, SETUP_MECH_PURCHASE, SETUP_PILOT_INV = (
    0x00709950, 0x00709a50, 0x00709b20, 0x00709de0, 0x00709f60)
SETUP_COMP_INV, SETUP_VHCL_INV, SETUP_VEHICLE_PURCHASE, SETUP_PILOT_PURCHASE, REINDEX, SETUP_COMP_PURCHASE, REMOVE_PILOT = (
    0x0070a230, 0x0070a500, 0x0070a7c0, 0x0070a8f0, 0x0070aa20, 0x0070aaa0, 0x0070abc0)
# The stand-ins: address, code, bytes the routine pops, arguments logged, whether the first is the picture's port.
HOOKS = [(0x007191b0, 1, 8), (0x0071df00, 2, 8), (0x00721810, 3, 4), (0x00724270, 4, 4), (0x00725860, 5, 8),
         (0x00726510, 6, 4), (0x006d47d0, 7, 0), (0x006d85b0, 8, 0), (0x006d6080, 9, 0), (0x006da2c0, 10, 0)]
SIGNATURES = {
    'probe_ivs_hooks': ([], None), 'probe_ivs_screens': ([I32] * 6, None), 'probe_ivs_block': ([I32] * 4, I32),
    'probe_ivs_setblock': ([I32] * 3, None), 'probe_ivs_mech': ([I32] * 3, None), 'probe_ivs_vehicle': ([I32] * 3, None),
    'probe_ivs_warrior': ([I32] * 2, None), 'probe_ivs_item': ([I32] * 4, None), 'probe_ivs_purmech': ([I32] * 4, None),
    'probe_ivs_purvehicle': ([I32], None), 'probe_ivs_purpilot': ([I32] * 2, None), 'probe_ivs_blank': ([I32] * 3 + [S], None),
    'probe_ivs_set': ([I32] * 2, None), 'probe_ivs_call': ([I32] * 4, None), 'probe_ivs_dump': ([PI32, I32], I32),
    'probe_ivs_blockfields': ([I32, I32, PI32], I32), 'probe_ivs_pixels': ([I32, P, I32, PI32], I32),
    'probe_ivs_screen_pixels': ([I32, P], I32), 'probe_ivs_log': ([PI32, I32], I32), 'probe_l17_panes': ([I32] * 4, None),
}
SCREEN_W, SCREEN_H, INV_W, INV_H, PANE_W, PANE_H = 0x280, 0x1e0, 0xb8, 0x10d, 0x1aa, 0x1cc  # 0x7064c0, 0x707410
INV_AT, LIST_AT = (8, 0x6b), (0xd3, 0x11)
BLANK = (0xcf, 0x54)  # lsciim, lsciip, lsciic, lsciiv
PIXEL_ROOM = 0x100000
BACKDROPS = ['lsciim', 'lsciip', 'lsciic', 'lsciiv', 'lscdwm', 'lscdwp', 'lscdwc', 'lscdwv']
GENERIC, COMP_INV, COMP_PUR = 0, 1, 2
FIELDS = {3: ((0x4bc, 0), (0x4c0, 1)), 4: ((0x4bc, 0), (0x4c0, 1), (0x4c8, 2)), GENERIC: ((0x4bc, 0), (0x4c0, 1), (0x4c8, 2)), COMP_INV: ((0x4c0, 3), (0x504, 4)), COMP_PUR: ((0x4bc, 5), (0x4c0, 6))}
OPS = ['createVehiclePane', 'createPurVehiclePane', 'createMechInvBlock', 'createVhclInvBlock', 'createPilotInvBlock',
       'drawBlankInvInfoBlock', 'createCompInvBlock', 'setUpMechInv', 'setUpMechPurchase', 'setUpPilotInv', 'setUpCompInv',
       'setUpVhclInv', 'setUpVehiclePurchase', 'setUpPilotPurchase', 'reIndexComponents', 'setUpCompPurchase', 'removePilot']
ADDRS = [CREATE_VEHICLE_PANE, CREATE_PUR_VEHICLE_PANE, CREATE_MECH_INV, CREATE_VHCL_INV, CREATE_PILOT_INV, BLANK_INFO,
         CREATE_COMP_INV, SETUP_MECH_INV, SETUP_MECH_PURCHASE, SETUP_PILOT_INV, SETUP_COMP_INV, SETUP_VHCL_INV,
         SETUP_VEHICLE_PURCHASE, SETUP_PILOT_PURCHASE, REINDEX, SETUP_COMP_PURCHASE, REMOVE_PILOT]


class Inv(tp.Panes):
    hooks = HOOKS
    sizes = {}  # the corners' lists; the rounds' are random

    def __init__(self):
        tp.LOGISTICS_HEAP_SIZE = 0x6000000
        super().__init__()
        o, p = self.o, self.probe
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        lg = o.alloc(0x1908)
        o.write(lg, bytes(0x1908))
        o.u32(lg + 0x23c, self.lheap[0])
        o.u32(GLOBAL_LOG, lg)
        self.logistics = lg
        self.log = []
        self.ids = {}
        self.seen.update(rounds=0, calls=0, blocks=0, ports=0, screens=0, hooks=0, corners=0)
        art = Path(self.art_dir.name)
        made = random.Random(247)
        for name in BACKDROPS:
            w, h = BLANK if name.startswith('lsci') else (0xd, 0x119)
            head = bytearray(18)
            head[1], head[2], head[16] = 1, 1, 8
            struct.pack_into('<HHBhhhh', head, 3, 0, 256, 24, 0, 0, w, h)
            (art / 'logart' / f'{name}.tga').write_bytes(bytes(head) + bytes(made.randrange(256) for _ in range(768 + w * h)))
        for addr, code, pops in self.hooks:
            o.stub_function(addr, self.hook(code), pops)
        p.probe_ivs_hooks()

    def hook(self, code):
        def fn(o_):
            block = self.ids.get(o_.uc.reg_read(UC_X86_REG_ECX), -1)
            self.seen['hooks'] += 1
            if code in (1, 2):
                self.log.extend([code, block, s32(o_.arg(0)), int(o_.arg(1) != 0)])
            elif code == 5:
                self.log.extend([code, block, s32(o_.arg(0)), o_.arg(1) & 0xffffffff])
            elif code in (3, 4, 6):
                self.log.extend([code, block, s32(o_.arg(0))])
            else:
                self.log.extend([code, block])
            return 0
        return fn

    # --- the world, built on both sides in the same order ---
    def size(self, name, drawn):
        return self.sizes.get(name, drawn)

    def lobject(self, size, w, h):
        o = self.o
        a = o.call(LOBJ_NEW, stack_args=(size,))
        o.call(tw.OBJ_CTOR, ecx=a)
        o.u32(a, LOBJ_VTABLE)
        o.write(a + 0x4bc, bytes(size - 0x4bc))
        if s32(o.call(LOBJ_INIT, ecx=a, stack_args=(0, 0, w, h, 0, 0))) != 0:
            raise SystemExit('FAIL: the original could not make an object')
        return a

    def mkblock(self, kind, w, h, size, fields=()):
        a = self.lobject(size, w, h)
        bid = self.probe.probe_ivs_block(kind, w, h, size)
        self.ids[a] = bid
        self.addr.append(a)
        self.kinds.append(kind)
        for what, value in fields:
            self.setb(bid, what, value)
        self.seen['blocks'] += 1
        return bid

    def setb(self, bid, what, value):
        o = self.o
        a = self.addr[bid]
        offsets = {0: 0x4bc, 1: 0x4c0, 2: 0x4c8, 3: 0x4c0, 4: 0x504, 5: 0x4bc, 6: 0x4c0}
        if what == 7:
            byte = o.alloc(4)
            o.write(byte, bytes([value, 0, 0, 0]))
            o.u32(a + 0x590, byte)
        else:
            o.u32(a + offsets[what], u(value))
        self.probe.probe_ivs_setblock(bid, what, value)

    def list_node(self, head, tails, node, next_off):
        o = self.o
        if head in tails:
            o.u32(tails[head] + next_off, node)
        else:
            o.u32(head, node)
        tails[head] = node
        o.u32(head + 4, o.r32(head + 4) + 1)

    def pane(self, w, h):
        o = self.o
        pane = o.call(PANE_NEW, stack_args=(0x508,))
        o.call(tw.OBJ_CTOR, ecx=pane)
        o.u32(pane, PANE_VTABLE)
        o.call(PANE_INIT0, ecx=pane)
        o.call(PANE_INIT5, ecx=pane, stack_args=(w, h, 0, 0, 0))
        return pane

    def place_panes(self):
        for k, pane in enumerate(self.panes):
            x, y = INV_AT if k % 2 == 0 else LIST_AT
            self.o.u32(pane + 0x14, x), self.o.u32(pane + 0x18, y)
        self.probe.probe_l17_panes(*INV_AT, *LIST_AT)

    def new_port(self, r, w, h):
        o = self.o
        pixels = bytes(r.choice([0, 0xff, 0x10, r.randrange(256)]) for _ in range(w * h))
        port = self.new_lport()
        o.call(LPORT_INIT, ecx=port, stack_args=(w, h, 1))
        o.write(o.r32(o.r32(port + 0xc)), pixels)
        return port, pixels

    def build(self, r):
        o, p, lg = self.o, self.probe, self.logistics
        self.ids, self.addr, self.kinds = {}, [], []
        tails = {}
        self.purchase = self.lobject(0x4ec, SCREEN_W, SCREEN_H)
        self.lab = self.lobject(0x4ec, SCREEN_W, SCREEN_H)
        for screen in (self.purchase, self.lab):
            o.call(WIPE, stack_args=(o.call(FRAME, ecx=o.r32(screen + 0x4ac)), 0))
        self.panes = [self.pane(INV_W, INV_H), self.pane(PANE_W, PANE_H), self.pane(INV_W, INV_H), self.pane(PANE_W, PANE_H)]
        p.probe_ivs_screens(SCREEN_W, SCREEN_H, INV_W, INV_H, PANE_W, PANE_H)
        self.place_panes()
        o.u32(self.lab + 0x4c4, self.panes[0]), o.u32(self.lab + 0x4c8, self.panes[1])
        o.u32(self.purchase + 0x4c4, self.panes[2]), o.u32(self.purchase + 0x4c8, self.panes[3])
        heads = {name: o.alloc(8) for name in ('mechsA', 'mechsB', 'vehiclesA', 'vehiclesB', 'warriors', 'inventory', 'components',
                                               'purMechs', 'purVehicles', 'purPilots')}
        for a in heads.values():
            o.write(a, bytes(8))
        for off, name in ((0x1c4, 'mechsA'), (0x1cc, 'mechsB'), (0x1c8, 'vehiclesA'), (0x1d0, 'vehiclesB'), (0x1bc, 'warriors'),
                          (0x214, 'inventory'), (0x218, 'components'), (0x208, 'purMechs'), (0x20c, 'purVehicles'),
                          (0x210, 'purPilots')):
            o.u32(lg + off, heads[name])
        o.u32(lg + 0x4e4, self.purchase), o.u32(lg + 0x4e8, self.lab), o.u32(lg + 0x4b4, self.purchase)
        o.u32(lg + 0x490, 0)
        for off in range(0x10f0, 0x1100, 4):
            o.u32(lg + off, 0)
        inv_block = lambda: self.mkblock(GENERIC, 0xab, 0x2b, 0x600, ((1, r.randrange(0, 6)),))  # noqa: E731
        repair_block = lambda: self.mkblock(GENERIC, 0xd3, 0x70, 0x600, ((0, r.randrange(0, 6)), (2, r.randrange(0, 3))))  # noqa: E731
        for name, off, nxt in (('mechsA', 0x248, 0x254), ('mechsB', 0x244, 0x254)):
            for _ in range(self.size(name, r.randrange(0, 6))):
                a = o.alloc(0x300)
                o.write(a, bytes(0x300))
                bid = inv_block() if off == 0x248 else repair_block()
                o.u32(a + off, self.addr[bid])
                self.list_node(heads[name], tails, a, nxt)
                p.probe_ivs_mech(0 if off == 0x248 else 1, bid if off == 0x248 else -1, -1 if off == 0x248 else bid)
        for name, off in (('vehiclesA', 0xc4), ('vehiclesB', 0xc0)):
            for _ in range(self.size(name, r.randrange(0, 5))):
                a = o.alloc(0x200)
                o.write(a, bytes(0x200))
                bid = inv_block() if off == 0xc4 else repair_block()
                o.u32(a + off, self.addr[bid])
                self.list_node(heads[name], tails, a, 0xcc)
                p.probe_ivs_vehicle(0 if off == 0xc4 else 1, bid if off == 0xc4 else -1, -1 if off == 0xc4 else bid)
        for _ in range(self.size('warriors', r.randrange(0, 7))):
            a = o.alloc(0x200)
            o.write(a, bytes(0x200))
            assigned = r.choice([0, 0, 0, 0, 1])
            bid = inv_block()
            o.u32(a + 0x8c, assigned), o.u32(a + 0x128, self.addr[bid])
            self.list_node(heads['warriors'], tails, a, 0xc)
            p.probe_ivs_warrior(assigned, bid)
        count = self.size('inventory', r.randrange(0, 9))
        order = list(range(count))
        r.shuffle(order)
        for k in range(count):
            a = o.alloc(0x48)
            o.write(a, bytes(0x48))
            inv = self.mkblock(COMP_INV, 0xab, 0x2b, 0x508, ((3, r.randrange(-1, 6)), (4, order[k])))
            c = r.choice([0, 1, 1, 3])
            o.u32(a + 0x40, self.addr[inv]), o.u32(a + 0x2c, c)
            self.list_node(heads['inventory'], tails, a, 0x44)
            p.probe_ivs_item(0, -1, inv, c)
        for _ in range(self.size('components', r.randrange(0, 9))):
            a = o.alloc(0x48)
            o.write(a, bytes(0x48))
            pur = self.mkblock(COMP_PUR, 0xd3, 0x70, 0x594, ((5, r.randrange(0, 5)), (6, r.choice([r.randrange(0, 0x32)] * 2 + [r.randrange(-2, 60)])),
                                                          (7, r.randrange(256))))
            o.u32(a + 0x3c, self.addr[pur])
            self.list_node(heads['components'], tails, a, 0x44)
            p.probe_ivs_item(1, pur, -1, 0)
        for _ in range(self.size('purMechs', r.randrange(0, 6))):
            a = o.alloc(0x14)
            o.write(a, bytes(0x14))
            stocks = [r.choice([0, 0, 1, 2]) for _ in range(3)]
            for k, s in enumerate(stocks):
                v = o.alloc(0x138)
                o.write(v, bytes(0x138))
                o.u32(v + 0x130, s)
                o.u32(a + 4 * k, v)
            bid = self.mkblock(GENERIC, 0xd3, 0x70, 0x600, ((0, r.randrange(0, 6)), (2, r.randrange(0, 3))))
            o.u32(a + 0xc, self.addr[bid])
            self.list_node(heads['purMechs'], tails, a, 0x10)
            p.probe_ivs_purmech(*stocks, bid)
        for _ in range(self.size('purVehicles', r.randrange(0, 6))):
            a = o.alloc(0x10)
            o.write(a, bytes(0x10))
            bid = self.mkblock(GENERIC, 0xd3, 0x70, 0x600, ((0, r.randrange(0, 6)),))
            o.u32(a + 4, self.addr[bid])
            self.list_node(heads['purVehicles'], tails, a, 8)
            p.probe_ivs_purvehicle(bid)
        for _ in range(self.size('purPilots', r.randrange(0, 8))):
            a = o.alloc(0x150)
            o.write(a, bytes(0x150))
            hired = self.size('hired', r.choice([0, 0, 0, 1]))
            bid = self.mkblock(GENERIC, 0xd3, 0x70, 0x600, ((0, r.randrange(0, 6)),))
            o.u32(a + 0x13c, hired), o.u32(a + 0x140, self.addr[bid])
            self.list_node(heads['purPilots'], tails, a, 0x144)
            p.probe_ivs_purpilot(hired, bid)
        for k in range(4):
            port, pixels = self.new_port(r, *BLANK)
            o.u32(lg + 0x1174 + 4 * k, port)
            p.probe_ivs_blank(k, *BLANK, pixels)
        self.log.clear()
        self.pilot_shown = False
        self.shown, self.stale = [None] * 4, [False] * 4

    # --- calls ---
    def invoke(self, op, which, a=0, b=0):
        o = self.o
        screen = self.purchase if which == 0 else self.lab
        args = {1: (a,), 5: (a,), 7: (a, b), 9: (a, b), 10: (a, b), 11: (a, b), 16: (a,)}.get(op, ())
        o.call(ADDRS[op], ecx=screen, stack_args=[u(x) for x in args])
        self.probe.probe_ivs_call(op, which, a, b)
        self.seen['calls'] += 1
        self.model(op, a)

    def model(self, op, a):
        """Which port each pane shows, and whether the port was freed under it (the pointer may then be reused: not compared)."""
        if op in (2, 3, 4, 6):
            k = {2: 0, 4: 1, 6: 2, 3: 3}[op]
            for i in (0, 2):
                if self.shown[i] == k:
                    self.stale[i] = True
        elif op in (7, 9, 10, 11):
            mode = {7: 0, 9: 1, 10: 2, 11: 3}[op]
            for i in (0, 2):
                self.shown[i], self.stale[i] = mode, False
        elif op == 1 and a == 0:
            if self.shown[3] is not None and self.shown[3] >= 4:
                self.stale[3] = True
        elif op in (8, 12, 13, 15) and self.o.r32(self.logistics + 0x4b4) == self.purchase:
            self.shown[3], self.stale[3] = {8: 4, 13: 5, 15: 6, 12: 7}[op], False
        elif op == 16:
            self.shown[3], self.stale[3] = 5, False

    # --- the compare ---
    def orig_port(self, k):
        o, lg = self.o, self.logistics
        if k < 4:
            return o.r32(lg + 0x10f0 + 4 * k)
        return o.r32(self.purchase + (0x4cc, 0x4d0, 0x4d4, 0x4d8)[k - 4])

    def port_kind(self, p):
        if p == 0:
            return 0
        for k in range(8):
            if self.orig_port(k) == p:
                return k + 1
        return 99

    def pane_kind(self, p):
        if p == 0:
            return 0
        if p in self.panes:
            return self.panes.index(p) + 1
        return 5 if p == self.purchase else 6 if p == self.lab else 7

    def orig_dump(self):
        o = self.o
        r = lambda a: s32(o.r32(a))  # noqa: E731
        v = [r(self.logistics + 0x490)]
        for i, pane in enumerate(self.panes):
            n = r(pane + 0x470)
            v += [98 if self.stale[i] else self.port_kind(o.r32(pane + 0x4f4)), n] + [self.ids.get(o.r32(pane + 0x74 + 4 * i), -1) for i in range(n)]
        for i, a in enumerate(self.addr):
            if i in getattr(self, 'dead', ()):
                v += [-2]
                continue
            v += [self.pane_kind(o.r32(a + 0x474)), r(a + 0x14), r(a + 0x18), r(a + 0x54), r(a + 0x1c)]
        return v

    def orig_pixels(self, port):
        o, r32 = self.o, self.o.r32
        window = r32(port + 0xc)
        return s32(r32(port + 4)), s32(r32(port + 8)), o.read(r32(window), max(s32(r32(port + 4)), 0) * max(s32(r32(port + 8)), 0))

    def check(self, what):
        o, p = self.o, self.probe
        out = (I32 * 4000)()
        n = p.probe_ivs_log(out, 4000)
        got, want = list(out[:n]), list(self.log)
        self.log.clear()
        if got != want:
            k = next((i for i in range(min(len(got), len(want))) if got[i] != want[i]), min(len(got), len(want)))
            self.fail(f'{what}: the calls to the blocks\' drawing differ at {k}: port {got[max(0, k - 6):k + 6]}, '
                      f'original {want[max(0, k - 6):k + 6]}')
        out = (I32 * 20000)()
        n = p.probe_ivs_dump(out, sum(1 << i for i, x in enumerate(self.stale) if x))
        got, want = list(out[:n]), self.orig_dump()
        if got != want:
            k = next((i for i in range(min(len(got), len(want))) if got[i] != want[i]), min(len(got), len(want)))
            self.fail(f'{what}: the state differs at {k} of {len(got)}/{len(want)}: port {got[max(0, k - 8):k + 8]}, '
                      f'original {want[max(0, k - 8):k + 8]}')
        for bid, a in enumerate(self.addr):
            if bid in getattr(self, 'dead', ()):
                continue
            kind = self.kinds[bid]
            fields = (I32 * 4)()
            m = p.probe_ivs_blockfields(bid, kind, fields)
            want = [s32(o.r32(a + off)) for off, _ in FIELDS[kind]]
            if list(fields[:m]) != want:
                self.fail(f'{what}: block {bid}\'s numbers: port {list(fields[:m])}, original {want}')
        for k in range(8):
            port = self.orig_port(k)
            buf = ctypes.create_string_buffer(PIXEL_ROOM)
            dims = (I32 * 2)()
            m = p.probe_ivs_pixels(k, buf, PIXEL_ROOM, dims)
            if port == 0:
                if m != -1:
                    self.fail(f'{what}: port {k} is made on the port\'s side only')
                continue
            w, h, pixels = self.orig_pixels(port)
            if m == -2:
                self.fail(f'{what}: port {k} is {dims[0]} by {dims[1]}, past the {PIXEL_ROOM} bytes read')
            if m < 0 or (dims[0], dims[1]) != (w, h) or buf.raw[:m] != pixels:
                at = next((i for i in range(min(m, len(pixels))) if buf.raw[i] != pixels[i]), None) if m >= 0 else None
                self.fail(f'{what}: port {k} differs: port {(dims[0], dims[1]) if m >= 0 else None}, original {(w, h)}, at {at}')
            self.seen['ports'] += 1
        for which, screen in ((0, self.purchase), (1, self.lab)):
            buf = ctypes.create_string_buffer(SCREEN_W * SCREEN_H + 16)
            m = p.probe_ivs_screen_pixels(which, buf)
            _, _, pixels = self.orig_pixels(o.r32(screen + 0x4ac))
            if buf.raw[:m] != pixels:
                at = next((i for i in range(min(m, len(pixels))) if buf.raw[i] != pixels[i]), None)
                self.fail(f'{what}: screen {which}\'s pixels differ at {at}')
            self.seen['screens'] += 1
        self.compare_heap(self.lheap, 'logisticsHeap', what)

    # --- a round ---
    def run(self, r, rnd):
        self.build(r)
        self.check(f'round {rnd}: built')
        for op, a, which in ((2, 0, 0), (3, 0, 0), (4, 0, 0), (6, 0, 0), (1, 0, 0), (0, 0, 1)):
            self.invoke(op, which, a)
            self.check(f'round {rnd}: {OPS[op]}')
        for step in range(r.randrange(10, 30)):
            what = f'round {rnd} call {step}'
            op = r.choice([1, 1, 2, 3, 4, 5, 5, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 15, 15, 16, 16, 16])
            which = 0 if op in (8, 12, 13, 15, 16) else r.choice([0, 0, 0, 1])
            a, b = 0, 0
            if op == 1:
                a = r.choice([0, 0, 1])
            elif op == 5:
                a = r.randrange(-1, 4)
            elif op in (7, 9, 10, 11):
                a, b = r.choice([0, 1, -1]), r.choice([0, 1, 1])
            elif op == 16:
                if not self.pilot_shown:
                    continue
                a = r.randrange(0, 9)
            if op in (8, 12, 13, 15, 16) or op == 5:
                self.set_current(r)
            if op == 16 and self.o.r32(self.logistics + 0x4b4) != self.purchase:
                continue
            self.invoke(op, which, a, b)
            if op == 1 and a == 0 or op in (8, 12, 15) and self.o.r32(self.logistics + 0x4b4) == self.purchase:
                self.pilot_shown = False
            if op == 13 and self.o.r32(self.logistics + 0x4b4) == self.purchase:
                self.pilot_shown = True
            self.check(f'{what}: {OPS[op]}({a}, {b}) on {"purchase" if which == 0 else "lab"}')
        self.seen['rounds'] += 1

    # --- the corners: long lists and empty ones ---
    def corners(self, r):
        lists = ('mechsA', 'mechsB', 'vehiclesA', 'vehiclesB', 'warriors', 'inventory', 'components', 'purMechs', 'purVehicles', 'purPilots')
        worlds = [('long', {**{name: 8 for name in lists}, 'hired': 0}), ('empty', {name: 0 for name in lists}),
                  ('four pilots', {'purPilots': 4, 'hired': 0}), ('five pilots', {'purPilots': 5, 'hired': 0})]
        for name, sizes in worlds:
            self.sizes = sizes
            self.build(r)
            self.sizes = {}
            self.check(f'corners, {name}: built')
            pilots = sizes['purPilots']
            calls = [(2, 0), (3, 0), (4, 0), (6, 0), (1, 0), (0, 0)] + [(op, a, b) for op in (7, 9, 10, 11) for a, b in ((0, 1), (-1, 0))]
            calls += [(8, 0), (12, 0), (14, 0), (15, 0)]
            for index in sorted({0, pilots // 2, max(pilots - 1, 0), pilots}):
                calls += [(1, 0), (13, 0), (16, index)]
            for op, a, *b in calls:
                b = b[0] if b else 0
                self.invoke(op, 1 if op == 0 else 0, a, b)
                self.check(f'corners, {name}: {OPS[op]}({a}, {b})')
            for op in (7, 9, 10, 11, 11, 10, 9, 7):  # onto the lab's own pane, each list over the one before
                self.invoke(op, 1, 0, -1)
                self.check(f'corners, {name}: {OPS[op]} on the lab')
            for op, other in ((8, 13), (12, 13), (13, 15), (15, 13)):  # nothing: the purchase screen isn't up, its pane another list's
                self.current(0)
                self.invoke(other, 0)
                self.current(1)
                self.invoke(op, 0)
                self.check(f'corners, {name}: {OPS[op]} with the lab up')
            self.current(0)
            for mode, a in ((0, 3), (0, 1), (0, 4), (0, 100), (3, -1), (0, 2), (4, -1), (0, -1)):
                self.o.u32(self.logistics + 0x490, mode)
                self.probe.probe_ivs_set(1, mode)
                self.invoke(5, 0, a)
                self.check(f'corners, {name}: the empty info block, mode {mode}, {a}')
            self.seen['corners'] += 1

    def set_current(self, r):
        self.current(r.choice([0, 0, 0, 1]))

    def current(self, which):
        self.o.u32(self.logistics + 0x4b4, self.purchase if which == 0 else self.lab)
        self.probe.probe_ivs_set(0, which)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 12
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 247)
    t = Inv()
    try:
        for rnd in range(rounds):
            t.run(r, rnd)
        t.corners(random.Random(4091))
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the mech lab\'s inventory screen, {rounds} rounds and {s["corners"]} corner worlds ({s["calls"]} calls, {s["blocks"]} blocks, {s["hooks"]} drawing calls, '
                 f'{s["ports"]} port compares, {s["screens"]} screen compares, {s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
