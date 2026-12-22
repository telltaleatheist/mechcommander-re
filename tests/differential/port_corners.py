"""The corners of lport.cpp the rounds of test_logistics_panes.py don't reach (MC1-409): an lPort on its own (the heap full
at each of its blocks, a bitmap with no pixels, as screenPort, a picture that is missing or empty), lObject's init with the
heap full or its routines set, and an lObject with an icon, an animation, a background from aObject, a slide in progress,
iconized, or known to the application when it is deleted. docs/logistics.md."""
import ctypes
import random
import struct
from pathlib import Path

import test_widgets as tw
from heaps import FREE, MALLOC, s32
from test_widgets import u

I32, P, S, PI32 = ctypes.c_int32, ctypes.c_void_p, ctypes.c_char_p, ctypes.POINTER(ctypes.c_int32)
LPORT_DELETE, LPORT_INIT, LPORT_INIT_NAME, LPORT_RESIZE, LPORT_DESTROY = (0x00710590, 0x007105b0, 0x007106d0,
                                                                          0x00710890, 0x00710910)
LOBJ_NEW, LOBJ_VTABLE, LOBJ_INIT = 0x00710d40, 0x00780f40, 0x00710970
SET_ICON, SET_ANIMATION, SET_BACKGROUND, HIDE_ME = 0x0060fe10, 0x0060fda0, 0x0060fb20, 0x0060ff30
GRAB, SET_TEXT, SET_MODAL, SET_CURRENT = 0x00614910, 0x00614970, 0x006148d0, 0x006149d0
TEXT_OBJECT, MODAL_OBJECT, CURRENT_OBJECT = 0x00614a50, 0x006148f0, 0x00614a60
ANIM_CTOR, ANIM_DTOR, ANIM_INIT, ANIM_LOAD, ANIM_DESTROY = 0x00609450, 0x00609470, 0x00609490, 0x00609530, 0x006094e0
GENERAL_MSG, CLOCK = 0x006440b0, 0x00760010
SIGNATURES = {
    'probe_pc_port': ([I32] * 4 + [S, I32], I32), 'probe_pc_state': ([PI32], I32), 'probe_pc_pixels': ([P], I32),
    'probe_pc_object': ([], None), 'probe_pc_call': ([I32] * 6 + [S], I32), 'probe_pc_set': ([I32, PI32], None),
    'probe_pc_more': ([I32, PI32], I32), 'probe_ar_fatal_hooks': ([], None), 'probe_ar_fatals': ([P], I32),
    'probe_write_folder': ([S], None), 'probe_pc_anim': ([I32, S, PI32], I32), 'probe_tables_count': ([], ctypes.c_uint32),
    'probe_tables_stale': ([], ctypes.c_uint32),
    'probe_heap_malloc': ([P, ctypes.c_uint32], ctypes.c_uint32), 'probe_heap_free': ([P, ctypes.c_uint32], I32),
}


def shapes(r, count, w, h):
    """A table of `count` pictures w by h: strings, runs and skips, every row inside w."""
    head = 8 + 8 * count
    data, at = bytearray(), []
    for _ in range(count):
        at.append(head + len(data))
        data += struct.pack('<hhii4i', w, h, 0, 0, 0, 0, w - 1, h - 1)[:24].ljust(24, b'\0')
        struct.pack_into('<4i', data, len(data) - 16, 0, 0, w - 1, h - 1)
        for _ in range(h):
            x = 0
            while x < w:
                n = min(r.randrange(1, 9), w - x)
                k = r.random()
                if k < 0.2:
                    data += bytes([1, n])
                elif k < 0.6:
                    data += bytes([2 * n, r.randrange(256)])
                else:
                    data += bytes([2 * n + 1]) + bytes(r.randrange(256) for _ in range(n))
                x += n
            data += b'\0'
    table = b'1.10' + struct.pack('<i', count) + b''.join(struct.pack('<ii', a, 0) for a in at)
    return table + bytes(data)


