"""The corners of the logistics dialogs the random rounds of test_logistics_dialogs.py don't reach (MC1-409), on its heap
and compares: dialogs drawn before they have a text, a purchase without a title or a text and of no known type, the edges of
the purchase dialog's buttons and arrows, the arrows refused, at the maximum and at nothing, the plain box drawn again over
its backdrop, the dialog buttons disabled and with an event routine, a click beside the buttons and one the dialog hands to
a button, a line that fits, the setters and the getters, and the two buttons' destructors, freeing and not."""
import test_widgets as tw
from test_logistics_panes import LOBJ_NEW, info

REUSABLE, REFIT, PURCH, LOGBOX = 42, 43, 44, 45
LEFT_DOWN, LEFT_UP, TIMER = 1, 4, 0x13
OK, CANCEL, UP, DOWN = (0x50, 0x88), (0x80, 0x88), (0x95, 0x55), (0x95, 0x5e)
# Just past each edge of the purchase dialog's two buttons and two arrows: nothing happens.
EDGES = ((0x3f, 0x88), (0x6f, 0x88), (0x50, 0x82), (0x50, 0x8f), (0x76, 0x88), (0xa6, 0x88), (0x80, 0x82), (0x80, 0x8f),
         (0x91, 0x55), (0x9b, 0x55), (0x95, 0x52), (0x95, 0x5a), (0x91, 0x5e), (0x9b, 0x5e), (0x95, 0x62))
CORNERS = ((0x40, 0x83), (0x6e, 0x8e), (0x77, 0x83), (0xa5, 0x8e), (0x92, 0x53), (0x9a, 0x59), (0x92, 0x5b), (0x9a, 0x61))
CASES = ('fresh', 'nameless', 'no type', 'edges', 'refused', 'limits', 'redrawn', 'other port', 'disabled', 'routines', 'beside',
         'handed on', 'fits', 'getters', 'left', 'not freed')


