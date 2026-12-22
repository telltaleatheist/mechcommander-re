"""The mech lab's inventory blocks (logistics\\invblock.cpp, docs/logistics.md, L16): InventoryBlock, MechInventoryBlock and
PilotInventoryBlock (their init, destroy, draw, drawBackground, deleteDiagram and handleEvent) and MechSellCallback and
PilotSellCallback against the original x86 running the real functions, on test_logistics_invscreen.py's world (the screens, their
panes and the logistics heap), where the mechs and the pilots keep real blocks.

    python3 -I tests/differential/test_logistics_invblock.py [rounds] [seed]

Each round makes a purchase and a lab screen, a few mechs in the two mech lists (each with a repair block and a real
MechInventoryBlock, made by the block's init) and pilots in the two pilot lists (real PilotInventoryBlocks with their pictures),
shows the mechs' or the pilots' blocks in the inventory pane, and sends the blocks random events: moves over the blocks, the two
mouse buttons going down on one, the drag (moves) and the buttons coming up over the list pane, the inventory pane or off both,
keys, on the purchase screen and on the lab; then the two sell callbacks, sold or not. After each: the calls the blocks make that
belong to later stories or to the sound, the dialogs and the pilots' speech (logged on both sides), the drag globals, the drag
icon, the grabbed object, the mechs' and pilots' fields, the ticker, every port's pixels, the screens' pixels and the logistics
heap.

Left out: the sell callback's copy of a mech's components that the player has none of (InventoryList::addItem's blocks have their
own tests), a missing screen, list or port (the original reads address 0; the port passes it, FIX (A), gui_logistics_l16_guards
under the address sanitizer).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_logistics_invscreen as inv  # noqa: E402
import test_logistics_lab as lab  # noqa: E402
import test_widgets as tw  # noqa: E402
from heaps import s32  # noqa: E402
from original import STACK_TOP, finish  # noqa: E402
from test_logistics_panes import LOBJ_NEW, LPORT_INIT  # noqa: E402
from heaps import MALLOC  # noqa: E402
from test_widgets import Fail, u  # noqa: E402
from unicorn.x86_const import UC_X86_REG_ECX  # noqa: E402

I32, P, S = ctypes.c_int32, ctypes.c_void_p, ctypes.c_char_p
PI32 = ctypes.POINTER(I32)
MECH_BLOCK_INIT, PILOT_BLOCK_INIT = 0x006d4720, 0x006d5f60
MECH_EVENT, PILOT_EVENT = 0x006d4ba0, 0x006d6340
MECH_CALLBACK, PILOT_CALLBACK = 0x006d4150, 0x006d4440
MECH_VTABLE, PILOT_VTABLE = 0x007826a8, 0x00782440
PLAY_SAMPLE, PLAY_SPEECH, CLOADSTRING = 0x0073a6f0, 0x0073adc0, 0x0075aa30
PURCHASE_INIT, SET_CALLBACK, SET_PORT, ACTIVATE = 0x006df800, 0x006e03f0, 0x006e0410, 0x006e0330
R_TEXT, R_TWO, R_ACTIVATE, UP_PICTURE, DOWN_PICTURE = 0x006e0c50, 0x006e0d90, 0x006e0b20, 0x006e4600, 0x006e4870
ADD_MECH, SELECT_MECH, DRAW_BR, SET_STATUS = 0x007077d0, 0x00707650, 0x00719db0, 0x00726f00
PILOT_STATS, PILOT_HEALTH, PILOT_CLEAR = 0x0071b3e0, 0x0071b940, 0x0071b300
DRAG = 0x00808060  # the nine drag globals: mechDragging, X, Y, selling, pilotCounter, pilotDragging, X, Y, selling
GLOBAL_MECH, RESOURCE = 0x00808050, 0x00808638
MPLAYER, SOLO = 0x007a9e2c, 0x0080865c
MECH_DESTROY, PILOT_DESTROY, DELETE_DIAGRAM, PILOT_DRAW = 0x006d4770, 0x006d6020, 0x006d49a0, 0x006d6080
STACK_LOW, STACK_HIGH = STACK_TOP - 0x9000, STACK_TOP - 0x1000  # below every call's frame
FONT_YELLOW, FONT_BLUE = 0x007ab190, 0x007ab194
TEXT = ['Atlas', 'Madcat', 'Heavy', 'Light', 'Medium', 'Armor 9', 'Ammo 12', 'Dire Wolf', 'Hawk', 'Fox', 'Wolf', 'pilot']
PICTURES = ['pia.tga', 'pib.tga', 'pic.tga']
SIGS = {
    'probe_ivb_setup': ([S], None), 'probe_ivb_world': ([I32, I32, P, I32], None), 'probe_ivb_mech': ([PI32], I32),
    'probe_ivb_pilot': ([PI32, S], I32), 'probe_ivb_event': ([I32] * 6, None), 'probe_ivb_sell': ([I32] * 4, None),
    'probe_ivb_dump': ([PI32], I32), 'probe_ivb_select': ([I32], None), 'probe_ivb_addchild': ([I32], None),
    'probe_ivb_rank': ([I32, I32], None), 'probe_ivb_mech_pilot': ([I32, I32], None),
    'probe_ivb_fonts': ([], None), 'probe_ivb_dead': ([I32], None), 'probe_bs_fade': ([S], None), 'probe_ivb_solo': ([I32], None), 'probe_lab_shapes': ([I32, I32, P, I32], None),
    'probe_ck_parent': ([I32] * 3, None), 'probe_ck_destroy': ([I32] * 3, None), 'probe_ck_no_icon': ([], None),
    'probe_pb_parent_events': ([], I32), 'probe_pb_ticker': ([S], None), 'probe_pb_fonts': ([], None), 'probe_br_font': ([], None),
    'probe_l17_cur': ([I32, ctypes.c_float], None), 'probe_l17_counts': ([I32, I32], None), 'probe_ivc_drag': ([I32] * 3, None),
    'probe_ivc_set': ([I32] * 3, None), 'probe_ivc_describe': ([I32, I32, S], None), 'probe_ivc_digit': ([I32, I32], I32),
    'probe_ivc_deployed': ([I32] * 3, None), 'probe_ivc_deployed_read': ([PI32], None), 'probe_ivc_mplayer': ([I32], None),
    'probe_ivc_diagram': ([I32], None), 'probe_ivc_draw': ([I32], None),
    'probe_lab_skill_range': ([ctypes.c_float, ctypes.c_float], None), 'probe_load_strings': ([S], I32), 'probe_s12_ticker': ([S], I32),
}


def hashed(text):
    h = 7
    for c in text:
        h = (h * 31 + c) & 0xffffffff
    return h & 0x7fffffff


class Blocks(inv.Inv):
    hooks = [h for h in inv.HOOKS if h[1] not in (7, 9)]

    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for name, (args, res) in SIGS.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        o.call(0x0075f92b)  # _cfltcvt_init: sprintf's floating point
        self.seen.update(events=0, sells=0, drags=0, drops=0, speeches=0, ranks=0, rights=0)
        art = Path(self.art_dir.name)
        made = random.Random(248)
        for name in PICTURES:
            w, h = 0x1e, 0x1e
            head = bytearray(18)
            head[1], head[2], head[16] = 1, 1, 8
            struct.pack_into('<HHBhhhh', head, 3, 0, 256, 24, 0, 0, w, h)
            (art / 'logart' / name).write_bytes(bytes(head) + bytes(made.randrange(256) for _ in range(768 + w * h)))
        for name, (w, h) in (('bh_okay', (0x3f, 0xe)), ('bg_okay', (0x3f, 0xe))):
            head = bytearray(18)
            head[1], head[2], head[16] = 1, 1, 8
            struct.pack_into('<HHBhhhh', head, 3, 0, 256, 24, 0, 0, w, h)
            (art / f'{name}.tga').write_bytes(bytes(head) + bytes(made.randrange(256) for _ in range(768 + w * h)))
        exe = next(f for f in (tw.ROOT / 'game' / 'install').iterdir() if f.name.upper() == 'MCX.EXE')
        if not p.probe_load_strings(str(exe).encode()):
            raise SystemExit('FAIL: the port could not read the exe\'s strings')
        p.probe_cloadstring.argtypes, p.probe_cloadstring.restype = [ctypes.c_uint32, ctypes.c_void_p, I32], I32

        def load_string(o_):
            sid, buf, size = o_.arg(1), o_.arg(2), s32(o_.arg(3))
            out = ctypes.create_string_buffer(max(size, 1))
            n = p.probe_cloadstring(sid, out, size)
            if size > 0:
                o_.write(buf, out.raw[:size])
            return n
        o.stub_function(CLOADSTRING, load_string, 0)
        o.stub_function(tw.ASSERT, self.assert_text)
        o.u32(FONT_YELLOW, self.fonts_at[0])
        o.u32(FONT_BLUE, self.fonts_at[1])
        o.u32(0x007ab1a0, self.fonts_at[1])
        p.probe_ivb_fonts()
        self.texts = []
        for t in TEXT:
            a = o.alloc(len(t) + 1)
            o.write(a, t.encode() + b'\0')
            self.texts.append(a)
        lg = self.logistics
        for k, price in enumerate((100, 250, 400, 777)):
            o.u32(lg + 0x4a0 + 4 * k, price)
        vt = o.alloc(0x200)
        o.u32(vt + 0x40, 0x0071eba0)
        self.button_vt = vt
        o.stub_function(0x0071eba0, lambda o_: (self.log.extend([38, 3]), 0)[1], 0)
        o.stub_function(PLAY_SAMPLE, lambda o_: (self.log.extend([20, s32(o_.arg(0))]), 0)[1], 20)
        o.stub_function(PLAY_SPEECH, self.speech, 8)
        o.stub_function(PURCHASE_INIT, self.purchase_init, 24)
        o.stub_function(SET_CALLBACK, lambda o_: (self.log.extend([32, {MECH_CALLBACK: 1, PILOT_CALLBACK: 2}.get(o_.arg(0), 99), 0, 0,
                                                                  -1, -1, -1]), 0)[1], 4)
        o.stub_function(SET_PORT, self.set_port, 4)
        o.stub_function(ACTIVATE, lambda o_: (self.log.extend([34, 0, 0, 0, -1, -1, -1]), 0)[1], 0)
        o.stub_function(R_TEXT, lambda o_: (self.log.extend([35, 0, 0, 0, self.hash_at(o_.arg(0)), -1, -1]), 0)[1], 4)
        o.stub_function(R_TWO, lambda o_: (self.log.extend([36, s32(o_.arg(0)), 0, 0, -1, -1, -1]), 0)[1], 4)
        o.stub_function(R_ACTIVATE, lambda o_: (self.log.extend([39, 0, 0, 0, -1, -1, -1]), 0)[1], 0)
        o.stub_function(UP_PICTURE, lambda o_: (self.log.extend([38, 1]), 0)[1], 4)
        o.stub_function(DOWN_PICTURE, lambda o_: (self.log.extend([38, 2]), 0)[1], 4)
        o.stub_function(ADD_MECH, lambda o_: (self.log.extend([40, self.mech_id(o_.arg(0))]), 0)[1], 4)
        o.stub_function(SELECT_MECH, lambda o_: (self.log.extend([41, self.mech_id(o_.arg(0))]), 0)[1], 4)
        o.stub_function(DRAW_BR, lambda o_: (self.log.extend([42, self.ids.get(o.uc.reg_read(UC_X86_REG_ECX), -1), int(o_.arg(0) != 0)]), 0)[1], 4)
        o.stub_function(SET_STATUS, lambda o_: (self.log.extend([43, s32(o_.arg(0)), s32(o_.arg(1))]), 0)[1], 8)
        for addr, code in ((PILOT_STATS, 44), (PILOT_HEALTH, 45)):
            o.stub_function(addr, lambda o_, c=code: (self.log.extend([c, self.ids.get(o.uc.reg_read(UC_X86_REG_ECX), -1)]), 0)[1], 4)
        o.stub_function(PILOT_CLEAR, lambda o_: (self.log.extend([46, self.ids.get(o.uc.reg_read(UC_X86_REG_ECX), -1)]), 0)[1], 0)
        self.mechs, self.pilots = [], []
        p.probe_ivb_setup(None)

    def assert_text(self, o_):
        if o_.arg(0):
            return 0
        at, text = o_.arg(2), b''
        while at and len(text) < 100 and o_.read(at, 1) != b'\0':
            text += o_.read(at, 1)
            at += 1
        self.fail(f'the original asserted ({o_.arg(1):#x}) {text!r}')

    # --- what the stand-ins log ---
    def text_at(self, ptr):
        if ptr == 0:
            return None
        data = bytearray()
        while True:
            b = self.o.read(ptr + len(data), 1)[0]
            if b == 0:
                return bytes(data)
            data.append(b)

    def hash_at(self, ptr):
        text = self.text_at(ptr)
        return -1 if text is None else hashed(text)

    def mech_id(self, a):
        return self.mechs.index(a) if a in self.mechs else (-1 if a == 0 else 99)

    def speech(self, o_):
        audio = o_.arg(0)
        self.log.extend([21, self.hash_at(audio), s32(o_.arg(1))])
        self.seen['speeches'] += 1
        return 0

    def port_sum(self, port):
        if port == 0:
            return -1
        w, h, pixels = self.orig_pixels(port)
        v = ((w & 0xffff) * 65536 + (h & 0xffff)) & 0xffffffff
        for b in pixels:
            v = (v * 31 + b) & 0xffffffff
        return v & 0x7fffffff

    def purchase_init(self, o_):
        self.log.extend([31, s32(o_.arg(0)), s32(o_.arg(1)), s32(o_.arg(2)), self.hash_at(o_.arg(3)), self.hash_at(o_.arg(4)),
                         self.port_sum(o_.arg(5))])
        return 0

    def set_port(self, o_):
        port = o_.arg(0)
        self.log.extend([33, 0, 0, 0, -1, -1, -1 if port == self.o.r32(self.purchase + 0x4ac) else 77])
        return 0

    # --- the world ---
    def real_block(self, kind, size, vtable, init, arg, w=0xad, h=0x2b):
        o = self.o
        a = o.call(LOBJ_NEW, stack_args=(size,))
        o.call(tw.OBJ_CTOR, ecx=a)
        o.u32(a, vtable)
        o.write(a + 0x4bc, bytes(size - 0x4bc))
        o.call(init, ecx=a, stack_args=(arg,))
        return a

    def build(self, r, counts=None):
        """counts: how many mechs and pilots each of their two lists has, else drawn"""
        o, p, lg = self.o, self.probe, self.logistics
        self.ids, self.addr, self.kinds = {}, [], []
        self.mechs, self.pilots, self.repairs, self.dead, self.block_of, self.repair_of = [], [], [], set(), {}, {}
        tails = {}
        self.purchase = self.lobject(0x4ec, inv.SCREEN_W, inv.SCREEN_H)
        self.lab = self.lobject(0x4ec, inv.SCREEN_W, inv.SCREEN_H)
        for screen in (self.purchase, self.lab):
            o.call(inv.WIPE, stack_args=(o.call(inv.FRAME, ecx=o.r32(screen + 0x4ac)), 0))
        self.panes = [self.pane(inv.INV_W, inv.INV_H), self.pane(inv.PANE_W, inv.PANE_H), self.pane(inv.INV_W, inv.INV_H),
                      self.pane(inv.PANE_W, inv.PANE_H)]
        p.probe_ivs_screens(inv.SCREEN_W, inv.SCREEN_H, inv.INV_W, inv.INV_H, inv.PANE_W, inv.PANE_H)
        self.place_panes()
        o.u32(self.lab + 0x4c4, self.panes[0]), o.u32(self.lab + 0x4c8, self.panes[1])
        o.u32(self.purchase + 0x4c4, self.panes[2]), o.u32(self.purchase + 0x4c8, self.panes[3])
        names = ('mechsA', 'mechsB', 'vehiclesA', 'vehiclesB', 'warriors', 'warriorsB', 'inventory', 'components', 'purMechs',
                 'purVehicles', 'purPilots')
        heads = {name: o.alloc(8) for name in names}
        for a in heads.values():
            o.write(a, bytes(8))
        for off, name in ((0x1c4, 'mechsA'), (0x1cc, 'mechsB'), (0x1c8, 'vehiclesA'), (0x1d0, 'vehiclesB'), (0x1bc, 'warriors'),
                          (0x1c0, 'warriorsB'), (0x214, 'inventory'), (0x218, 'components'), (0x208, 'purMechs'),
                          (0x20c, 'purVehicles'), (0x210, 'purPilots')):
            o.u32(lg + off, heads[name])
        o.u32(lg + 0x4e4, self.purchase), o.u32(lg + 0x4e8, self.lab), o.u32(lg + 0x4b4, self.purchase)
        o.u32(lg + 0x490, 0)
        for off in range(0x10f0, 0x1100, 4):
            o.u32(lg + off, 0)
        o.u32(lg + 0x189c, 0)
        o.u32(0x00808050, 0)
        for k in range(9):
            o.u32(inv_drag(k), 0)
        o.u32(RESOURCE, r.randrange(1000, 5000))
        o.u32(self.lab + 0x4cc, 0)
        # The inventory picture and the mech and pilot lists.
        port, pixels = self.new_port(r, 0xab, 0x2b)
        o.u32(lg + 0x10ec, port)
        ticker = o.call(LOBJ_NEW, stack_args=(0x5e0,))
        o.call(tw.OBJ_CTOR, ecx=ticker)
        o.u32(ticker, 0x00782cac)
        o.call(0x00729520, ecx=ticker)
        o.call(0x007297c0, ecx=ticker, stack_args=(self.fonts_at[1],))
        o.u32(lg, ticker)
        self.ticker = ticker
        for name, size in (('purchase_dlg', 0x4f4), ('reusable_dlg', 0x4ec)):
            d = o.call(LOBJ_NEW, stack_args=(size,))
            o.write(d, bytes(size))
            setattr(self, name, d)
        button = o.alloc(0x500)
        o.write(button, bytes(0x500))
        o.u32(button, self.button_vt)
        o.u32(self.reusable_dlg + 0x4d8, button)
        o.u32(lg + 0x18a4, self.purchase_dlg)
        o.u32(lg + 0x18a8, self.reusable_dlg)
        p.probe_ivb_world(0xab, 0x2b, pixels, s32(o.r32(RESOURCE)))
        fade = list(range(256))
        r.shuffle(fade)
        table = o.alloc(256)
        o.write(table, bytes(fade))
        o.u32(0x00794738, table)
        p.probe_bs_fade(bytes(fade))
        solo = r.choice([0, 1])
        o.u32(0x0080865c, solo)
        p.probe_ivb_solo(solo)
        for t in range(8):
            data = lab.shape_table(r)
            a = o.alloc(len(data) + 8)
            o.write(a, data)
            o.u32(lg + 0x5fc + 4 * t, a)
            p.probe_lab_shapes(0, t, data, len(data))
        lo, hi = r.choice([0.0, 1.0, 10.0]), r.choice([75.0, 100.0, 90.0])
        o.write(lab.MIN_SKILL, struct.pack('<f', lo))
        o.write(lab.MAX_SKILL, struct.pack('<f', hi))
        p.probe_lab_skill_range(lo, hi)
        for off, which in ((0x244, 0), (0x244, 1)):
            for _ in range(counts[which] if counts else r.randrange(1, 5) if which == 0 else r.randrange(0, 3)):
                bid = self.mkblock(inv.GENERIC, 0xd3, 0x70, 0x600, ((0, r.randrange(0, 6)), (2, r.randrange(0, 3))))
                spec = [r.randrange(200, 1000), r.randrange(0, 12), r.randrange(0, 12), r.randrange(0, 12), r.randrange(0, 8),
                        r.randrange(100, 9000), which, r.choice([0, 0, 0, 1]), r.randrange(0, 12), r.randrange(0, 12),
                        r.randrange(0, 256), r.randrange(0, 600), r.randrange(0, 1000), bid, which]
                self.make_mech(spec, tails, heads['mechsA' if which == 0 else 'mechsB'])
        for which in (0, 1):
            for _ in range(counts[2 + which] if counts else r.randrange(1, 4) if which == 0 else r.randrange(0, 3)):
                spec = [r.randrange(0, 12), 0, r.randrange(0, 12), r.randrange(0, 4), r.randrange(0, 75), which, len(self.pilots), which]
                self.make_pilot(spec, r.choice(PICTURES), tails, heads['warriors' if which == 0 else 'warriorsB'])
        for k in range(4):
            blank, pix = self.new_port(r, *inv.BLANK)
            o.u32(lg + 0x1174 + 4 * k, blank)
            p.probe_ivs_blank(k, *inv.BLANK, pix)
        self.log.clear()
        self.pilot_shown = False
        self.shown, self.stale = [None] * 4, [False] * 4
        for repair in self.repairs:
            p.probe_ivb_addchild(repair[1])
            self.o.call(0x0060f1f0, ecx=self.panes[1], stack_args=(self.addr[repair[1]],))
        self.invoke(2, 0)
        self.invoke(4, 0)

    def heap_alloc(self, size):
        a = self.o.call(MALLOC, ecx=self.lheap[0], stack_args=(size,))
        self.o.write(a, bytes(size))
        return a

    def heap_text(self, text):
        a = self.heap_alloc(len(text) + 1)
        self.o.write(a, text.encode() + b'\0')
        return a

    def make_mech(self, spec, tails, head):
        o, p = self.o, self.probe
        a = self.heap_alloc(600)
        o.write(a + 0x24, struct.pack('<f', spec[0] / 10.0))
        for off, k in ((0x18, 1), (0x10, 2), (0x14, 3), (0x9c, 8), (0xa0, 9)):
            o.u32(a + off, self.heap_text(TEXT[spec[k]]))
        o.u32(a + 0x1c, spec[4]), o.u32(a + 0x34, spec[5]), o.u32(a + 0x74, spec[6]), o.u32(a + 0x7c, spec[7])
        o.write(a + 0xc8, bytes([spec[10]]))
        o.u32(a + 0x6c, spec[11]), o.u32(a + 0xc4, spec[12])
        o.u32(a + 0x244, self.addr[spec[13]])
        self.repair_of[a] = spec[13]
        o.u32(a + 0x8c, self.heap_alloc(0xc))
        block = self.real_block(3, 0x4cc, MECH_VTABLE, MECH_BLOCK_INIT, a)
        o.u32(a + 0x248, block)
        self.mechs.append(a)
        self.block_of[a] = len(self.addr)
        self.list_node(head, tails, a, 0x254)
        arr = (I32 * 15)(*spec)
        bid = p.probe_ivb_mech(arr)
        self.ids[block] = bid
        self.addr.append(block)
        self.kinds.append(3)
        self.seen['blocks'] += 1
        if bid != len(self.addr) - 1:
            raise SystemExit('FAIL: the blocks are numbered differently')
        if spec[14] == 1:
            self.repairs.append((a, spec[13]))
        return bid

    def make_pilot(self, spec, picture, tails, head):
        o, p = self.o, self.probe
        a = self.heap_alloc(300)
        o.u32(a + 0x1c, self.heap_text(TEXT[spec[0]])), o.u32(a + 0x20, self.heap_text(picture)), o.u32(a + 0x28, self.heap_text(TEXT[spec[2]]))
        o.u32(a + 0x34, spec[3])
        o.write(a + 0x74, struct.pack('<f', spec[4] / 10.0))
        o.u32(a + 0x8c, spec[5]), o.u32(a + 0x18, spec[6]), o.u32(a + 0x3c, spec[6])
        block = self.real_block(4, 0x4d8, PILOT_VTABLE, PILOT_BLOCK_INIT, a)
        o.u32(a + 0x128, block)
        self.pilots.append(a)
        self.block_of[a] = len(self.addr)
        self.list_node(head, tails, a, 0xc)
        arr = (I32 * 8)(*spec)
        bid = p.probe_ivb_pilot(arr, picture.encode())
        self.ids[block] = bid
        self.addr.append(block)
        self.kinds.append(4)
        self.seen['blocks'] += 1
        if bid != len(self.addr) - 1:
            raise SystemExit('FAIL: the blocks are numbered differently')
        return bid

    # --- the events ---
    def event(self, block_kind, bid, typ, x, y, key):
        o = self.o
        self.last_event = (block_kind, bid, typ, x, y, key)
        import os
        if os.environ.get('IVB_TRACE'): print('EV', self.last_event, flush=True)
        ev = o.alloc(0x28)
        o.write(ev, bytes(0x28))
        o.u32(ev, typ), o.u32(ev + 0x14, u(x)), o.u32(ev + 0x18, u(y))
        o.write(ev + 0xe, bytes([key]))
        try:
            o.call(MECH_EVENT if block_kind == 0 else PILOT_EVENT, ecx=self.addr[bid], stack_args=(ev,))
        except Exception:
            from unicorn.x86_const import UC_X86_REG_EIP, UC_X86_REG_ESP
            esp = o.uc.reg_read(UC_X86_REG_ESP)
            print('CRASH eip', hex(o.uc.reg_read(UC_X86_REG_EIP)), [hex(v) for v in (o.r32(esp + 4 * i) for i in range(200)) if 0x600000 <= v < 0x7b0000][:12], self.last_event, flush=True)
            raise
        self.probe.probe_ivb_event(bid, block_kind, typ, x, y, key)
        self.seen['events'] += 1

    def sell(self, which, sold, index, price):
        import os
        if os.environ.get('IVB_TRACE'): print('SELL', which, sold, index, price, flush=True)
        o = self.o
        o.u32(self.purchase_dlg + 0x4f0, u(price))
        if which == 0:
            o.u32(GLOBAL_MECH, self.mechs[index])
            o.call(MECH_CALLBACK, stack_args=(sold, 0))
        else:
            o.u32(0x00808054, self.pilots[index])
            o.call(PILOT_CALLBACK, stack_args=(sold, 0))
        if os.environ.get('IVB_TRACE'): print('  block', (self.block_of[self.mechs[index]] if which == 0 else self.block_of[self.pilots[index]]), 'kinds', self.kinds, 'dead', self.dead, flush=True)
        self.probe.probe_ivb_sell(which, sold, index, price)
        self.seen['sells'] += 1
        alive = self.alive()
        for i, a in enumerate(self.mechs):
            if a not in alive:
                for dead in (self.block_of[a], self.repair_of[a]):
                    if dead not in self.dead:
                        self.dead.add(dead)
                        self.probe.probe_ivb_dead(dead)
        for i, a in enumerate(self.pilots):
            if a not in alive and self.block_of[a] not in self.dead:
                self.dead.add(self.block_of[a])
                self.probe.probe_ivb_dead(self.block_of[a])

    # --- the compare ---
    def orig_extra(self):
        o = self.o
        r = lambda a: s32(o.r32(a))  # noqa: E731
        v = [r(inv_drag(k)) for k in range(9)]
        icon = o.r32(self.logistics + 0x189c)
        v += [-1 if icon == 0 else 1, 0 if icon == 0 else r(icon + 0x14), 0 if icon == 0 else r(icon + 0x18)]
        v += [int(o.r32(tw.APPLICATION) != 0 and o.r32(o.r32(tw.APPLICATION) + 0xaa0) != 0), r(RESOURCE), self.mech_id(o.r32(GLOBAL_MECH))]
        alive = self.alive()
        for a in self.mechs:
            v += [r(a + 0x74), r(a + 0xb4)] if a in alive else [-2]
        for a in self.pilots:
            if a not in alive:
                v += [-2]
                continue
            block = o.r32(a + 0x128)
            v += [r(a + 0x8c), r(a + 0x94), self.mech_id(o.r32(block + 0x4d0))]
        return v

    def alive(self):
        o = self.o
        alive = set()
        for off, nxt in ((0x1c4, 0x254), (0x1cc, 0x254), (0x1bc, 0xc), (0x1c0, 0xc)):
            node = o.r32(o.r32(self.logistics + off))
            while node:
                alive.add(node)
                node = o.r32(node + nxt)
        return alive

    def check(self, what):
        out = (I32 * 4000)()
        n = self.probe.probe_ivb_dump(out)
        got, want = list(out[:n]), self.orig_extra()
        if got != want:
            k = next((i for i in range(min(len(got), len(want))) if got[i] != want[i]), min(len(got), len(want)))
            self.fail(f'{what}: the globals differ at {k}: port {got[max(0, k - 4):k + 4]}, original {want[max(0, k - 4):k + 4]}')
        text = ctypes.create_string_buffer(0x400)
        self.probe.probe_s12_ticker(text)
        if text.value != self.o.read(self.ticker + 0x4bc, 0x100).split(b'\0')[0]:
            self.fail(f'{what}: the ticker says {text.value!r}, the original {self.o.read(self.ticker + 0x4bc, 0x100).split(chr(0).encode())[0]!r}')
        super().check(what)

    def compare_heap(self, heap, name, what):
        super().compare_heap(heap, name, what)

    # --- a round ---
    def run(self, r, rnd):
        self.build(r)
        self.check(f'round {rnd}: built')
        mode = r.choice([0, 1])
        if mode == 1:
            self.invoke(9, 0, 0, 0)
        else:
            self.invoke(7, 0, 0, 0)
        self.check(f'round {rnd}: shown')
        if mode == 1:
            self.no_rank(rnd)
        for step in range(r.randrange(12, 40)):
            what = f'round {rnd} step {step}'
            roll = r.random()
            if roll < 0.08:
                self.select(r)
            elif roll < 0.14:
                self.set_current(r)
            elif roll < 0.2 and self.mechs:
                live = self.alive()
                pool = [i for i, a in enumerate(self.mechs) if a in live]
                if pool:
                    self.sell(0, r.choice([0, 1]), r.choice(pool), r.randrange(0, 5000))
            elif roll < 0.26 and self.pilots:
                live = self.alive()
                pool = [i for i, a in enumerate(self.pilots) if a in live]
                if pool:
                    self.sell(1, r.choice([0, 1]), r.choice(pool), r.randrange(0, 900))
            else:
                self.random_event(r, mode)
            self.check(what)
        self.seen['rounds'] += 1

    def no_rank(self, rnd):
        """A rank outside 0 to 3 has no name: the original draws what its stack held, here zeros, as the port's buffer"""
        o, a = self.o, self.pilots[0]
        rank, x, y = o.r32(a + 0x34), inv.INV_AT[0] + 0x10, inv.INV_AT[1] + 0x10
        for value in (4, -1):
            o.u32(a + 0x34, u(value)), self.probe.probe_ivb_rank(self.block_of[a], value)
            o.write(STACK_LOW, bytes(STACK_HIGH - STACK_LOW))
            self.event(1, self.block_of[a], 7, x, y, 0)
            self.check(f'round {rnd}: a pilot of rank {value}')
            self.seen['ranks'] += 1
        o.u32(a + 0x34, rank), self.probe.probe_ivb_rank(self.block_of[a], s32(rank))

    def right_drops(self, r, rnd):
        """A pilot dropped with the right button goes to the selected mech, whichever row it has (0x006d7291, 0x006d72ac)"""
        o, p = self.o, self.probe
        self.build(r, (1, 3, 4, 1))
        o.u32(self.logistics + 0x4b4, self.lab), p.probe_ivs_set(0, 1)
        mechs = [i for i, a in enumerate(self.mechs) if o.r32(a + 0x74) != 0]
        for row, k in enumerate(mechs):
            self.setb(self.repair_of[self.mechs[k]], 0, row)
            o.u32(self.mechs[k] + 0xb4, u(-1)), p.probe_ivb_mech_pilot(k, -1)
        self.check(f'round {rnd}: the right drops\' lab')
        for row in (1, 2, 0):
            k = mechs[row]
            o.u32(self.lab + 0x4cc, self.mechs[k]), p.probe_ivb_select(k)
            self.invoke(4, 1), self.invoke(9, 1, 0, 0)
            bid = self.block_of[o.r32(o.r32(self.logistics + 0x1bc))]
            for typ, x, y in ((3, inv.INV_AT[0] + 0x20, inv.INV_AT[1] + 0x10), (6, inv.LIST_AT[0] + 0x30, inv.LIST_AT[1] + 0x20)):
                self.event(1, bid, typ, x, y, 0)
                self.check(f'round {rnd}: a pilot to the mech in row {row}, type {typ}')
            if s32(o.r32(self.mechs[k] + 0xb4)) < 0:
                self.fail(f'round {rnd}: the mech in row {row} got no pilot')
            self.seen['rights'] += 1

    def select(self, r):
        bs = [i for i, a in enumerate(self.mechs) if self.o.r32(a + 0x74) != 0]
        k = r.choice(bs) if bs and r.random() < 0.8 else -1
        self.o.u32(self.lab + 0x4cc, self.mechs[k] if k >= 0 else 0)
        self.probe.probe_ivb_select(k)

    def random_event(self, r, mode):
        o = self.o
        r32 = o.r32
        kind = mode if r.random() < 0.85 else 1 - mode
        for k in (0, 1):
            if r32(inv_drag(0 if k == 0 else 5)) != 0 or r32(inv_drag(3 if k == 0 else 8)) != 0:
                kind = k  # the mouse is held by the block that began the drag
        dragging = r32(inv_drag(0 if kind == 0 else 5)) != 0
        selling = r32(inv_drag(3 if kind == 0 else 8)) != 0
        pool = [i for i, k in enumerate(self.kinds) if k == (3 if kind == 0 else 4) and i not in self.dead]
        if not pool:
            return
        bid = r.choice(pool)
        if dragging or selling:
            typ = r.choice([7, 7, 7, 4, 4, 6, 6, 1, 3, 8, 9])
        else:
            typ = r.choice([7, 7, 7, 1, 1, 3, 3, 4, 6, 8, 9])
        a = self.addr[bid]
        if typ in (8, 9) and r32(a + 0x474) != 0 and not (dragging or selling):
            typ = 7  # a key goes on to the pane, whose own routine is tested apart
        if kind == 0 and typ in (4, 6) and r32(a + 0x4c4) == 0:
            typ = 7  # the sale's picture is the block's diagram, which every block has drawn before it can be clicked
        row = s32(r32(a + 0x4c0)) * 0x2b
        x = r.choice([r.randrange(-4, 0xc0), r.randrange(0, 0xb8), r.randrange(2, 0xaa)])
        y = r.choice([r.randrange(-4, 0x118), row + r.randrange(0, 0x2b), r.randrange(0, 0x110), r.randrange(0x180, 0x1c0)])
        x, y = x + inv.INV_AT[0], y + inv.INV_AT[1]
        if dragging and r.random() < 0.7:
            x, y = drop_point(r)
        self.event(kind, bid, typ, x, y, r.choice([0, 0, 0, 1]))
        if typ == 1 or typ == 3:
            self.seen['drags'] += 1
        elif typ in (4, 6):
            self.seen['drops'] += 1


