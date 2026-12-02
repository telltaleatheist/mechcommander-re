"""RAD's Smacker library from the game's disc (SMACKW32.DLL, 1997) running in the emulator, as the reference the
port's own decoder (src/Smacker/) is checked against: the movie read, each frame decoded, the palette, the color
remap, the sound. docs/movies.md, "Tests".

    from smackw32 import Smack
    s = Smack()                       # a fresh emulator with the DLL loaded
    h = s.open('game/disc/DATA/MOVIES/OPVID1.SMK', 0xfe000)

The DLL is relocated to DLL_BASE (its own base is the harness's heap). Its Windows imports are stand-ins: the file
calls (winfiles.py's, Windows' answers), timeGetTime (a clock the test sets), and the rest answer as a machine with
no window, no screen and no sound card would. Its C runtime's malloc and free are a heap of our own (HEAP2), so a
movie's blocks are freed and reused as on Windows.
"""
import hashlib
import struct
from pathlib import Path

from original import ROOT, Original
from winfiles import Files

SHA256 = '7997c6ba5e75cb38313862bae2644fb81d440f4637db7ee7a4b768378329620f'  # the disc's (docs/game-files)
DLL_BASE = 0x20000000
HEAP2, HEAP2_SIZE = 0x40000000, 0x8000000  # the DLL's own heap, 128 MB
OWN_BASE = 0x10000000
DLL = (ROOT / 'game' / 'install' / 'SMACKW32.DLL', ROOT / 'game' / 'disc' / 'SMACKW32.DLL')

# Its C runtime's malloc and free (cdecl), by their address at the DLL's own base.
CRT_MALLOC, CRT_FREE = 0x1000aaf0, 0x1000ab70

# The exports used, at its own base, with what each pops (stdcall).
EXPORTS = {
    'SmackOpen': (0x100039f0, 12), 'SmackClose': (0x10005150, 4), 'SmackDoFrame': (0x100052a0, 4),
    'SmackNextFrame': (0x10005a80, 4), 'SmackToBuffer': (0x10006140, 28), 'SmackToBufferRect': (0x10006800, 8),
    'SmackWait': (0x10006c20, 4), 'SmackColorRemap': (0x10006460, 16), 'SmackDDSurfaceType': (0x10003510, 4),
    'SmackSoundUseDirectSound': (0x100088e0, 4), 'SmackGoto': (0x100067b0, 8), 'SmackSummary': (0x10005840, 8),
    'SmackFrameRate': (0x10004f00, 4), 'SmackColorTrans': (0x10006420, 8), 'SmackSoundOnOff': (0x10004f30, 8),
    'SmackVolumePan': (0x10006b80, 16), 'SmackSoundInTrack': (0x10006b20, 8), 'SmackSimulate': (0x10004ef0, 4),
    'SmackGetTrackData': (0x100066b0, 12),
}


def dll_path():
    for p in DLL:
        if p.is_file():
            return p
    raise SystemExit('smackw32.py: no SMACKW32.DLL in game/install or game/disc (docs/game-files.md)')


class Heap:
    """First fit over a free list, blocks rounded to 16 bytes with no header kept in the emulator's memory."""

    def __init__(self, o):
        self.o = o
        o.uc.mem_map(HEAP2, HEAP2_SIZE)
        self.free_blocks = [(HEAP2, HEAP2_SIZE)]
        self.sizes = {}

    def malloc(self, size):
        size = (max(size, 1) + 0xf) & ~0xf
        for i, (a, n) in enumerate(self.free_blocks):
            if n >= size:
                if n == size:
                    del self.free_blocks[i]
                else:
                    self.free_blocks[i] = (a + size, n - size)
                self.sizes[a] = size
                return a
        return 0

    def free(self, addr):
        size = self.sizes.pop(addr, None)
        if size is None:
            return
        self.free_blocks.append((addr, size))
        self.free_blocks.sort()
        merged = []
        for a, n in self.free_blocks:
            if merged and merged[-1][0] + merged[-1][1] == a:
                merged[-1] = (merged[-1][0], merged[-1][1] + n)
            else:
                merged.append((a, n))
        self.free_blocks = merged


class WaveOut:
    """A wave device that plays at its format's rate by the test's clock: each buffer written is done once the clock
    has passed its end. `written` is every buffer's bytes in order (the first, 4 bytes, the library's check that the
    device plays)."""

    def __init__(self, smack):
        self.s = smack
        self.written = []
        self.queue = []
        self.end = 0
        self.rate = 0

    def open(self, o):
        _, channels, rate, per_sec, align, bits = struct.unpack('<HHIIHH', o.read(o.arg(2), 16))
        self.rate = per_sec
        o.u32(o.arg(0), 0x5a5a)
        return 0

    def write(self, o):
        hdr = o.arg(1)
        data, n = struct.unpack('<II', o.read(hdr, 8))
        self.written.append(o.read(data, n))
        self.end += n
        self.queue.append((hdr, self.end))
        self.pump()
        return 0

    def pump(self):
        played = self.s.clock * self.rate // 1000
        while self.queue and self.queue[0][1] <= played + 4:
            hdr, _ = self.queue.pop(0)
            self.s.o.u32(hdr + 0x10, self.s.o.r32(hdr + 0x10) | 1)  # WHDR_DONE

    def reset(self, o):
        # waveOutReset: playing stops and every buffer queued comes back done.
        for hdr, _ in self.queue:
            o.u32(hdr + 0x10, o.r32(hdr + 0x10) | 1)
        self.queue = []
        return 0

    def stream(self):
        return b''.join(self.written[1:])


