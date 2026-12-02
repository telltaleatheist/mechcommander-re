"""LinkedList (lib\\llist.cpp) against the original x86 (docs/heaps.md, Lists).

    .venv/bin/python tests/differential/test_llist.py

Forty links on each side, the original's with a vtable whose destructor records what it deletes. Thousands of
random AddToHead, AddToTail, InsertAfter, Remove (with the link before it, or searched for), Destroy, Kill, Count and
Traverse calls, on links in the list and out of it: after each, the head, the tail, every link's next and the links
deleted (in order) must be the same. A removed link keeps its next, so AddToTail can carry a chain of links in with
it, as the original does.
"""
import ctypes
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import Original, finish, load_probe  # noqa: E402

ADD_HEAD, ADD_TAIL, DESTROY, INSERT_AFTER = 0x0064c730, 0x0064c760, 0x0064c790, 0x0064c7c0
REMOVE, KILL, TRAVERSE, COUNT = 0x0064c800, 0x0064c880, 0x0064c8c0, 0x0064c900
U32, I32, P = ctypes.c_uint32, ctypes.c_int32, ctypes.c_void_p
SIGNATURES = {
    'probe_ll_new': ([], P), 'probe_link_new': ([I32], P), 'probe_link_set_next': ([P, P], None),
    'probe_link_next': ([P], P), 'probe_ll_head': ([P], P), 'probe_ll_tail': ([P], P),
    'probe_ll_add_head': ([P, P], None), 'probe_ll_add_tail': ([P, P], None),
    'probe_ll_insert_after': ([P, P, P], None), 'probe_ll_remove': ([P, P, P], None),
    'probe_ll_destroy': ([P, P, P], None), 'probe_ll_kill': ([P], None),
    'probe_ll_traverse': ([P, ctypes.POINTER(P)], I32), 'probe_ll_count': ([P], U32),
    'probe_ll_deleted': ([ctypes.POINTER(I32)], U32), 'probe_link_revive': ([P, I32], None),
}
LINKS = 40
calls = 0


def fail(what):
    finish(False, f'FAIL: {what}')


class Lists:
    def __init__(self):
        self.probe = load_probe()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o = self.o = Original()
        self.deleted = []
        vtable = o.alloc(16)
        o.stub_import(vtable, self.deleting_destructor, 4)
        self.links = [o.alloc(8) for _ in range(LINKS)]
        for a in self.links:
            o.u32(a, vtable)
            o.u32(a + 4, 0)
        self.ids = {a: i for i, a in enumerate(self.links)}
        self.plinks = [self.probe.probe_link_new(i) for i in range(LINKS)]
        self.pids = {p: i for i, p in enumerate(self.plinks)}
        self.ll = o.alloc(12)
        o.write(self.ll, bytes(12))
        self.pll = self.probe.probe_ll_new()
        self.cell = o.alloc(4)
        self.gone = set()

    def deleting_destructor(self, o):
        self.deleted.append(self.ids[o.ecx])
        return 0

    # Ids on each side: None for null, '?' for a pointer to no link.
    def oid(self, a):
        return None if a == 0 else self.ids.get(a, '?')

    def pid(self, p):
        return None if not p else self.pids.get(p, '?')

    def state(self):
        o, p = self.o, self.probe
        orig = [self.oid(o.r32(self.ll + 4)), self.oid(o.r32(self.ll + 8))]
        orig += [self.oid(o.r32(a + 4)) for a in self.links]
        port = [self.pid(p.probe_ll_head(self.pll)), self.pid(p.probe_ll_tail(self.pll))]
        port += [self.pid(p.probe_link_next(x)) for x in self.plinks]
        return orig, port

    def check(self, what):
        a, b = self.state()
        if a != b:
            fail(f'{what}: (head, tail, nexts) original {a}, port {b}')
        out = (I32 * LINKS)()
        n = self.probe.probe_ll_deleted(out)
        if self.deleted != list(out[:n]):
            fail(f'{what}: deleted original {self.deleted}, port {list(out[:n])}')
        self.gone.update(self.deleted)
        self.deleted = []

    def call(self, addr, args=()):
        global calls
        calls += 1
        return self.o.call(addr, ecx=self.ll, stack_args=args)

    def arg(self, i):
        return (0, None) if i is None else (self.links[i], self.plinks[i])

    def chain(self):
        """The ids reached from the head (the original's), stopping at a repeat."""
        out, a = [], self.o.r32(self.ll + 4)
        while a and self.ids[a] not in out:
            out.append(self.ids[a])
            a = self.o.r32(a + 4)
        return out

    def next_of(self, i):
        return self.oid(self.o.r32(self.links[i] + 4))


