"""The potential contacts on both sides (docs/teams.md): the real PotentialContactManager, made in objectCache from a
FIT file as Scenario makes it, its fields and records compared. For the tests whose objects make contacts
(test_gameobj.py, test_artlry.py, test_trains.py) and test_teams.py.

The test gives a world with systemHeap and objectCache on both sides (the same addresses), `call`, `check` and the
probe; the original's objects stand at their own addresses and the port's name the same blocks (BaseObject::blockOf),
so each record's bytes match the original's byte for byte, its owner too.
"""
import ctypes
import struct
from pathlib import Path

from fastfiles import s32
from packfiles import FIT_CLOSE, FIT_CTOR, FIT_OPEN

PCM_NEW, PCM_DELETE, PCM_INIT, PCM_ADD = 0x00658780, 0x006587a0, 0x006587c0, 0x00658900
PCM_COUNTS, PCM_REMOVE, PCM_MOVE, PCM_UPDATE, PCM_DESTROY = (0x00658970, 0x00658a80, 0x00658b50, 0x00658bb0,
                                                             0x00658c30)
PC_INIT, PC_UPDATE = 0x00658650, 0x006586a0
POTENTIAL_CONTACT_MANAGER, SENSOR_SYSTEM_MANAGER = 0x007dd0b0, 0x007dd0b4
FILE_NEW, FILE_DELETE = 0x006453a0, 0x006453d0  # File::operator new and delete (systemHeap)
RECORD = 0x60
MANAGER_SIZE = 0x1c

U32, I32, P, S = ctypes.c_uint32, ctypes.c_int32, ctypes.c_void_p, ctypes.c_char_p
SIGNATURES = {
    'probe_pcm_new': ([], P), 'probe_pcm_delete': ([P], None), 'probe_pcm_init': ([P, P], I32),
    'probe_pcm_set': ([P], None), 'probe_pcm_block': ([P], U32), 'probe_pcm_fields': ([P, ctypes.POINTER(U32)], None),
    'probe_pcm_owner': ([P, I32], P), 'probe_pcm_record': ([P, I32], P), 'probe_pcm_index': ([P, P], I32),
    'probe_pcm_add': ([P, I32, P, I32], P), 'probe_pcm_remove': ([P, P], None),
    'probe_pcm_move': ([P, P, I32, I32], None), 'probe_pcm_counts': ([P, ctypes.POINTER(I32), I32, I32], I32),
    'probe_pcm_update': ([P], None), 'probe_pcm_destroy': ([P], None),
    'probe_pc_write': ([P, I32, S, I32], None), 'probe_pc_update': ([P, P], None),
}


def bind(probe):
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(probe, name)
        fn.argtypes, fn.restype = args, res


def write_fit(name, count, block='PotentialContactManager', key='MaxPotentialContacts'):
    lines = ['FITini', f'[{block}]'] + ([f'l {key}={count}'] if count is not None else []) + ['FITend']
    Path(name).write_bytes(('\r\n'.join(lines) + '\r\n').encode())