class Corners(Blocks):
    """What the random gestures leave out, in a world of its own after a round"""
    TONNAGES = ((20.0, 0), (39.5, 0), (40.0, 1), (59.5, 1), (60.0, 2), (79.5, 2), (80.0, 3), (100.0, 3))
    KINDS = ('mech', 'pilot')
    LISTS = (((0x1c4, 0x1cc), 0x254), ((0x1bc, 0x1c0), 0xc))  # each kind's lists in Logistics, a node's next
    ABOUT = (0x44, 0x40)  # its description
    DRAGS = ((DRAG, DRAG + 12), (DRAG + 20, DRAG + 32))  # its left and right drag flags
    DESTROY = (MECH_DESTROY, PILOT_DESTROY)
    DESCRIPTIONS = ('%fc4A short text', '%fc4Armor and speed and some more words to wrap around the pane')

    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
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
        self.network = o.alloc(0x400)
        o.write(self.network, bytes(0x400))
        self.xr = random.Random(407)
        self.priced = False
        self.offers, self.sold = [0] * 4, [0] * 4  # the mechs' sell dialogs and sales, by tonnage class
        self.seen.update(corners=0, edges=0, offers=0)

    def purchase_init(self, o_):
        self.seen['offers'] += 1
        if s32(o_.arg(0)) == 1 and s32(o_.arg(1)) == 0 and self.which == 0 and self.priced:
            self.fail(f'{self.what}: a mech offered for nothing')
        return super().purchase_init(o_)

    def on_parent(self, o):
        self.handed = self.handed * 16 + o.r32(o.arg(0))
        return 0

    # --- the world, both sides ---
    def use(self, which):
        """The current screen, its inventory pane showing the mechs or the pilots"""
        self.o.u32(self.logistics + 0x4b4, self.purchase if which == 0 else self.lab)
        self.probe.probe_ivs_set(0, which)
        self.which = which

    def show(self, kind):
        self.invoke(2 if kind == 0 else 4, self.which)
        self.invoke(7 if kind == 0 else 9, self.which, 0, 0)

    def chosen(self, k):
        self.o.u32(self.lab + 0x4cc, self.mechs[k] if k >= 0 else 0)
        self.probe.probe_ivb_select(k)

    def put(self, what, k, value):
        o = self.o
        if what in (0, 1, 4):
            o.u32(self.mechs[k] + {0: 0x7c, 1: 0xb4, 4: 0x38}[what], u(value))
        elif what == 2:
            o.u32(self.pilots[k] + 0x34, u(value))
        else:
            o.write(self.pilots[k] + 0x74, struct.pack('<f', value / 10.0))
        self.probe.probe_ivc_set(what, k, value)

    def network_game(self, on, solo):
        self.o.u32(MPLAYER, self.network if on else 0), self.probe.probe_ivc_mplayer(on)
        self.o.u32(SOLO, solo), self.probe.probe_ivb_solo(solo)

    def set_drag(self, kind, left, right):
        self.o.u32(self.DRAGS[kind][0], left), self.o.u32(self.DRAGS[kind][1], right)
        self.probe.probe_ivc_drag(kind, left, right)

    def set_ticker(self):
        self.o.write(self.ticker + 0x4bc, b'-\0')  # so a text the block sets again shows
        self.probe.probe_pb_ticker(b'-')

    def listed(self, kind, b=0):
        """The mechs or pilots in the player's list (b 1: the lab's), by their place in the test's"""
        o, out = self.o, []
        heads, after = self.LISTS[kind]
        node = o.r32(o.r32(self.logistics + heads[b]))
        while node:
            out.append(self.nodes(kind).index(node))
            node = o.r32(node + after)
        return out

    def nodes(self, kind):
        return self.mechs if kind == 0 else self.pilots

    def rect(self, k):
        x, y, w, h = (*inv.INV_AT, inv.INV_W, inv.INV_H) if k == 0 else (*inv.LIST_AT, inv.PANE_W, inv.PANE_H)
        return x, y, x + w - 0xd, y + h  # the scroll strip's left edge

    def edges(self, k):
        left, top, right, low = self.rect(k)
        return ((left, top + 0x20), (left + 1, top + 0x20), (left + 0x20, top), (left + 0x20, top + 1), (right - 1, top + 0x20),
                (right, top + 0x20), (left + 0x20, low - 1), (left + 0x20, low))

    # --- the gestures ---
    def block_id(self, kind, k):
        return self.block_of[self.nodes(kind)[k]]

    def send(self, kind, k, typ, x, y, key=0):
        self.event(kind, self.block_id(kind, k), typ, x, y, key)
        self.check(f'{self.what}: {self.KINDS[kind]} {k}, type {typ} at {x}, {y}, key {key}')

    def spot(self):
        return inv.INV_AT[0] + self.xr.randrange(0, 0xaa), inv.INV_AT[1] + self.xr.randrange(0, inv.INV_H)

    def press(self, kind, k, typ):
        self.send(kind, k, typ, *self.spot())
        if self.o.r32(self.DRAGS[kind][typ == 3]) == 0:
            self.fail(f'{self.what}: the press took nothing')

    def back(self, kind, k):
        """The player's own again: a sale said no to"""
        self.sell(kind, 0, k, 0)
        self.check(f'{self.what}: {self.KINDS[kind]} {k} back')

    def drop(self, kind, k, typ, at, ready=None):
        """A press and its release at a point; ready sets the world between the two"""
        self.press(kind, k, typ)
        if ready:
            ready()
        self.send(kind, k, 4 if typ == 1 else 6, *at)

    def inside_list(self):
        left, top, right, low = self.rect(1)
        return self.xr.randrange(left + 1, right), self.xr.randrange(top + 1, low)

    # --- the corners ---
    def corners(self, rnd):
        for kind, corner in ((0, self.mech_corners), (1, self.pilot_corners)):
            self.what = f'round {rnd} {("mech", "pilot")[kind]} corners'
            self.build(self.xr, (4, 3, 3, 1))
            self.network_game(0, 1)
            self.check(f'{self.what}: built')
            for which in (0, 1):
                self.use(which)
                self.chosen(-1)
                self.show(kind)
                self.check(f'{self.what}: shown on screen {which}')
                self.common(kind)
            corner(rnd)
            self.end_blocks(kind)
        self.seen['corners'] += 1

    def common(self, kind):
        o, p = self.o, self.probe
        k = self.listed(kind)[0]
        a, about = self.nodes(kind)[k], self.ABOUT[kind]
        bid = self.block_id(kind, k)
        block = self.addr[bid]
        for key in (1, 0):
            self.set_ticker()
            self.send(kind, k, 7, *self.spot(), key)
        for typ in (0, 2, 5):
            self.send(kind, k, typ, *self.spot())
        self.send(kind, k, 4, *self.spot()), self.send(kind, k, 6, *self.spot())  # nothing held
        was = o.r32(block + 0x474)
        for on, address in ((0, 0), (1, self.parent)):
            o.u32(block + 0x474, address)
            p.probe_ck_parent(2, bid, on)
            for typ, left, right in ((8, 0, 0), (9, 0, 0), (8, 1, 0), (9, 0, 1), (7, 0, 0)):
                self.set_drag(kind, left, right)
                self.event(kind, bid, typ, *self.spot(), 1)
                got, want, self.handed = p.probe_pb_parent_events(), self.handed, 0
                if got != want:
                    self.fail(f'{self.what}: type {typ}, left {left} right {right}: the parent got {got:x}, the original\'s {want:x}')
        self.set_drag(kind, 0, 0)
        o.u32(block + 0x474, was)
        p.probe_ck_parent(2, bid, 2)
        self.check(f'{self.what}: keys')
        x, y = inv.INV_AT[0] + 0x20, inv.INV_AT[1]
        for at in (y - 1, y, y + inv.INV_H, y + inv.INV_H + 1):
            self.send(kind, k, 7, x, at)
        if o.r32(a + about) == 0:
            text = self.xr.choice(self.DESCRIPTIONS)
            o.u32(a + about, self.heap_text(text))
            p.probe_ivc_describe(kind, k, text.encode())
        self.send(kind, k, 7, x, y + 0x20)
        got, want = p.probe_ivc_digit(kind, k), o.read(o.r32(a + about) + 3, 1)[0]
        if got != want:  # the test's fonts are all one, so no pixel shows it
            self.fail(f'{self.what}: the description\'s font digit is {got}, the original\'s {want}')

    def no_icon(self):
        self.o.u32(self.logistics + 0x189c, 0)
        self.probe.probe_ck_no_icon()

    def deploy(self):
        rows = [(self.xr.choice([-1, 0, 1, 5]), self.xr.choice([-1, 0, 2])) for _ in range(12)]
        for k, (m, v) in enumerate(rows):
            self.o.u32(self.logistics + 0x2a0 + 8 * k, u(m)), self.o.u32(self.logistics + 0x2a4 + 8 * k, u(v))
            self.probe.probe_ivc_deployed(k, m, v)

    def deployed(self):
        out = (I32 * 24)()
        self.probe.probe_ivc_deployed_read(out)
        want = [s32(self.o.r32(self.logistics + 0x2a0 + 4 * k)) for k in range(24)]
        if list(out) != want:
            self.fail(f'{self.what}: the deployed table is {list(out)}, the original\'s {want}')

    def lab_count(self, total):
        """The lab's mechs and vehicles together, by the vehicles' count (their list is empty)"""
        o = self.o
        mechs = o.r32(o.r32(self.logistics + 0x1cc) + 4)
        vehicles = 0 if total is None else total - mechs
        o.u32(o.r32(self.logistics + 0x1d0) + 4, vehicles)
        self.probe.probe_l17_counts(mechs, vehicles)

    def mech_corners(self, rnd):
        x = self.xr
        take = lambda: x.choice(self.listed(0))  # noqa: E731
        self.use(0), self.show(0)
        for typ in (1, 3):
            k = take()
            self.drop(0, k, typ, (-3, -3), self.no_icon)
            self.back(0, k)
        for pane in (1, 0):
            for at in self.edges(pane):
                k = take()
                self.drop(0, k, 1, at)
                self.back(0, k)
                self.seen['edges'] += 1
        for typ in (1, 3):  # a mech the mission needs isn't sold
            k = take()
            self.put(0, k, 1)
            self.drop(0, k, typ, self.inside_list())
            self.back(0, k)
            self.put(0, k, 0)
        for k in range(len(self.mechs)):  # calcMechCost starts from it: the price is 0 without
            self.put(4, k, 1001 + 300 * k)
        self.priced = True
        for n, (tons, group) in enumerate(self.TONNAGES):
            for typ in (1, 3):
                k = take()
                self.o.write(self.mechs[k] + 0x24, struct.pack('<f', tons))
                self.probe.probe_l17_cur(k, tons)
                self.put(0, k, 0)
                self.network_game(*((0, 0), (0, 1), (1, 0), (1, 1))[(n + typ // 2 + rnd) % 4])
                offers = self.seen['offers']
                self.drop(0, k, typ, self.inside_list())
                if self.seen['offers'] != offers + 1:
                    self.fail(f'{self.what}: {tons} tons: no sell dialog')
                self.offers[group] += 1
                if typ == 3 and n % 2 and group == rnd % 4:
                    self.sell(0, 1, k, x.randrange(1, 5000))
                    self.check(f'{self.what}: {tons} tons sold')
                    self.sold[group] += 1
                else:
                    self.back(0, k)
        self.priced = False
        self.network_game(0, 1)
        self.use(1), self.show(0)
        for total in (0xf, 0x10):
            for typ in (1, 3):
                points = [self.inside_list()] if typ == 3 or total == 0x10 else self.edges(1)
                for at in points:
                    k = take()
                    self.deploy()
                    self.drop(0, k, typ, at, lambda: self.lab_count(total - (typ == 3)))  # a right release adds the mech first
                    self.deployed()
                    self.lab_count(None)
                    self.back(0, k)
        for at in self.edges(0):
            k = take()
            self.drop(0, k, 1, at)
            self.back(0, k)
            self.seen['edges'] += 1

    def ready_lab(self, m):
        """The lab with mech m selected and without a pilot, so a pilot can be taken"""
        self.chosen(m)
        self.put(1, m, -1)
        self.show(1)

    def pilot_corners(self, rnd):
        x = self.xr
        take = lambda: x.choice(self.listed(1))  # noqa: E731
        self.use(0), self.show(1)
        for typ in (1, 3):
            k = take()
            self.drop(1, k, typ, (-3, -3), self.no_icon)
            self.back(1, k)
        for pane in (1, 0):
            for at in self.edges(pane):
                k = take()
                self.drop(1, k, 1, at)
                self.back(1, k)
                self.seen['edges'] += 1
        for on, solo in ((0, 0), (0, 1), (1, 0), (1, 1)):
            for typ in (1, 3):
                self.network_game(on, solo)
                k, offers = take(), self.seen['offers']
                self.drop(1, k, typ, self.inside_list())
                if self.seen['offers'] != offers + 1:
                    self.fail(f'{self.what}: no sell dialog')
                self.back(1, k)
        self.network_game(0, 1)
        k = take()
        self.put(3, k, 0)
        self.send(1, k, 7, *self.spot())
        self.high_rank(take())

        self.use(1)
        mechs = self.listed(0, 1)
        left, top, _, _ = self.rect(1)
        middle = lambda row: (left + 0x30, top + 0x70 * row + 0x20)  # noqa: E731
        fewer = lambda: self.probe_counts(len(mechs) - 1)  # noqa: E731
        drops = [(1, middle(row), None) for row in range(len(mechs) + 1)] + [(1, middle(len(mechs) - 1), fewer)]
        drops += [(1, middle(0), lambda: self.chosen(-1)), (3, middle(0), None)]
        drops += [(1, at, None) for at in self.edges(1) + self.edges(0)]
        drops += [(3, at, lambda: self.chosen(-1)) for at in self.edges(0)]
        for n, (typ, at, ready) in enumerate(drops):
            self.ready_lab(mechs[n % len(mechs)] if ready is not fewer else mechs[-1])
            k = take()
            self.drop(1, k, typ, at, ready)
            if ready is fewer:
                self.probe_counts(len(mechs))
            self.back(1, k)
        self.ready_lab(mechs[0])
        for typ, left, right in ((1, 0, 1), (3, 1, 0)):  # a press with the other button's drag on
            self.set_drag(1, left, right)
            self.send(1, take(), typ, *self.spot())
            self.set_drag(1, 0, 0)
        self.ready_lab(mechs[0])  # the row of the selected mech, for certain
        k = take()
        self.drop(1, k, 1, middle(0))
        self.back(1, k)
        self.chosen(-1), self.show(1)
        for typ in (1, 3):  # no mech to put a pilot in: each is dark and can't be taken
            self.send(1, take(), typ, *self.spot())
            if self.o.r32(inv_drag(5)) or self.o.r32(inv_drag(8)):
                self.fail(f'{self.what}: a dark pilot was taken')

    def probe_counts(self, mechs):
        self.o.u32(self.o.r32(self.logistics + 0x1cc) + 4, mechs)
        self.probe.probe_l17_counts(mechs, 0)

    def high_rank(self, k):
        """A rank past 3 has no name: the original draws what its stack held, here zeros, as the port's buffer"""
        rank = self.o.r32(self.pilots[k] + 0x34)
        self.put(2, k, 4)
        bid = self.block_id(1, k)
        self.o.write(STACK_LOW, bytes(STACK_HIGH - STACK_LOW))
        self.o.call(PILOT_DRAW, ecx=self.addr[bid])
        self.probe.probe_ivc_draw(bid)
        self.check(f'{self.what}: pilot {k} drawn with rank 4')
        self.put(2, k, rank)

    def end_blocks(self, kind):
        """The blocks' destroy, again on what it emptied, then their destructors"""
        o, p = self.o, self.probe
        blocks = [self.block_of[a] for a in self.nodes(kind) if self.block_of[a] not in self.dead]
        for m, bid in enumerate(blocks):
            if kind == 0 and m % 2 == 0:
                for again in range(2):
                    o.call(DELETE_DIAGRAM, ecx=self.addr[bid])
                    p.probe_ivc_diagram(bid)
                    self.check(f'{self.what}: block {bid}\'s diagram deleted {again + 1} times')
            for again in range(2):
                o.call(self.DESTROY[kind], ecx=self.addr[bid])
                p.probe_ck_destroy(2, bid, 0)
                self.check(f'{self.what}: block {bid} destroyed {again + 1} times')
        for m, bid in enumerate(blocks):
            free = int(m > 0)  # the first keeps its memory
            o.call(o.r32(o.r32(self.addr[bid])), ecx=self.addr[bid], stack_args=(free,))
            p.probe_ck_destroy(2, bid, 1 + free)
        self.compare_heap(self.lheap, 'logisticsHeap', f'{self.what} (deleted)')


def drop_point(r):
    """A point on or just off the inventory pane, on or just off the list pane, or anywhere on the screen."""
    (ix, iy), (px, py) = inv.INV_AT, inv.LIST_AT
    return r.choice([(ix + r.randrange(-4, inv.INV_W + 8), iy + r.randrange(-4, inv.INV_H + 8)),
                     (px + r.randrange(-4, inv.PANE_W + 4), py + r.randrange(-4, inv.PANE_H + 4)),
                     (px + r.randrange(0, inv.PANE_W - 0xd), py + r.randrange(0, inv.PANE_H)),
                     (r.randrange(0, inv.SCREEN_W), r.randrange(0, inv.SCREEN_H))])


def inv_drag(k):
    return DRAG + 4 * k + (0 if k < 4 else 0)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 10
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 248)
    t = Corners()
    try:
        for rnd in range(rounds):
            t.run(r, rnd)
            if rnd < 3:
                t.right_drops(random.Random(450 + rnd), rnd)
            if rnd < 4:
                t.corners(rnd)
        if rounds >= 4 and not (all(t.offers) and all(t.sold)):
            t.fail(f'a tonnage class without a sale: {t.offers} sell dialogs, {t.sold} sales')
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: the mech lab\'s inventory blocks, {rounds} rounds ({s["events"]} events, {s["drags"]} drags, {s["drops"]} drops, '
                 f'{s["sells"]} sell callbacks, {s["speeches"]} speeches, {s["ranks"]} ranks with no name, {s["rights"]} right drops, '
                 f'{s["corners"]} rounds of corners with {s["edges"]} drops on an edge, '
                 f'{"/".join(map(str, t.offers))} sell dialogs and {"/".join(map(str, t.sold))} sales of light/medium/heavy/assault mechs, {s["blocks"]} blocks, {s["ports"]} port compares, '
                 f'{s["screens"]} screen compares, {s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
