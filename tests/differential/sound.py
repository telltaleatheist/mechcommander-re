"""The sound (docs/sound.md) in the original and in the port, side by side, for the sound tests.

The original runs over a DirectSound of our own here: a device and buffers whose methods are Python, answering every
call as the port's stand-in (src/GameOS/dsound.cpp) does, and noting each call on a buffer as the stand-in's trace
does: (the method's vtable offset, the buffer, its arguments). A buffer's bytes live in the emulator, so what the
original writes into its ring is there to compare. Files (the music) are read through winfiles.py's stand-ins; the
clock (timeGetTime) is the test's own.

    from sound import Both
    b = Both()          # both installed afresh: b.reset() between cases
"""
import ctypes
import struct

from original import ROOT, Original, load_probe
from winfiles import install

# The original's functions.
SR_INSTALL = 0x00758200
GOS_CREATE, GOS_DESTROY = 0x007583c0, 0x00758400
GOS_SET_VOLUME, GOS_SET_PAN, GOS_SET_FREQUENCY = 0x00757530, 0x007575a0, 0x00757610
GOS_SET_PROPERTIES, GOS_SET_LOOPING = 0x00757690, 0x00757720
GOS_PLAY, GOS_STOP, GOS_STATUS = 0x00757760, 0x007577f0, 0x00757850
CH_SERVICE = 0x00757ee0
SS_INIT, SS_UPDATE, SS_PLAY_MUSIC, SS_PLAY_SAMPLE = 0x00738250, 0x00739530, 0x0073a2e0, 0x0073a6f0
SS_REMOVE_QUEUED, SS_CHECK, SS_QUEUE = 0x00738ee0, 0x00738fe0, 0x00739040
SS_MOVE, SS_REMOVE_CURRENT = 0x0073b010, 0x0073b060
FATAL, ASSERT = 0x00644180, 0x00644250
CHECK_ANYONE_IN_COMBAT = 0x00738150
WINDOW = 0x006147c0           # aSystem::window
# Its data.
SR_DATA, SR_RESOURCES, SR_UNINSTALLED, READ_ENTRIES = 0x0080a6b0, 0x0080a6a8, 0x0080a744, 0x0080a74c
SOUND_PATH = 0x007aafe0
UNIT_X, UNIT_Y, UNIT_Z = 0x007d8f30, 0x007d8f40, 0x007d8f50
EYE, LOG_PTR, TACTICAL_MAP = 0x007f0918, 0x00808634, 0x00809ef4
RAND_SEED = 0x007a7074
# Import table slots and what each callee pops.
IMP_DS_CREATE, IMP_TIME, IMP_ENTER_CS, IMP_LEAVE_CS = 0x0077a038, 0x0077a304, 0x0077a08c, 0x0077a088
IMP_EXCHANGE, IMP_SMACK_SOUND = 0x0077a10c, 0x0077a358

# The stand-in's answers (src/GameOS/dsound.h).
DS_OK, DSERR_INVALIDPARAM = 0, 0x80070057
PRIMARY, CTRL_FREQUENCY, CTRL_PAN, CTRL_VOLUME = 0x1, 0x20, 0x40, 0x80
RELEASE, GET_POSITION, GET_FREQUENCY, GET_STATUS, LOCK, PLAY = 0x08, 0x10, 0x20, 0x24, 0x2c, 0x30
SET_POSITION, SET_FORMAT, SET_VOLUME, SET_PAN, SET_FREQUENCY, STOP, UNLOCK = 0x34, 0x38, 0x3c, 0x40, 0x44, 0x48, 0x4c
# The method each vtable slot is, with the bytes it pops (this and its arguments, stdcall).
BUFFER_METHODS = {RELEASE: 4, GET_POSITION: 12, GET_FREQUENCY: 8, GET_STATUS: 8, LOCK: 32, PLAY: 16,
                  SET_POSITION: 8, SET_FORMAT: 8, SET_VOLUME: 8, SET_PAN: 8, SET_FREQUENCY: 8, STOP: 4, UNLOCK: 20}
BUFFERS = 0x40000000          # the fake buffers' bytes, from the start again on each reset
BUFFERS_SIZE = 0x04000000