def main():
    s = Lists()
    r = random.Random(64)
    o, p = s.o, s.probe
    revived = 0
    for i in range(6000):
        if len(s.gone) > LINKS // 2:  # deleted links made again, their next null, so the list doesn't run dry
            for x in sorted(s.gone):
                o.u32(s.links[x] + 4, 0)
                p.probe_link_revive(s.plinks[x], x)
            revived += len(s.gone)
            s.gone.clear()
            s.check(f'op {i}, revived')
        inside = s.chain()
        outside = [x for x in range(LINKS) if x not in inside and x not in s.gone]
        k = r.random()
        if k < 0.2 and outside:
            x = r.choice(outside)
            # A stale next that leads back into the list, to itself or to a deleted link is cut first, so the list
            # can't become a loop; any other chain comes in with it.
            seen, n = {x}, s.next_of(x)
            while n is not None and n not in seen and n in outside:
                seen.add(n)
                n = s.next_of(n)
            if n is not None:
                o.u32(s.links[x] + 4, 0)
                p.probe_link_set_next(s.plinks[x], None)
            which = r.choice((ADD_HEAD, ADD_TAIL))
            s.call(which, (s.links[x],))
            (p.probe_ll_add_head if which == ADD_HEAD else p.probe_ll_add_tail)(s.pll, s.plinks[x])
            step = f'{"AddToHead" if which == ADD_HEAD else "AddToTail"}({x})'
        elif k < 0.3 and outside and inside:
            x, after = r.choice(outside), r.choice(inside)
            s.call(INSERT_AFTER, (s.links[after], s.links[x]))
            p.probe_ll_insert_after(s.pll, s.plinks[after], s.plinks[x])
            step = f'InsertAfter({after}, {x})'
        elif k < 0.55:
            x = r.choice(inside + outside) if inside or outside else None
            prev = None
            if x in inside and inside.index(x) > 0 and r.random() < 0.5:
                prev = inside[inside.index(x) - 1]
            which = DESTROY if r.random() < 0.3 and x is not None else REMOVE
            if x is None and prev is None and which == REMOVE:
                a, b = s.arg(None)
            else:
                a, b = s.arg(x)
            s.call(which, (a, s.arg(prev)[0]))
            (p.probe_ll_destroy if which == DESTROY else p.probe_ll_remove)(s.pll, b, s.arg(prev)[1])
            step = f'{"Destroy" if which == DESTROY else "Remove"}({x}, {prev})'
        elif k < 0.57:
            s.call(KILL)
            p.probe_ll_kill(s.pll)
            step = 'Kill'
        else:
            a, b = s.call(COUNT), p.probe_ll_count(s.pll)
            if a != b:
                fail(f'op {i}: Count original {a}, port {b}')
            o.u32(s.cell, 0)
            cur = P(None)
            seq_a, seq_b = [], []
            for _ in range(LINKS + 2):
                ra = s.call(TRAVERSE, (s.cell,))
                rb = p.probe_ll_traverse(s.pll, ctypes.byref(cur))
                seq_a.append((ra, s.oid(o.r32(s.cell))))
                seq_b.append((rb, s.pid(cur.value)))
                if not ra:
                    break
            if seq_a != seq_b:
                fail(f'op {i}: Traverse original {seq_a}, port {seq_b}')
            step = 'Count, Traverse'
        s.check(f'op {i} ({step})')
    finish(True, f'ok: 6000 random list steps, {calls} calls with the same links, ends and deletions; '
                 f'{revived + len(s.gone)} links deleted')


if __name__ == '__main__':
    main()