class Corners:
    def __init__(self, t, rd, rnd):
        self.t, self.rd, self.where = t, rd, f'round {rnd} corners'
        for case in CASES:
            t.seen.setdefault(case, 0)

    def make(self, kind):
        return self.t.make_d(kind, 20, 10, 181, 156)

    def call(self, k, op, *args, text=None, what=''):
        t = self.t
        return self.rd.call(op, t.index(t.made[k]), *args, text=text, what=f'{self.where}: {what}')

    def kid(self, k, which, op, *args, text=None, what=''):
        t = self.t
        return self.rd.call(op, t.index(t.o.r32(t.made[k] + 0x4d8 + 4 * which)), *args, text=text,
                            what=f'{self.where}: {what}')

    def field(self, k, off):
        return self.t.o.r32(self.t.made[k] + off)

    def want(self, said, what):
        if not said:
            self.t.fail(f'{self.where}: {what}')

    def mouse(self, k, at, typ=LEFT_DOWN, what=''):
        _, gx, gy, *_ = info(self.t, self.t.made[k])
        self.call(k, 0, typ, gx + at[0], gy + at[1], 0, 0, what=f'{what} {at[0]:#x}, {at[1]:#x}')

    def run(self):
        self.purchase()
        self.box()
        self.reusable()
        self.refit()
        self.not_freed()

    def purchase(self):
        t, seen = self.t, self.t.seen
        k = self.make(PURCH)
        self.call(k, 478, 100000, 0, what='points')
        for title, body in ((b'', b''), (b'a title', b''), (b'', b'a text'), (b'', b'')):
            self.call(k, 460, 0, 7, 5, 0, 0, text=title + b'\x01' + body, what=f'a purchase {title!r} {body!r}')
            self.call(k, 466, what='activated')
            seen['nameless'] += 1
        self.call(k, 460, 8, 7, 5, 0, 0, text=b'a\x01b', what='a purchase of no known type')
        self.call(k, 466, what='no type, activated')
        seen['no type'] += 1
        # The buttons and the arrows, inside their corners and just past their edges.
        for spinner in (5, 1):
            self.call(k, 460, 0, 7, spinner, 0, 0, text=b'a\x01b', what=f'a purchase of up to {spinner}')
            for at in EDGES + CORNERS + (UP, DOWN):
                self.call(k, 466, what='activated')
                self.call(k, 479, 2, what='amount')
                self.mouse(k, at, what=f'up to {spinner}: down at')
                amount = self.field(k, 0x4e0)
                if at in EDGES or spinner == 1:
                    self.want(amount == 2, f'{at} changed the amount')
                self.mouse(k, at, LEFT_UP, what='up at')
                seen['edges'] += 1
        # The odd types (the sales) but 5 refuse the arrows.
        for kind in range(8):
            self.call(k, 460, kind, 7, 5, 0, 0, text=b'a\x01b', what=f'type {kind}')
            self.call(k, 466, what=f'type {kind}, activated')
            for at in (UP, DOWN):
                self.call(k, 479, 2, what='amount')
                self.mouse(k, at, what=f'type {kind}: down at')
                self.want((self.field(k, 0x4e0) == 2) == (kind in (1, 3, 7)), f'type {kind}: the wrong arrow')
                self.mouse(k, at, LEFT_UP, what='up at')
            seen['refused'] += 1
        # The maximum and nothing, by the arrows and by their timer.
        self.call(k, 460, 0, 7, 5, 0, 0, text=b'a\x01b', what='a purchase of up to 5')
        self.call(k, 466, what='activated')
        for at, up, end, before in ((UP, 1, 5, 4), (DOWN, 0, 0, 1)):
            for amount in (end, before):
                self.call(k, 479, amount, what=f'amount {amount}')
                self.mouse(k, at, what=f'amount {amount}: down at')
                self.want(self.field(k, 0x4e0) == end, f'amount {amount}: not {end}')
                self.mouse(k, at, LEFT_UP, what='up at')
                self.call(k, 479, amount, what=f'amount {amount}')
                self.call(k, 478, 100000, up, what='the arrow held')
                self.mouse(k, at, TIMER, what=f'amount {amount}: the timer at')
                self.want(self.field(k, 0x4e0) == end, f'amount {amount}, the timer: not {end}')
                seen['limits'] += 1
        self.mouse(k, OK, 0x1e, what='an event of no kind it knows at')
        self.call(k, 99, what='delete the purchase')

    def box(self):
        t = self.t
        k, other = self.make(LOGBOX), self.make(LOGBOX)
        self.call(k, 469, what='the box activated')
        backdrop = self.field(k, 0x4d0)
        self.call(k, 481, -1, what='to be drawn again')
        self.call(k, 471, what='drawn again over its backdrop')
        self.want(backdrop and self.field(k, 0x4d0) == backdrop and self.field(k, 0x4d4) == 0, 'the backdrop was made again')
        t.seen['redrawn'] += 1
        p = self.make(PURCH)
        self.call(p, 460, 0, 7, 5, 0, 0, text=b'a\x01b', what='a purchase')
        self.call(p, 487, t.index(t.made[other]), what='the other box\'s port')
        self.call(p, 466, what='the purchase shown on the other port')
        t.seen['other port'] += 1
        for j in (p, k, other):
            self.call(j, 99, what='delete a box')

    def reusable(self):
        t, seen = self.t, self.t.seen
        k = self.make(REUSABLE)
        self.call(k, 1, what='drawn without a text')
        seen['fresh'] += 1
        self.call(k, 461, text=b'the mech is refit', what='a text')
        self.call(k, 463, 1, what='two buttons')
        self.call(k, 464, what='activated')
        for typ in (LEFT_DOWN, LEFT_UP):
            for at in ((2, 2), (-6, -6)):
                self.mouse(k, at, typ, what='beside the buttons at')
        self.want(t.o.r32(t.made[k] + 0x54), 'a click beside the buttons closed it')
        seen['beside'] += 1
        for which in (1, 0):
            self.call(k, 464, what='activated')
            _, bx, by, *_ = info(t, self.field(k, 0x4d8 + 4 * which))
            for typ in (LEFT_UP, LEFT_DOWN):
                self.call(k, 0, typ, bx + 3, by + 3, 0, 0, what=f'event {typ} for button {which}')
            self.want(not t.o.r32(t.made[k] + 0x54), 'a click on a button did not close it')
            seen['handed on'] += 1
        names = [n.encode() for n in t.names[:3] + t.names[5:]]
        for op, name in ((400, names[0]), (403, names[1]), (401, names[2])):
            self.kid(k, 0, op, text=name, what='a button\'s picture')
        for gray in (None, names[1]):
            if gray:
                self.kid(k, 0, 402, text=gray, what='the disabled picture')
            for off in (1, 0):
                self.kid(k, 0, 406, off, what=f'disabled {off}')
                self.kid(k, 0, 1, what=f'a button drawn, disabled {off}')
            seen['disabled'] += 1
        got = [self.kid(k, 0, 485, which, what=f'getter {which}') for which in range(5)]
        self.want(got == [0, 3, 1, 2, 4], f'the getters give {got}')
        seen['getters'] += 1
        for routine in (1, 0):
            self.kid(k, 0, 482, routine, what=f'the event routine {routine}')
            for off in (1, 0):
                self.call(k, 464, what='activated')
                self.kid(k, 0, 406, off, what=f'disabled {off}')
                _, bx, by, *_ = info(t, self.field(k, 0x4d8))
                for typ in (LEFT_UP, LEFT_DOWN):
                    self.kid(k, 0, 0, typ, bx + 3, by + 3, 0, 0, what=f'event {typ}, routine {routine}, disabled {off}')
                self.want((t.o.r32(t.made[k] + 0x54) != 0) == (off == 1), 'the wrong button closed it')
            seen['routines'] += 1
        self.kid(k, 0, 404, what='the mouse on a button')
        for _ in range(2):
            self.kid(k, 0, 405, what='the mouse off a button')
            seen['left'] += 1
        self.call(k, 99, what='delete the dialog')

    def refit(self):
        t = self.t
        k = self.make(REFIT)
        self.call(k, 1, what='the refit drawn without a text')
        t.seen['fresh'] += 1
        self.want(self.call(k, 473, 20, text=b'ok', what='a line that fits') == 20, 'the line did not fit')
        t.seen['fits'] += 1
        self.call(k, 99, what='delete the refit')

    def not_freed(self):
        k = self.make(LOGBOX)
        for which, free in ((0, 0), (1, 0), (1, 1)):
            self.call(k, 486, which, free, what=f'button {which} destroyed, freed by it {free}')
            self.t.seen['not freed'] += 1
        self.t.compare(f'{self.where}: the buttons freed', heaps=True)
        self.call(k, 99, what='delete the box')