# A channel's fields (SoundChannel, by offset) the tests compare, with how each is read in the original.
CHANNEL_FIELDS = (0x00, 0x04, 0x08, 0x0c, 0x10, 0x14, 0x18, 0x20, 0x24, 0x28, 0x30, 0x34, 0x38, 0x40, 0x44, 0x48)

I32, U32, P, F = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_float
SIGNATURES = {
    'probe_snd_reset': ([], None), 'probe_snd_install': ([I32], None), 'probe_snd_time': ([U32], None),
    'probe_snd_trace': ([ctypes.POINTER(U32), I32], I32),
    'probe_gos_set_volume': ([I32, F], None), 'probe_gos_set_pan': ([I32, F], None),
    'probe_gos_set_frequency': ([I32, F], None), 'probe_gos_set_properties': ([I32, U32], None),
    'probe_gos_set_looping': ([I32, I32], None), 'probe_gos_play': ([I32, P], I32), 'probe_gos_stop': ([I32], None),
    'probe_gos_status': ([I32], I32), 'probe_gos_create': ([ctypes.c_char_p, I32], P),
    'probe_gos_destroy': ([P], None), 'probe_channel_service': ([I32], I32), 'probe_streams_service': ([], None),
    'probe_channel_set_position': ([I32, U32], None),
    'probe_channel_ring': ([I32, ctypes.POINTER(U32)], ctypes.POINTER(ctypes.c_uint8)),
    'probe_channel_get': ([I32, I32], U32), 'probe_channel_set': ([I32, I32, U32], None),
    'probe_channel_resource_name': ([I32], ctypes.c_char_p),
    'probe_ss_new': ([], P), 'probe_ss_get': ([P, I32], U32), 'probe_ss_set': ([P, I32, U32], None),
    'probe_ss_set_tunes': ([P, ctypes.POINTER(ctypes.c_char_p), I32], None),
    'probe_ss_set_bites': ([P, I32, ctypes.POINTER(ctypes.c_char_p), ctypes.POINTER(U32), ctypes.POINTER(F)], None),
    'probe_ss_update': ([P], None), 'probe_ss_play_music': ([P, I32, I32], I32),
    'probe_ss_play_sample': ([P, U32, I32, I32, I32], I32), 'probe_snd_eye': ([I32, F, F], None),
    'probe_snd_object': ([F, F], I32), 'probe_snd_global': ([U32], U32), 'probe_snd_set_global': ([U32, U32], None),
    'probe_rd_new': ([U32, U32, I32, U32, U32], P), 'probe_ss_queue': ([P, P], I32),
    'probe_ss_check': ([P, U32, U32, U32], I32), 'probe_ss_remove_queued': ([P, I32], None),
    'probe_ss_move': ([P], None), 'probe_ss_remove_current': ([P], None),
    'probe_ss_queue_list': ([P, ctypes.POINTER(P)], None), 'probe_snd_sound_path': ([ctypes.c_char_p], None),
    'probe_snd_combat_checks': ([], I32), 'probe_channel_end': ([I32], None), 'probe_rd_fragment': ([P, I32, ctypes.c_char_p, U32, ctypes.c_char_p, U32], None),
}
CALLS = 2_000_000_000


def s32(v):
    v &= 0xffffffff
    return v - (1 << 32) if v & 0x80000000 else v


def f32(u):
    return struct.unpack('<f', struct.pack('<I', u & 0xffffffff))[0]


def bits(f):
    return struct.unpack('<I', struct.pack('<f', f))[0]


def wav(rate, channels, bits_per_sample, frames, seed=1, extra=b'', before=b''):
    """A RIFF WAVE image of `frames` frames of a pattern from `seed`; `before` chunks ahead of fmt, `extra` after
    the data chunk."""
    align = channels * bits_per_sample // 8
    body = bytes(((i * 37 + seed * 11) ^ (i >> 3)) & 0xff for i in range(frames * align))
    fmt = struct.pack('<HHIIHH', 1, channels, rate, rate * align, align, bits_per_sample)
    chunks = before + b'fmt ' + struct.pack('<I', len(fmt)) + fmt + b'data' + struct.pack('<I', len(body)) + body
    if len(body) & 1:
        chunks += b'\0'
    chunks += extra
    return b'RIFF' + struct.pack('<I', 4 + len(chunks)) + b'WAVE' + chunks


