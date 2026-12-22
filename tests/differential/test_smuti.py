"""SMUTI (the chat's and the briefing's text interpreter, docs/logistics.md, L5) against the original x86, on
test_widget_boxes.py's heaps, fonts and ports: SMUTI::process (with SMUTI::checkWrap) printing random texts on the
ports of a few boxes, and with no port (the height only).

    .venv/bin/python tests/differential/test_smuti.py [rounds] [seed]

Each of `rounds` (default 30) rounds makes a few boxes, then 40 random calls: a text of words, spaces, the codes
(%c a centered line, %fc<digit> a color, %fl %fm %fs a size, %n, %t<number>, %% and a percent before any other
letter) and a control character or a high byte, printed at a random width and row, on a box's port or on none.
After each call: the result, the text's bytes (a %c line writes over the byte it stopped at), the SMUTI's own state
(its place, its color and size, its line buffer byte for byte) and the pixels. The SMUTI object is the same one every
call, as the system's: what a call leaves is what the next starts with.

After each of the first two rounds, the texts of CORNERS at three widths, on a box's port and on none.

Left out: a color digit outside 0 to 7 (the original's font table has no font past the color's large size for the
drop fonts and reads past the table for others: guarded in the port, FIX (A)), a file (SMUTI::init, which the
mission's briefing runs), and what follows a text's end: the original reads on past the terminator after a %c line or a
font code that runs into it. The bytes after are zero here, so both end there.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_widget_boxes as tb  # noqa: E402
from heaps import s32  # noqa: E402
from original import finish  # noqa: E402
from test_widgets import Fail  # noqa: E402

PROCESS = 0x00728ed0
WORDS = ['alpha', 'Bravo', 'charlie', 'delta', 'echo', 'foxtrot', 'Golf', 'hotel', 'india', 'x', 'WW', 'iii', 'mmm',
         'lance', 'mission', 'the', 'a', 'of', 'strike', 'pilot', 'MechCommander', '1234', '.,;:']


class Smuti(tb.Boxes):
    def __init__(self):
        super().__init__()
        o = self.o
        del o.stubs[tb.SMUTI_PROCESS]
        self.smuti_at = o.alloc(0x128)
        self.seen.update(prints=0, ported=0, corners=0)

    def op(self, op, i, a=0, b=0, c=0, d=0, e=0, text=None, what=''):
        if op not in (600, 601):
            return super().op(op, i, a, b, c, d, e, text=text, what=what)
        o = self.o
        obj = self.objs[i] if i >= 0 else 0
        body = text or b''
        tbuf = ctypes.create_string_buffer(body + b'\0' + bytes(8), len(body) + 9)
        taddr = o.alloc(len(body) + 9)
        o.write(taddr, body + b'\0' + bytes(8))
        if op == 600:
            self.last = (body, a, b)
            port = o.r32(obj + 0x498) if obj else 0
            want = s32(o.call(PROCESS, ecx=self.smuti_at, stack_args=[taddr, port, a & 0xffffffff, b & 0xffffffff]))
        else:
            o.write(taddr, o.read(self.smuti_at + 0x20, 0x100))
            off = (0xc, 0x10, 0x14, 0x18, 0x1c, 0x120, 0x124)[a]
            want = s32(o.r32(self.smuti_at + off))
        got = self.probe.probe_wg_op(op, i, a, b, c, d, e, tbuf)
        if got != want:
            self.fail(f'{what}: op {op} on {i}: {got}, the original {want} (after {self.last})')
        n = len(body) + 1
        if tbuf.raw[:n] != o.read(taddr, n):
            self.fail(f'{what}: op {op} on {i}: the bytes after: port {tbuf.raw[:n]!r}, original {o.read(taddr, n)!r}')
        return want


def make_text(r):
    parts = []
    for _ in range(r.randrange(1, 14)):
        k = r.random()
        if k < 0.5:
            parts.append(r.choice(WORDS))
        elif k < 0.65:
            parts.append(' ' * r.randrange(1, 3))
        elif k < 0.72:
            parts.append(f'%fc{r.randrange(0, 8)}')
        elif k < 0.78:
            parts.append('%f' + r.choice('lmsLMS'))
        elif k < 0.83:
            parts.append('%n')
        elif k < 0.88:
            parts.append(f'%t{r.choice([0, 3, 8, 15, 40, 120, 400])}')
        elif k < 0.91:
            parts.append('%%')
        elif k < 0.94:
            parts.append('%' + r.choice('xqzQ9 .'))
        elif k < 0.97:
            parts.append('%c' + ' '.join(r.choice(WORDS) for _ in range(r.choice([2, 2, 6]))) + '%')
        else:
            parts.append(bytes([r.choice([1, 9, 10, 31])]).decode('latin-1'))
    text = ' '.join(parts) if r.random() < 0.6 else ''.join(parts)
    return text.encode('latin-1')


# The codes at the ends random texts seldom or never give: a centered line of no letter, one that runs into the text's
# end, one of over 0x50 letters in a wide area, a font code of no meaning or cut short, a tab of no number.
CORNERS = [b'%c%ab', b'ab%c%%cd', b'%c%', b'%cab', b'one %calpha beta', b'%c' + b'i' * 0x4f + b'%x', b'%c' + b'i' * 0x50 + b'%x',
           b'%c' + b'i' * 0x51 + b'%x', b'%c' + b'il' * 0x60, b'a%fzb', b'a%fab', b'a%fdb', b'a%ftb', b'a%f[b', b'ab%f', b'ab%fc',
           b'%f', b'%fc', b'ab%t cd', b'ab%t', b'ab%t.cd', b'ab%t:cd', b'ab%tx', b'%', b'ab%']


def corners(t, rnd, box):
    for i in (-1, box):
        for w in (0, 60, 2000):
            for k, text in enumerate(CORNERS):
                what = f'round {rnd} corner {k} {text[:12]!r} on {i}, {w} wide'
                t.op(600, i, w, 5, text=text, what=what)
                for field in range(7):
                    t.op(601, i, field, text=bytes(0xf8), what=f'{what}: state {field}')
                t.compare(what)
                t.seen['corners'] += 1


def run_round(t, r, rnd, calls):
    boxes = []
    for kind in r.sample([tb.TEXT, tb.LABEL, tb.CHAT_INPUT, tb.SCROLL_TEXT], r.randrange(1, 3)):
        k = t.make(kind, r.randrange(0, 100), r.randrange(0, 80), r.randrange(60, 300), r.randrange(30, 150), None, 0, 0)
        boxes.append(t.index(t.made[k]))
    t.walk()
    t.compare(f'round {rnd}: made')
    for n in range(40):
        i = r.choice(boxes) if r.random() < 0.85 else -1
        what = f'round {rnd} call {n}'
        text = make_text(r)
        if r.random() < 0.2:  # a centered line wider than the area, and a tab ending at the width
            text = r.choice([b'%cpilot strike Golf mission delta India%', b'a%c alpha beta gamma delta omega zulu%x']) \
                if r.random() < 0.6 else b'ab%t' + str(r.randrange(3, 40)).encode() + b' cd efgh ijkl'
        w, y = (r.choice([0, 0, 1, 5, 12]) if r.random() < 0.25 else r.randrange(30, 300)), r.randrange(-6, 70)
        t.op(600, i, w, y, text=text, what=what)
        t.seen['prints'] += 1
        t.seen['ported'] += i >= 0
        for field in range(7):
            t.op(601, i, field, text=bytes(0xf8), what=f'{what}: state {field}')
        t.compare(what, heaps=calls % 8 == 0)
        calls += 1
    if rnd < 2:
        corners(t, rnd, boxes[0])
    return calls


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 30
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 233)
    t = Smuti()
    calls = 0
    try:
        for rnd in range(rounds):
            calls = run_round(t, r, rnd, calls)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    s = t.seen
    finish(True, f'OK: SMUTI, {calls} texts in {rounds} rounds ({s["ported"]} on a port, {s["corners"]} corners, {s["pixels"]} pixel compares, '
                 f'{s["heaps"]} heap compares), against the original')


if __name__ == '__main__':
    main()