class Contacts:
    """The manager on both sides: `orig` (its block) and `port` (the probe's pointer). `owner_of(orig)` gives the
    port's object for an original's (to compare the port's owners table)."""

    def __init__(self, t, count, owner_of=None, what='contacts'):
        self.t, self.count, self.owner_of = t, count, owner_of or (lambda a: None)
        bind(t.probe)
        self.orig = t.call(PCM_NEW, args=(MANAGER_SIZE,))
        self.port = t.probe.probe_pcm_new()
        t.check(f'{what}: the manager\'s block', self.orig, t.probe.probe_pcm_block(self.port))
        self.init(count, what)
        t.o.u32(POTENTIAL_CONTACT_MANAGER, self.orig)
        t.probe.probe_pcm_set(self.port)

    def init(self, count, what, fit='contacts.fit', block='PotentialContactManager'):
        """PotentialContactManager::init from a FIT file with that count (None: the key left out) on both sides;
        the answer compared and returned."""
        t, p = self.t, self.t.probe
        write_fit(fit, count, block)
        f = t.call(FILE_NEW, args=(0x60,))
        t.call(FIT_CTOR, ecx=f)
        pf = p.probe_fit_new()
        t.check(f'{what}: open', s32(t.call(FIT_OPEN, ecx=f, args=(t.cstr(fit), 1, 50))),
                p.probe_fit_open(pf, fit.encode(), 1))
        a = s32(t.call(PCM_INIT, ecx=self.orig, args=(f,)))
        c = p.probe_pcm_init(self.port, pf)
        t.check(f'{what}: init', a, c)
        t.call(FIT_CLOSE, ecx=f)
        t.call(FILE_DELETE, args=(f,))
        p.probe_fit_close(pf)
        p.probe_fit_delete(pf)
        self.count = max(0, self.fields()[0][0]) if a == 0 else 0
        return a

    def destroy(self):
        self.t.call(PCM_DESTROY, ecx=self.orig)
        self.t.probe.probe_pcm_destroy(self.port)

    def reset(self, what):
        """destroy, then init again with the same count (a fresh array: the tests' rounds start clean)."""
        self.destroy()
        self.init(self.count, what)

    # Records.
    def base(self):
        return self.t.o.r32(self.orig + 0x14)

    def record(self, i):
        """The i-th record: (original's address, port's pointer)."""
        return self.base() + RECORD * i, self.t.probe.probe_pcm_record(self.port, i)

    def index(self, orig):
        b = self.base()
        return (orig - b) // RECORD if b and orig and b <= orig < b + RECORD * self.count else -1

    def port_record(self, orig):
        i = self.index(orig)
        return self.t.probe.probe_pcm_record(self.port, i) if i >= 0 else None

    def write(self, orig, offset, data):
        """Bytes of a record set on both sides (a test's view of a contact)."""
        self.t.o.write(orig + offset, data)
        self.t.probe.probe_pc_write(self.port_record(orig), offset, data, len(data))

    def add(self, side, orig_object, port_object, level):
        a = self.t.call(PCM_ADD, ecx=self.orig, args=(side & 0xffffffff, orig_object, level & 0xff))
        c = self.t.probe.probe_pcm_add(self.port, side, port_object, level)
        return a, c

    # Comparing.
    def fields(self):
        o = self.t.o
        a = list(struct.unpack('<7I', o.read(self.orig, MANAGER_SIZE)))
        out = (U32 * 7)()
        self.t.probe.probe_pcm_fields(self.port, out)
        return a, list(out)

    def compare(self, what):
        """The manager's fields, every record's bytes, and the port's owners (the original's owner's object)."""
        t = self.t
        a, c = self.fields()
        names = ('maxContacts', 'numFree', 'lists[0]', 'lists[1]', 'lists[2]', 'contacts', 'freeList')
        for n, x, y in zip(names, a, c):
            t.check(f'{what}: the contact manager\'s {n}', hex(x), hex(y))
        base = a[5]
        if not base:
            return
        orig = t.o.read(base, RECORD * self.count)
        first = t.probe.probe_pcm_record(self.port, 0)
        port = ctypes.string_at(first, RECORD * self.count) if first else b''
        if orig != port:
            k = next(i for i in range(len(orig)) if i >= len(port) or orig[i] != port[i])
            i = k // RECORD
            t.check(f'{what}: contact {i} (+{k % RECORD:#x})', orig[RECORD * i:RECORD * (i + 1)].hex(),
                    port[RECORD * i:RECORD * (i + 1)].hex())
        for i in range(self.count):
            owner = struct.unpack_from('<I', orig, RECORD * i + 2)[0]
            want = self.owner_of(owner) if owner else None
            got = t.probe.probe_pcm_owner(self.port, i)
            if owner and want is not None:
                t.check(f'{what}: contact {i}\'s owner', hex(want), hex(got or 0))
            elif not owner:
                t.check(f'{what}: contact {i} (free or ownerless)\'s owner', 0, got or 0)