class FakeBuffer:
    def __init__(self, ident, flags, data, size, block_align, rate, primary):
        self.id, self.flags, self.data, self.size = ident, flags, data, size
        self.align, self.rate, self.primary = block_align or 1, rate, primary
        self.playing = self.looping = False
        self.position = 0  # frames
        self.frequency = 0
        self.volume = self.pan = 0
        self.addr = 0


class DirectSound:
    """DirectSoundCreate, the device and its buffers, answering as the stand-in."""

    def __init__(self, o):
        self.o = o
        self.trace = []
        self.buffers = {}   # the COM object's address: FakeBuffer
        self.next_id = 1
        self.next_bytes = BUFFERS
        self.free = {}      # a released buffer's bytes, by size, for the next of that size
        o.uc.mem_map(BUFFERS, BUFFERS_SIZE)
        self.buffer_vtable = o.alloc(0x54)
        for off, pops in BUFFER_METHODS.items():
            o.u32(self.buffer_vtable + off, self._method(getattr(self, f'm{off:02x}'), pops))
        self.device_vtable = o.alloc(0x2c)
        o.u32(self.device_vtable + 0x08, self._method(lambda o_: 0, 4))
        o.u32(self.device_vtable + 0x0c, self._method(self.create_buffer, 16))
        o.u32(self.device_vtable + 0x18, self._method(lambda o_: DS_OK, 12))
        self.device = o.alloc(4)
        o.u32(self.device, self.device_vtable)
        o.stub_import(IMP_DS_CREATE, self.create, 12)

    def _method(self, fn, pops):
        addr = self.o.code(b'\xc3')
        self.o.stub_function(addr, fn, pops)
        return addr

    def reset(self):
        self.trace.clear()
        self.buffers.clear()
        self.free.clear()
        self.next_bytes = BUFFERS
        self.o.write(BUFFERS, bytes(0x400000))

    def create(self, o):
        o.u32(o.arg(1), self.device)
        return DS_OK

    def create_buffer(self, o):
        desc, out = o.arg(1), o.arg(2)
        flags, size, fmt = o.r32(desc + 4), o.r32(desc + 8), o.r32(desc + 16)
        ident = self.next_id
        self.next_id += 1
        if flags & PRIMARY:
            b = FakeBuffer(ident, flags, 0, 0, 0, 0, True)
        else:
            if not fmt or size == 0:
                o.u32(out, 0)
                return DSERR_INVALIDPARAM
            rate = o.r32(fmt + 4)
            align = struct.unpack('<H', o.read(fmt + 12, 2))[0]
            if self.free.get(size):
                data = self.free[size].pop()
            else:
                data = self.next_bytes
                self.next_bytes += (size + 0xf) & ~0xf
                assert self.next_bytes <= BUFFERS + BUFFERS_SIZE, 'fake DirectSound out of buffer memory'
            o.write(data, bytes(size))
            b = FakeBuffer(ident, flags, data, size, align, rate, False)
        b.addr = o.alloc(4)
        o.u32(b.addr, self.buffer_vtable)
        self.buffers[b.addr] = b
        o.u32(out, b.addr)
        return DS_OK

    def _b(self, o):
        return self.buffers[o.arg(0)]

    def note(self, method, b, x=0, y=0, z=0):
        self.trace.append((method, b.id, x & 0xffffffff, y & 0xffffffff, z & 0xffffffff))

    def m08(self, o):  # Release
        b = self._b(o)
        self.note(RELEASE, b)
        del self.buffers[o.arg(0)]
        if not b.primary:
            self.free.setdefault(b.size, []).append(b.data)
        return 0

    def m10(self, o):  # GetCurrentPosition
        b = self._b(o)
        at = b.position * b.align
        for p in (o.arg(1), o.arg(2)):
            if p:
                o.u32(p, at)
        self.note(GET_POSITION, b, at)
        return DS_OK

    def m20(self, o):  # GetFrequency
        b = self._b(o)
        f = b.frequency or b.rate
        o.u32(o.arg(1), f)
        self.note(GET_FREQUENCY, b, f)
        return DS_OK

    def m24(self, o):  # GetStatus
        b = self._b(o)
        s = (1 if b.playing else 0) | (4 if b.playing and b.looping else 0)
        o.u32(o.arg(1), s)
        self.note(GET_STATUS, b, s)
        return DS_OK

    def m2c(self, o):  # Lock
        b = self._b(o)
        offset, size = o.arg(1), o.arg(2)
        p1, n1, p2, n2 = o.arg(3), o.arg(4), o.arg(5), o.arg(6)
        self.note(LOCK, b, offset, size)
        if b.primary or size == 0 or size > b.size or offset >= b.size:
            return DSERR_INVALIDPARAM
        first = min(size, b.size - offset)
        o.u32(p1, b.data + offset)
        o.u32(n1, first)
        if p2:
            o.u32(p2, b.data if size > first else 0)
        if n2:
            o.u32(n2, size - first)
        return DS_OK

    def m30(self, o):  # Play
        b = self._b(o)
        flags = o.arg(3)
        self.note(PLAY, b, flags)
        b.playing, b.looping = True, bool(flags & 1)
        return DS_OK

    def m34(self, o):  # SetCurrentPosition
        b = self._b(o)
        pos = o.arg(1)
        self.note(SET_POSITION, b, pos)
        if b.primary or pos >= b.size:
            return DSERR_INVALIDPARAM
        b.position = pos // b.align
        return DS_OK

    def m38(self, o):  # SetFormat
        return DS_OK if self._b(o).primary else DSERR_INVALIDPARAM

    def m3c(self, o):  # SetVolume
        b = self._b(o)
        v = s32(o.arg(1))
        self.note(SET_VOLUME, b, v)
        if not b.flags & CTRL_VOLUME or v < -10000 or v > 0:
            return DSERR_INVALIDPARAM
        b.volume = v
        return DS_OK

    def m40(self, o):  # SetPan
        b = self._b(o)
        v = s32(o.arg(1))
        self.note(SET_PAN, b, v)
        if not b.flags & CTRL_PAN or v < -10000 or v > 10000:
            return DSERR_INVALIDPARAM
        b.pan = v
        return DS_OK

    def m44(self, o):  # SetFrequency
        b = self._b(o)
        v = o.arg(1)
        self.note(SET_FREQUENCY, b, v)
        if not b.flags & CTRL_FREQUENCY or (v != 0 and (v < 100 or v > 100000)):
            return DSERR_INVALIDPARAM
        b.frequency = v
        return DS_OK

    def m48(self, o):  # Stop
        b = self._b(o)
        self.note(STOP, b)
        b.playing = False
        return DS_OK

    def m4c(self, o):  # Unlock
        b = self._b(o)
        self.note(UNLOCK, b, o.arg(2), o.arg(4))
        return DS_OK