def original_op(t, op, obj, a, b):
    """The new calls' original side."""
    o = t.o
    if op == 481:
        o.u32(obj + 0x4d4, a & 0xffffffff)
    elif op == 482:
        o.u32(obj + 0x4a0, t.log_event if a else 0)
    elif op == 485:
        got = o.call((0x006e06b0, 0x006e06c0, 0x006e06d0, 0x006e06e0, 0x006e06f0)[a], ecx=obj)
        return next((n for n, off in enumerate((0x4c0, 0x4c4, 0x4c8, 0x4cc, 0x4d0)) if got and o.r32(obj + off) == got), -1)
    elif op == 486:
        vtable, dtor, size = ((0x007815a8, 0x006e0700, 0x4ec), (0x007816f0, 0x006e0750, 0x4e4))[a]
        button = o.call(LOBJ_NEW, stack_args=(size,))
        o.call(tw.OBJ_CTOR, ecx=button)
        o.write(button + 0x4ac, bytes(size - 0x4ac))
        o.u32(button, vtable)
        t.vcall(button, 'init', 0, 0, 0x10, 0x10, 0)
        o.call(dtor, ecx=button, stack_args=(b,))
        if b == 0:
            o.call(0x00710d60, stack_args=(button,))
    elif op == 487:
        o.call(0x006e0410, ecx=obj, stack_args=(o.r32(t.objs[a] + 0x4b0),))
    return 0