class Smack:
    def __init__(self, o=None):
        self.o = o or Original()
        self.files = Files(self.o)
        self.heap = Heap(self.o)
        self.wave = WaveOut(self)
        self.clock = 0
        self.unknown = []
        self._load()

    def tick(self, ms):
        """The clock moved on; the wave device plays what that covers."""
        self.clock += ms
        self.wave.pump()

    # The image.
    def _load(self):
        o = self.o
        d = dll_path().read_bytes()
        if hashlib.sha256(d).hexdigest() != SHA256:
            raise SystemExit(f'{dll_path()} is not the disc\'s SMACKW32.DLL')
        pe = struct.unpack_from('<I', d, 0x3c)[0]
        count, = struct.unpack_from('<H', d, pe + 6)
        optsize, = struct.unpack_from('<H', d, pe + 20)
        size, = struct.unpack_from('<I', d, pe + 24 + 56)
        o.uc.mem_map(DLL_BASE, (size + 0xfff) & ~0xfff)
        img = bytearray(size)
        img[:0x400] = d[:0x400]
        self.sections = []
        for i in range(count):
            s = pe + 24 + optsize + i * 40
            vsize, va, rsize, raw = struct.unpack_from('<IIII', d, s + 8)
            img[va:va + rsize] = d[raw:raw + rsize]
        dirs = pe + 24 + 96
        # Relocations: every HIGHLOW moved by the difference.
        delta = DLL_BASE - OWN_BASE
        rva, rsize = struct.unpack_from('<II', d, dirs + 5 * 8)
        at = rva
        while at < rva + rsize:
            page, block = struct.unpack_from('<II', img, at)
            if block == 0:
                break
            for k in range((block - 8) // 2):
                e, = struct.unpack_from('<H', img, at + 8 + 2 * k)
                if e >> 12 == 3:
                    p = page + (e & 0xfff)
                    v, = struct.unpack_from('<I', img, p)
                    struct.pack_into('<I', img, p, (v + delta) & 0xffffffff)
            at += block
        o.write(DLL_BASE, img)
        # Imports: every one a stand-in, by name.
        rva, _ = struct.unpack_from('<II', d, dirs + 8)
        at = rva
        while True:
            ilt, _, _, name, iat = struct.unpack_from('<IIIII', img, at)
            if name == 0:
                break
            k = 0
            while True:
                e, = struct.unpack_from('<I', img, (ilt or iat) + 4 * k)
                if e == 0:
                    break
                fn = img[e + 2:img.index(b'\0', e + 2)].decode()
                self._import(DLL_BASE + iat + 4 * k, fn)
                k += 1
            at += 20
        o.stub_function(self.addr(CRT_MALLOC), lambda o: self.heap.malloc(o.arg(0)))
        o.stub_function(self.addr(CRT_FREE), lambda o: self.heap.free(o.arg(0)))

    @staticmethod
    def addr(own):
        return own - OWN_BASE + DLL_BASE

    def _import(self, slot, name):
        f = self.files
        known = {
            'CreateFileA': (f.create, 28), 'ReadFile': (f.read, 20), 'SetFilePointer': (f.seek, 16),
            'CloseHandle': (f.close, 4), 'timeGetTime': (lambda o: self.clock, 0),
            'GetProfileIntA': (lambda o: o.arg(2), 12),
            'OutputDebugStringA': (lambda o: 0, 4),
            'waveOutOpen': (self.wave.open, 24), 'waveOutWrite': (self.wave.write, 12),
            'waveOutPrepareHeader': (lambda o: 0, 12), 'waveOutUnprepareHeader': (lambda o: 0, 12),
            'waveOutReset': (self.wave.reset, 4), 'waveOutClose': (lambda o: 0, 4),
            'waveOutGetID': (self._wave_id, 8), 'waveOutSetVolume': (lambda o: 0, 8),
        }
        if name in known:
            fn, pops = known[name]
            self.o.stub_import(slot, fn, pops)
            return

        def unknown(o, name=name):
            self.unknown.append(name)
            raise RuntimeError(f'SMACKW32.DLL called {name}, which has no stand-in')
        self.o.stub_import(slot, unknown, 0)

    @staticmethod
    def _wave_id(o):
        o.u32(o.arg(1), 0)
        return 0

    # The calls.
    def call(self, name, *args):
        own, pops = EXPORTS[name]
        assert pops == 4 * len(args), name
        return self.o.call(self.addr(own), stack_args=args, count=2_000_000_000)

    def open(self, path, flags=0xfe000, extra=0xffffffff):
        name = self.o.alloc(len(str(path)) + 1)
        self.o.write(name, str(path).encode() + b'\0')
        return self.call('SmackOpen', name, flags, extra)