def normalized(trace):
    """A trace with each buffer named by the order it first appears (the two sides number theirs apart)."""
    names = {}
    out = []
    for m, ident, x, y, z in trace:
        names.setdefault(ident, len(names))
        out.append((m, names[ident], x, y, z))
    return out


class Both:
    def __init__(self, o=None, probe=None):
        """The sound's set-up on an emulator and probe of their own; or on another harness's `o` and `probe`
        (test_startup_window.py: its heaps and files stay, as do its Fatal and assert stand-ins)."""
        own = o is None
        self.probe = probe or load_probe()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.o = o = o or Original()
        self.files = install(o) if own else None
        self.clock = 0
        self.ds = DirectSound(o)
        o.stub_import(IMP_TIME, lambda o_: self.clock, 0)
        o.stub_import(IMP_ENTER_CS, lambda o_: 0, 4)
        o.stub_import(IMP_LEAVE_CS, lambda o_: 0, 4)
        o.stub_function(WINDOW, lambda o_: 0)

        def exchange(o_):
            old = o_.r32(o_.arg(0))
            o_.u32(o_.arg(0), o_.arg(1))
            return old
        o.stub_import(IMP_EXCHANGE, exchange, 8)
        o.stub_import(IMP_SMACK_SOUND, lambda o_: 1, 4)  # the movies' sound: the port's is MC1-42's

        def fatal(o_):
            raise SystemExit(f'the original called Fatal: {self.cstr_at(o_.arg(1))!r}')

        def assert_(o_):
            if not o_.arg(0):
                raise SystemExit(f'the original asserted: {self.cstr_at(o_.arg(2))!r}')
        if own:
            o.stub_function(FATAL, fatal)
            o.stub_function(ASSERT, assert_)
        self.combat_checks = 0

        def combat(o_):
            self.combat_checks += 1
        o.stub_function(CHECK_ANYONE_IN_COMBAT, combat)
        for addr, v in ((UNIT_X, (1.0, 0.0, 0.0)), (UNIT_Y, (0.0, 1.0, 0.0)), (UNIT_Z, (0.0, 0.0, 1.0))):
            o.write(addr, struct.pack('<3f', *v))
        # The eye (0x7f0918): a Camera whose position is at +0xbc, +0xc0. Objects: each its own vtable whose +0x6c
        # fills the caller's vector with the object's position.
        self.eye_obj = o.alloc(0x100)
        self.objects = []
        self.sound_path(b'')

    def cstr_at(self, addr):
        out = b''
        while addr and len(out) < 300:
            c = self.o.read(addr, 1)
            if c == b'\0':
                break
            out += c
            addr += 1
        return out.decode('latin-1')

    def cstr(self, text):
        b = (text if isinstance(text, bytes) else text.encode('latin-1')) + b'\0'
        a = self.o.alloc(len(b))
        self.o.write(a, b)
        return a

    def sound_path(self, path):
        """soundPath on both: the folder the tunes are read from ('' the current one), under 80 bytes."""
        assert len(path) < 80, 'soundPath is 80 bytes'
        self.o.write(SOUND_PATH, path + b'\0')
        self.probe.probe_snd_sound_path(path)

    def call(self, addr, ecx=0, args=()):
        return self.o.call(addr, ecx=ecx, stack_args=args, count=CALLS)

    def reset(self):
        """A fresh renderer on both: nothing installed, no resources, the traces empty."""
        self.probe.probe_snd_reset()
        o = self.o
        o.write(SR_DATA, bytes(0x90))
        o.write(SR_RESOURCES, bytes(8))
        o.u32(SR_UNINSTALLED, 0)
        o.u32(READ_ENTRIES, 0)
        o.u32(EYE, 0)
        o.u32(LOG_PTR, 0)
        o.u32(TACTICAL_MAP, 0)
        self.ds.reset()
        self.objects = []
        self.combat_checks = 0
        self.time(0)

    def time(self, ms):
        self.clock = ms & 0xffffffff
        self.probe.probe_snd_time(self.clock)

    # The eye and objects.
    def eye(self, there, x=0.0, y=0.0):
        self.probe.probe_snd_eye(int(there), x, y)
        if there:
            self.o.write(self.eye_obj + 0xbc, struct.pack('<2f', x, y))
            self.o.u32(EYE, self.eye_obj)
        else:
            self.o.u32(EYE, 0)

    def add_object(self, x, y):
        """An object at (x, y): (the port's handle, the original's object)."""
        port = self.probe.probe_snd_object(x, y)
        o = self.o
        if not hasattr(self, 'object_vtable'):
            # One vtable for them all: +0x6c (thiscall, the caller's vector) fills it with the object's position.
            self.object_vtable = o.alloc(0x70)
            self.positions = {}

            def position(o_):
                out = o_.arg(0)
                o_.write(out, self.positions[o_.ecx])
                return out
            o.u32(self.object_vtable + 0x6c, self._fn(position, 4))
        obj = o.alloc(8)
        o.u32(obj, self.object_vtable)
        self.positions[obj] = struct.pack('<3f', x, y, 0.0)
        self.objects.append((port, obj))
        return port, obj

    def _fn(self, fn, pops):
        addr = self.o.code(b'\xc3')
        self.o.stub_function(addr, fn, pops)
        return addr

    # The renderer.
    def install(self, channels):
        self.probe.probe_snd_install(channels)
        self.call(SR_INSTALL, args=(channels,))

    def channel_ptr(self, ch):
        return self.o.r32(SR_DATA + 4 + 4 * ch)

    def channel_fields(self, ch):
        """(port, original): each of CHANNEL_FIELDS."""
        c = self.channel_ptr(ch)
        o = self.o
        orig = []
        for off in CHANNEL_FIELDS:
            if off in (0x10, 0x14):
                orig.append(int(o.r32(c + off) != 0))
            elif off == 0x18:
                orig.append(o.read(c + off, 1)[0])
            else:
                orig.append(o.r32(c + off))
        port = [self.probe.probe_channel_get(ch, off) for off in CHANNEL_FIELDS]
        return port, orig

    def rings(self, ch):
        """(port, original): the channel's buffer's bytes (b'' without one)."""
        n = U32()
        p = self.probe.probe_channel_ring(ch, ctypes.byref(n))
        port = ctypes.string_at(p, n.value) if p else b''
        c = self.channel_ptr(ch)
        buf = self.o.r32(c + 0x14)
        orig = b''
        if buf:
            fb = self.ds.buffers[buf]
            orig = self.o.read(fb.data, fb.size)
        return port, orig

    def set_play_cursor(self, ch, at):
        self.probe.probe_channel_set_position(ch, at)
        buf = self.o.r32(self.channel_ptr(ch) + 0x14)
        if buf:
            fb = self.ds.buffers[buf]
            fb.position = at // fb.align if at < fb.size else fb.position

    def end_sound(self, ch):
        """The channel's sound over on both, as when it plays to its end."""
        self.probe.probe_channel_end(ch)
        buf = self.o.r32(self.channel_ptr(ch) + 0x14)
        if buf:
            self.ds.buffers[buf].playing = False

    def traces(self):
        """(port, original): the buffer calls since the last ask, each side's buffers named in order."""
        room = 4096
        out = (U32 * (5 * room))()
        n = self.probe.probe_snd_trace(out, room)
        assert n <= room, 'trace overflow'
        port = [tuple(out[5 * i:5 * i + 5]) for i in range(n)]
        orig = list(self.ds.trace)
        self.ds.trace.clear()
        return normalized(port), normalized(orig)

    # The globals both read.
    def set_global(self, addr, v):
        self.probe.probe_snd_set_global(addr, v & 0xffffffff)
        if addr == 0x00809404:
            self.o.u32(addr, 0x1000 if v else 0)
        else:
            self.o.u32(addr, v)

    def globals(self, addrs):
        port = [self.probe.probe_snd_global(a) for a in addrs]
        orig = []
        for a in addrs:
            v = self.o.r32(a)
            orig.append(int(v != 0) if a == 0x00809404 else v)
        return port, orig