class Corners:
    def __init__(self, t, seed):
        self.t, self.o, self.p, self.r = t, t.o, t.probe, random.Random(seed)
        self.port, self.said, self.n = 0, [], 0
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.p, name)
            fn.argtypes, fn.restype = args, res
        self.o.stub_function(CLOCK, lambda o_: t.tick)
        self.o.stub_function(GENERAL_MSG, self.general_msg)
        self.o.stub_import(tw.GET_CURSOR_POS, lambda o_: (o_.write(o_.arg(0), bytes(8)), 1)[1], 4)
        self.p.probe_ar_fatal_hooks()
        art = Path(t.art_dir.name)
        self.p.probe_write_folder(str(art).encode())  # the error report's files
        (art / 'empty.tga').write_bytes(b'')
        (art / 'walk.shp').write_bytes(shapes(self.r, 3, 20, 14))
        (art / 'icon.shp').write_bytes(shapes(self.r, 1, 16, 16))
        (art / 'small.tga').write_bytes((art / t.names[5]).read_bytes()[:0x312 + 40 * 41])

    def general_msg(self, o):
        at, text = o.arg(0), b''
        while o.read(at + len(text), 1) != b'\0':
            text += o.read(at + len(text), 1)
        self.said.append(text.decode('latin-1'))
        return 0

    def messages(self, what):
        """GeneralMsg's texts: as many reports in the port, the last one's text the same."""
        buf = ctypes.create_string_buffer(1024)
        n = self.p.probe_ar_fatals(buf)
        said, self.said = self.said, []
        if n != len(said) or (said and said[-1] not in buf.value.decode('latin-1')):
            self.t.fail(f'{what}: {n} reports ({buf.value!r}), the original {said}')

    # --- the logistics heap filled ---
    def malloc(self, n):
        a = self.o.call(MALLOC, ecx=self.t.lheap[0], stack_args=(n,))
        b = self.p.probe_heap_malloc(self.t.lheap[1], n)
        if a != b:
            self.t.fail(f'malloc({n}): {b:#x}, the original {a:#x}')
        return a

    def free(self, a):
        self.o.call(FREE, ecx=self.t.lheap[0], stack_args=(a,))
        self.p.probe_heap_free(self.t.lheap[1], a)

    def fill(self, hole):
        """Everything taken but one free block of `hole` bytes, its header in (0: none at all)."""
        kept = self.malloc(hole - 8) if hole else 0
        self.taken = []
        n = 0x400000
        while n >= 4:
            a = self.malloc(n)
            if a:
                self.taken.append(a)
            else:
                n //= 2
        if kept:
            self.free(kept)

    def empty(self):
        for a in self.taken:
            self.free(a)

    # --- the lPort ---
    def on_port(self, op, a=0, b=0, c=0, name=None, screen=0, hole=None, pixels=True):
        what = f'corners {self.n}: port op {op}({a}, {b}, {c}, {name}) screen {screen} hole {hole}'
        self.n += 1
        t, o = self.t, self.o
        if hole is not None:
            self.fill(hole)
        kept = o.r32(tw.SCREEN_PORT)
        if screen:
            o.u32(tw.SCREEN_PORT, self.port)
        want = 0
        if op == 0:
            self.port, want = t.new_lport(), 1
        elif op == 1:
            want = o.call(LPORT_INIT, ecx=self.port, stack_args=(u(a), u(b), u(c)))
        elif op == 2:
            want = o.call(LPORT_INIT_NAME, ecx=self.port, stack_args=(t.cstr(name),))
        elif op == 3:
            want = o.call(LPORT_RESIZE, ecx=self.port, stack_args=(u(a), u(b)))
        elif op == 4:
            o.call(LPORT_DESTROY, ecx=self.port)
        else:
            o.call(LPORT_DESTROY, ecx=self.port)
            o.call(LPORT_DELETE, stack_args=(self.port,))
            self.port = 0
        o.u32(tw.SCREEN_PORT, kept)
        if op == 1 and want == 0 and (c == 0 or screen):
            o.u32(o.r32(self.port + 0xc), 0)  # what malloc left there: never written (the port's is zero)
        got = self.p.probe_pc_port(op, a, b, c, (name or '').encode(), screen)
        if got != s32(want):
            t.fail(f'{what}: {got}, the original {s32(want)}')
        buf = (I32 * 32)()
        got = list(buf[:self.p.probe_pc_state(buf)])
        state = t.lp_port(self.port)
        if want == 3 and len(got) == len(state) == 12:
            got[6] = state[6] = 0  # the old pane still names the window freed: whether the new one took its place
        if got != state:
            t.fail(f'{what}: the port {got}, the original {state}')
        if pixels and self.port:
            w = o.r32(self.port + 0xc)
            size = o.r32(self.port + 4) * o.r32(self.port + 8)
            wanted = o.read(o.r32(w), size) if w and o.r32(w) else None
            out = ctypes.create_string_buffer((size if size < 1 << 20 else 0) + 16)
            n = self.p.probe_pc_pixels(out) if wanted is not None else -1
            if (out.raw[:n] if n >= 0 else None) != wanted:
                t.fail(f'{what}: the port\'s pixels differ')
        self.messages(what)
        if hole is not None:
            self.empty()
        t.compare(what, heaps=True)
        return want

    def ports(self):
        w, h = 10, 10
        window, bits, pane = 0x1c, (w * h + 0xb) & ~3, 0x1c
        op = self.on_port
        # Each block refused, on a new port and on one that has them all; the next call finds what was left.
        for had in (0, 1):
            for hole in (0, window, window + bits):
                op(0)
                if had:
                    op(1, 7, 5, -1)
                op(1, w, h, -1, hole=hole)
                op(4)
                op(1, w, h, -1)
                op(5)
        # A bitmap whose pixels were refused, then a new init.
        op(0)
        op(1, w, h, -1, hole=window)
        op(1, 12, 6, -1)
        # A resize refused, one on no pixels, a destroy with none.
        op(3, 30, 20, hole=0, pixels=False)
        op(3, 9, 11)
        op(3, 30, 20, hole=0, pixels=False)
        op(4)
        op(4)
        op(5)
        # Asked for no pixels.
        op(0)
        op(1, w, h, 0)
        op(1, w, h, -1)
        op(5)
        # As screenPort: no pixels made, none freed.
        op(0)
        op(1, w, h, -1, screen=1)
        op(3, 21, 13, screen=1)
        op(1, w, h, 0, screen=1)
        op(1, w, h, -1)
        op(3, 5, 9, screen=1)
        op(3, w, h)
        op(5)
        # Pictures: there, missing, empty, refused at the file's block and at the port's.
        for name in ('small.tga', 'missing.tga', 'empty.tga', 'small.tga'):
            op(0)
            op(2, name=name)
            op(2, name='small.tga')
            op(5)
        op(0)
        op(2, name='small.tga', hole=0)
        op(2, name='small.tga', hole=0x40)
        op(2, name='small.tga', hole=(0x312 + 40 * 41 + 0xb) & ~3)  # the file fits, the port's window doesn't
        op(2, name='small.tga')
        op(5)

    # --- aAnimation: the shape table registered while it is held (docs/fixes.md, aAnimation::loadShape) ---
    def tables(self, what, held):
        n, stale = self.p.probe_tables_count() - self.held, self.p.probe_tables_stale()
        if n != held or stale != self.stale:
            self.t.fail(f'{what}: {n} shape tables registered, {held} held; {stale - self.stale} stale')

    def animations(self):
        t, o = self.t, self.o
        self.held, self.stale = self.p.probe_tables_count(), self.p.probe_tables_stale()
        a, buf = o.alloc(0x20), (I32 * 5)()
        steps = [(1, None, 0), (1, 'icon.shp', 1), (1, 'walk.shp', 1), (2, 'icon.shp', 1), (2, 'icon.shp', 1), (1, None, 0),
                 (2, 'walk.shp', 1), (1, 'gone.shp', 0), (1, 'walk.shp', 1), (2, 'gone.shp', 0), (2, 'empty.tga', 0),
                 (1, 'icon.shp', 1), (3, None, 0), (3, None, 0), (1, 'walk.shp', 1)]
        o.call(ANIM_CTOR, ecx=a)
        self.p.probe_pc_anim(0, None, buf)
        for op, name, held in steps:
            what = f'corners {self.n}: animation op {op}({name})'
            self.n += 1
            args = () if op == 3 else (t.cstr(name) if name else 0,)
            want = s32(o.call({1: ANIM_INIT, 2: ANIM_LOAD, 3: ANIM_DESTROY}[op], ecx=a, stack_args=args))
            got = self.p.probe_pc_anim(op, name.encode() if name else None, buf)
            state = [s32(o.r32(a)), s32(o.r32(a + 4)), int(o.r32(a + 8) != 0), s32(o.r32(a + 0x10)), s32(o.r32(a + 0x14))]
            if (op != 3 and got != want) or list(buf) != state:
                t.fail(f'{what}: {got} {list(buf)}, the original {want} {state}')
            self.tables(what, held)
            self.messages(what)
            t.compare(what, heaps=True)
        # Deleted without a destroy: the shapes stay in the heap, their table forgotten.
        shapes = o.r32(a + 8)
        o.call(ANIM_DTOR, ecx=a)
        self.p.probe_pc_anim(4, None, buf)
        self.tables('corners: an animation deleted', 0)
        t.compare('corners: an animation deleted', heaps=True)
        o.call(FREE, ecx=t.gui[0], stack_args=(shapes,))
        self.p.probe_heap_free(t.gui[1], shapes)
        # An object's, each set twice, then to a missing file, then to one again, drawn, and the object deleted.
        for op in (2, 3):
            for last in (None, 'walk.shp'):
                k = t.make_l(27, 50, 60, 40, 30, logged=1)
                for name in ('icon.shp', 'walk.shp', 'gone.shp') + ((last,) if last else ()):
                    self.call(k, op, name=name)
                    self.tables(f'corners {self.n}: {name}', int(name != 'gone.shp'))
                    if name != 'gone.shp':
                        self.set(k, state=2 if op == 2 else 0, animating=1)
                        self.on_object(1, k, what='draw')
                        self.on_object(59, k, what='display')
                self.call(k, 10)
                self.tables(f'corners {self.n}: an object deleted', 0)

    # --- the lObject ---
    def more(self, k, what):
        o, t = self.o, self.t
        buf = (I32 * 32)()
        got = list(buf[:self.p.probe_pc_more(k, buf)])
        want = [t.index(o.call(f, ecx=t.app)) for f in (TEXT_OBJECT, MODAL_OBJECT, CURRENT_OBJECT)]
        if k >= 0:
            a = t.made[k]
            want += [o.read(a + 0x64, 1)[0]] + [s32(o.r32(a + off)) for off in (0x68, 0x6c, 0x40, 0x44)]
            for off in (0x47c, 0x480):
                n = o.r32(a + off)
                want += [s32(o.r32(n + f)) for f in (0, 4, 0x10, 0x14)] if n else [-9]
            want.append(int(o.r32(a + 0x478) != 0))
        if got != want:
            t.fail(f'{what}: the fields after: {got}, the original {want}')

    def object(self):
        """A new lObject on both sides, its init not called."""
        o = self.o
        a = o.call(LOBJ_NEW, stack_args=(0x4bc,))
        o.call(tw.OBJ_CTOR, ecx=a)
        o.u32(a, LOBJ_VTABLE)
        self.t.made.append(a)
        self.p.probe_pc_object()
        self.t.walk()
        return len(self.t.made) - 1

    def call(self, k, op, a=0, b=0, c=0, d=0, name=None, hole=None):
        what = f'corners {self.n}: object {k} op {op}({a}, {b}, {c}, {d}, {name}) hole {hole}'
        self.n += 1
        t, o = self.t, self.o
        obj = t.made[k]
        if hole is not None:
            self.fill(hole)
        want = 0
        if op == 0:
            want = o.call(LOBJ_INIT, ecx=obj, stack_args=(u(a), u(b), u(c), u(d), 0, 0))
        elif op == 1:
            o.u32(obj + 0x49c, tw.ROUTINES[0])
            o.u32(obj + 0x4a0, t.log_event)
        elif op in (2, 3, 4):
            want = o.call((SET_ICON, SET_ANIMATION, SET_BACKGROUND)[op - 2], ecx=obj, stack_args=(t.cstr(name),))
        elif op in (5, 6, 7, 8):
            o.call((GRAB, SET_TEXT, SET_MODAL, SET_CURRENT)[op - 5], ecx=t.app, stack_args=(obj,))
        elif op == 9:
            o.call(HIDE_ME, ecx=obj, stack_args=(u(a),))
        elif op == 11:
            t.vcall(obj, 'destroy')
        else:
            o.call(o.r32(o.r32(obj)), ecx=obj, stack_args=(1,))
        got = self.p.probe_pc_call(k, op, a, b, c, d, (name or '').encode())
        if got != s32(want):
            t.fail(f'{what}: {got}, the original {s32(want)}')
        if hole is not None:
            self.empty()
        self.settle()
        self.more(k if t.made[k] else -1, what)
        self.messages(what)
        t.compare(what, heaps=True)
        return s32(want)

    def settle(self):
        """What a call deleted let go of on both sides, and the objects found again."""
        t = self.t
        used = t.blocks_in_use()
        for k, a in enumerate(t.made):
            if a and a not in used:
                t.made[k] = 0
                self.p.probe_wg_forget(k)
        t.walk()

    def on_object(self, op, k, *args, what=''):
        """One of test_logistics_panes.py's calls on made object k."""
        what = f'corners {self.n}: {what or op} on {k} {args}'
        self.n += 1
        t = self.t
        t.op(op, t.index(t.made[k]), *args, what=what)
        self.settle()
        self.more(k if t.made[k] else -1, what)
        t.compare(what, heaps=self.n % 8 == 0)

    def set(self, k, state=0, showing=-1, hidden=0, slide=0, direction=3, saved_x=0, saved_y=0, animating=0):
        o, a = self.o, self.t.made[k]
        v = (state, showing, hidden, slide, direction, saved_x, saved_y, animating)
        for off, x in zip((0x50, 0x54, 0x5c, 0x60, 0x68, 0x6c, 0x490), v[:4] + v[5:]):
            o.u32(a + off, u(x))
        o.write(a + 0x64, bytes([direction]))
        self.p.probe_pc_set(k, (I32 * 8)(*v))

    def objects(self):
        t, r = self.t, self.r
        # init: refused at the port's window, its pixels, its pane and the object's own; routines set before it.
        w, h = 20, 15
        port, window, bits, pane = 0x1c, 0x1c, (w * h + 0xb) & ~3, 0x1c
        for hole in (port, port + window, port + window + bits, port + window + bits + pane, None):
            k = self.object()
            if hole is None:
                self.call(k, 1)
            self.call(k, 0, 30, 40, w, h, hole=hole)
            self.call(k, 10)
        # Icon, animation and background, one and all, then deleted, or destroyed first (~aObject does the rest otherwise).
        for what, destroyed in [(w_, d) for d in (0, 1) for w_ in (1, 2, 4, 7)]:
            k = t.make_l(27, 50, 60, 40, 30, logged=1)
            if what & 1:
                self.call(k, 2, name='icon.shp')
            if what & 2:
                self.call(k, 3, name='walk.shp')
            if what & 4:
                self.call(k, 4, name='small.tga')
                self.on_object_text(113, k, 'pane0.tga')
            self.on_object(1, k, what='draw')
            if destroyed:
                self.call(k, 11)
            self.call(k, 10)
        # Known to the application when deleted, or destroyed first: each alone, then all.
        for ops, destroyed in [(p, d) for d in (0, 1) for p in ((5,), (6,), (7,), (8,), (5, 6, 7, 8))]:
            k = t.make_l(27, 0, 0, 40, 30, logged=1)
            other = t.make_l(27, 10, 5, 40, 30, logged=1)
            for op in ops:
                self.call(k, op)
            self.call(other, 10)
            if destroyed:
                self.call(k, 11)
            self.call(k, 10)
        # resize refused, and an object given a port (no port of its own).
        k = t.make_l(27, 5, 5, 40, 30, None, 1, 12, 9, loose=1)
        for size in ((0, 10), (10, 0), (10, -3), (-1, 10), (40, 30), (40, 31), (22, 31), (22, 31)):
            self.on_object(3, k, *size, what='resize')
        self.on_object(59, k, what='display with no port')
        self.on_object(99, k)

    def on_object_text(self, op, k, text):
        what = f'corners {self.n}: {op} on {k} {text}'
        self.n += 1
        self.t.op(op, self.t.index(self.t.made[k]), text=text.encode(), what=what)
        self.t.compare(what, heaps=True)

    def slides(self):
        """display and draw: the states, the slides out and back in each direction, the animation's clock."""
        t, r = self.t, self.r
        kinds = []
        for what in range(4):
            k = t.make_l(27, 100, 80, 40, 30, logged=1)
            child = t.make(0, 3, 4, 10, 10, None, 1, 1)
            t.op(111, t.index(t.made[k]), t.index(t.made[child]), what='corners: a child')
            if what & 1:
                self.call(k, 2, name='icon.shp')
            if what & 2:
                self.call(k, 3, name='walk.shp')
            self.call(child, 3, name='walk.shp')  # its frame shows whether it is drawn
            self.set(child, animating=1)
            kinds.append((k, what, child))
        for n in range(320):
            k, what, child = r.choice(kinds)
            t.tick = (t.tick + r.choice([0, 20, 66, 67, 68, 200])) & 0x7fffffff
            self.p.probe_wg_tick(t.tick)
            self.on_object(2, k, r.choice([100, 100, r.randrange(-60, tw.W)]), r.choice([80, 80, r.randrange(-60, tw.H)]),
                           -1, what='moveTo')
            a = t.made[k]
            x, y = s32(t.vcall(a, 'globalX')), s32(t.vcall(a, 'globalY'))
            state = r.choice([0, 0, 0, 2])
            slide = r.choice([0, 0, 10, -10, 25, -25, 400, -400, 2000, -2000])
            direction = r.choice([0, 1, 2, 3])
            along = direction in (0, 2)
            saved = [x + r.choice([0, 0, -1, 1, 30, -30]), y + r.choice([0, 0, -1, 1, 30, -30])]
            saved[0 if along else 1] += r.choice([slide, slide, 0, slide - 1, slide + 1])
            self.set(k, state, r.choice([-1] * 7 + [0]), r.choice([0, 0, 0, 1]), slide, direction, *saved,
                     r.choice([0, 1]))
            for _ in range(r.randrange(1, 4)):
                self.on_object(59, k, what=f'display {state} {slide} {direction} {saved}')
            if state != 2 or what & 1:
                self.on_object(1, k, what='draw')
            self.more(child, f'corners {self.n}: the child of {k}, state {state}')
            self.set(k)
        # HideMe's own slides, out and back, to their ends.
        for k, *_ in kinds:
            for direction in range(4):
                self.on_object(2, k, 100, 80, -1, what='moveTo')
                self.set(k, direction=direction)
                for hide in (1, 0):
                    self.call(k, 9, hide)
                    for _ in range(3):
                        self.on_object(59, k, what=f'display, hiding {hide} by {direction}')
        for k, *_ in kinds:
            self.set(k)
            self.on_object(99, k)

    def run(self):
        self.ports()
        self.animations()
        self.objects()
        self.slides()
        for k, a in enumerate(self.t.made):
            if a:
                self.on_object(99, k)
        self.tables('corners: the end', 0)
        self.t.compare('corners: the end', heaps=True)
        return self.n