# SoundSystem's fields (by offset) the tests compare: each 32-bit one, the three volume bytes, and whether each
# channel has a sound (+0x24..+0x68).
SS_WORDS = ((0x10, 0x1ec, 0x1f8, 0x210, 0x214, 0x230, 0x254, 0x258, 0x25c, 0x260, 0x268, 0x28c, 0x290, 0x294)
            + tuple(range(0x29c, 0x2bc, 4)) + tuple(range(0x6c, 0x1ec, 4)))
SS_BYTES = (0x298, 0x299, 0x29a)
SS_HANDLES = tuple(range(0x24, 0x6c, 4))
SOUND_SYSTEM = 0x00809454
GLOBALS = (0x7a5460, 0x7a2f10, 0x80945c, 0x809460, 0x809464, 0x809468, 0x80946c, 0x809470, 0x809410, 0x808798,
           0x807fe8, 0x794730, 0x7a7074, 0x80a74c, 0x809404)


class System:
    """A SoundSystem on both (the renderer installed by its init): .port, .orig."""

    def __init__(self, b):
        self.b = b
        self.port = b.probe.probe_ss_new()
        self.orig = b.o.alloc(0x2c0)
        b.o.u32(SOUND_SYSTEM, self.orig)
        b.call(SS_INIT, ecx=self.orig)
        self.keep = []

    def set(self, off, v):
        """A field on both: a float as a float, else an integer (a byte at +0x298..+0x29a)."""
        u = bits(v) if isinstance(v, float) else v & 0xffffffff
        self.b.probe.probe_ss_set(self.port, off, u)
        if off in SS_BYTES:
            self.b.o.write(self.orig + off, bytes([u & 0xff]))
        else:
            self.b.o.u32(self.orig + off, u)

    def fields(self):
        """(port, original): every compared field, as (offset, value)."""
        p, o, s = self.b.probe, self.b.o, self.orig
        port = [(off, p.probe_ss_get(self.port, off)) for off in SS_WORDS + SS_BYTES + SS_HANDLES]
        orig = [(off, o.r32(s + off)) for off in SS_WORDS]
        orig += [(off, o.read(s + off, 1)[0]) for off in SS_BYTES]
        orig += [(off, int(o.r32(s + off) != 0)) for off in SS_HANDLES]
        return port, orig

    def tunes(self, names):
        """The tune list (DMSn) on both."""
        arr = (ctypes.c_char_p * len(names))(*[n.encode() for n in names])
        self.b.probe.probe_ss_set_tunes(self.port, arr, len(names))
        o = self.b.o
        table = o.alloc(4 * len(names))
        for i, n in enumerate(names):
            s = o.alloc(0x1e)
            o.write(s, n.encode()[:0x1d] + b'\0')
            o.u32(table + 4 * i, s)
        o.u32(self.orig + 0x228, table)
        o.u32(self.orig + 0x230, len(names))

    def bites(self, images, volumes):
        """The sound bites, each a WAV image already read, on both."""
        n = len(images)
        bufs = [ctypes.create_string_buffer(im, len(im)) for im in images]
        self.keep += bufs
        ptrs = (ctypes.c_char_p * n)(*[ctypes.cast(x, ctypes.c_char_p) for x in bufs])
        sizes = (U32 * n)(*[len(im) for im in images])
        vols = (F * n)(*volumes)
        self.b.probe.probe_ss_set_bites(self.port, n, ptrs, sizes, vols)
        o = self.b.o
        table = o.alloc(0x18 * n)
        for i, im in enumerate(images):
            data = o.alloc(len(im))
            o.write(data, im)
            o.write(table + 0x18 * i, struct.pack('<IIIIIf', 0, 0, i, len(im), data, volumes[i]))
        o.u32(self.orig + 0x1f0, table)
        o.u32(self.orig + 0x1ec, n)

    def update(self):
        self.b.probe.probe_ss_update(self.port)
        self.b.call(SS_UPDATE, ecx=self.orig)

    def play_music(self, tune, loop):
        """(port, original): what playDigitalMusic returned."""
        pr = s32(self.b.probe.probe_ss_play_music(self.port, tune, int(loop)))
        orr = s32(self.b.call(SS_PLAY_MUSIC, ecx=self.orig, args=(tune & 0xffffffff, int(loop))))
        return pr, orr

    def play_sample(self, bite, obj, ambient, farther):
        """(port, original): what playDigitalSample returned; obj an add_object pair or None."""
        pr = s32(self.b.probe.probe_ss_play_sample(self.port, bite, obj[0] if obj else 0, ambient, farther))
        orr = s32(self.b.call(SS_PLAY_SAMPLE, ecx=self.orig, args=(bite, 1, obj[1] if obj else 0, ambient, farther)))
        return pr, orr


def service_streams(b):
    """MouseTimer's refill on both (updisp.cpp; the original's loop at 0x0061ef8a, copied)."""
    b.probe.probe_streams_service()
    o = b.o
    for c in range(o.r32(SR_DATA)):
        cp = b.channel_ptr(c)
        res = o.r32(cp + 0x10) if cp else 0
        if res and o.r32(res) == 2 and o.r32(cp + 0x24):
            b.call(CH_SERVICE, ecx=cp)
