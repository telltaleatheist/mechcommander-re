"""The port's Smacker decoder (src/Smacker/) against RAD's own library from the disc (SMACKW32.DLL) running in the
emulator: docs/movies.md, "Tests".

    .venv/bin/python tests/differential/test_smacker.py       # one movie of each kind
    .venv/bin/python tests/differential/test_smacker_all.py   # all 102 on the disc

Each movie twice:
- The pictures: opened without sound; drawn into a buffer wider and taller than the movie, at an offset, filled with
  a pattern first (unchanged blocks and an interlaced movie's odd rows keep it). Before each frame its colors,
  NewPalette and FrameNum; after SmackDoFrame the whole buffer. Some cases remap the colors to a palette of the
  test's (count and layout varied), at the start and at each new palette, as aSmackerWindow does; one runs past the
  last frame round to the first. SmackWait's answers as the clock moves on in uneven steps.
- The sound (movies that have it): opened with every track, a frame each frame's time by the clock, played through
  a wave device that plays at its rate by the same clock.
  What the library sent the device must be what the port decoded, frame after frame (the library writes ahead
  of where it is, so it is compared as far as it got, which must be all but its last half second).
"""
import ctypes
import os
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import ROOT, finish, load_probe  # noqa: E402
from smackw32 import Smack  # noqa: E402

MOVIES = ROOT / 'game' / 'disc' / 'DATA' / 'MOVIES'
QUICK = ('PILOT00A.SMK', 'OPVID1.SMK', 'MCXVID4.SMK', 'CLOSING.SMK', 'LOGOS1.SMK', 'MCXVID1.SMK')


class Fail(Exception):
    pass


def port_api():
    p = load_probe()
    vp, u32 = ctypes.c_void_p, ctypes.c_uint32
    p.probe_smk_open.restype = vp
    p.probe_smk_open.argtypes = [ctypes.c_char_p, u32]
    for f in ('probe_smk_close', 'probe_smk_do_frame', 'probe_smk_next_frame', 'probe_smk_wait'):
        getattr(p, f).argtypes = [vp]
    p.probe_smk_wait.restype = u32
    p.probe_smk_to_buffer.argtypes = [vp, u32, u32, u32, u32, vp]
    p.probe_smk_remap.argtypes = [vp, ctypes.c_char_p, u32, u32]
    p.probe_smk_track.restype = vp
    p.probe_smk_track.argtypes = [vp, ctypes.c_int, ctypes.POINTER(u32)]
    p.probe_smk_time.argtypes = [u32]
    return p


def header(read, h):
    # Version .. SmackerType, LargestInTrack, the table sizes, TrackType: the header as the library keeps it.
    return struct.unpack('<6I7I5I7I', read(h, 0x64))


def pictures(name, p, rng, failures):
    s = Smack()
    o = s.o
    path = str(MOVIES / name)
    h = s.open(path, 0)
    ph = p.probe_smk_open(path.encode(), 0)
    if not h or not ph:
        failures.append(f'{name}: open: library {h:#x} port {ph or 0:#x}')
        raise Fail
    a, b = header(o.read, h), header(ctypes.string_at, ph)
    if a != b:
        failures.append(f'{name}: header: library {a} port {b}')
        raise Fail
    w, hh, frames = a[1], a[2], a[3]
    left, top = rng.randrange(9), rng.randrange(5)
    pitch, rows = w + left + rng.randrange(1, 17), hh + top + rng.randrange(1, 5)
    fill = bytes(rng.randrange(256) for _ in range(pitch * rows))
    buf = o.alloc(len(fill))
    o.write(buf, fill)
    pbuf = ctypes.create_string_buffer(fill, len(fill))
    height = rng.choice((hh, rows, 0))  # not used with flags 0 (the game passes the movie's)
    s.call('SmackToBuffer', h, left, top, pitch, height, buf, 0)
    p.probe_smk_to_buffer(ph, left, top, pitch, height, pbuf)
    remap = rng.random() < 0.6

    def remap_now():
        count = rng.choice((256, 256, 256, 200, 17, 1))
        layout = rng.choice((0, 0, 0, 4, 12, 2, 1))
        size = {0: 3, 2: 3, 4: 4, 12: 4, 1: 6}[layout]
        pal = bytes(rng.choice((0, 63, 255)) if rng.random() < 0.2 else rng.randrange(256)
                    for _ in range(count * size))
        at = o.alloc(len(pal))
        o.write(at, pal)
        s.call('SmackColorRemap', h, at, count, layout)
        p.probe_smk_remap(ph, pal, count, layout)

    if remap:
        remap_now()
    # The clock: the library's and the port's the same, moved on unevenly.
    s.clock = 1000 + rng.randrange(100000)
    p.probe_smk_time(s.clock)
    total = frames + (rng.randrange(2, 6) if frames < 100 else 0)  # short ones run past the end
    for i in range(total):
        at = f'{name} frame {i}'
        lib = (o.read(h + 0x68, 4 + 768), o.r32(h + 0x374))
        port = (ctypes.string_at(ph + 0x68, 4 + 768), struct.unpack('<I', ctypes.string_at(ph + 0x374, 4))[0])
        if lib != port:
            failures.append(f'{at}: NewPalette, Palette, FrameNum: library {lib[0][:4].hex()} {lib[1]} '
                            f'port {port[0][:4].hex()} {port[1]}' + ('' if lib[0] == port[0] else ' (colors differ)'))
            raise Fail
        if remap and i and lib[0][0]:
            remap_now()
        for _ in range(rng.randrange(1, 4)):
            step = rng.choice((0, 1, 7, 30, 67, 67, 70, 140, 400))
            s.clock += step
            p.probe_smk_time(s.clock)
            lw, pw = s.call('SmackWait', h), p.probe_smk_wait(ph)
            if lw != pw:
                failures.append(f'{at}: SmackWait at {s.clock} ms: library {lw} port {pw}')
                raise Fail
        s.call('SmackDoFrame', h)
        p.probe_smk_do_frame(ph)
        x, y = o.read(buf, len(fill)), pbuf.raw
        if x != y:
            k = next(j for j in range(len(x)) if x[j] != y[j])
            n = sum(1 for j in range(len(x)) if x[j] != y[j])
            failures.append(f'{at}: {n} bytes differ, first at x {k % pitch} y {k // pitch}: library {x[k]} '
                            f'port {y[k]}')
            raise Fail
        s.call('SmackNextFrame', h)
        p.probe_smk_next_frame(ph)
    s.call('SmackClose', h)
    p.probe_smk_close(ph)
    return total


def sound(name, p, failures):
    s = Smack()
    path = str(MOVIES / name)
    h = s.open(path, 0xfe000)
    ph = p.probe_smk_open(path.encode(), 0xfe000)
    frames = s.o.r32(h + 0xc)
    rate = s.wave.rate
    port = bytearray()

    def take():
        n = ctypes.c_uint32()
        a = p.probe_smk_track(ph, 0, ctypes.byref(n))
        port.extend(ctypes.string_at(a, n.value) if n.value else b'')

    take()
    # The clock at each frame's time exactly (the header's rate), so the device plays as fast as the movie runs.
    rate_field = struct.unpack('<i', s.o.read(h + 0x10, 4))[0]
    period = rate_field * 100 if rate_field > 0 else -rate_field  # hundredths of a ms
    start = s.clock
    for i in range(frames):
        s.tick(start + (i + 1) * period // 100 - s.clock)
        s.call('SmackWait', h)
        s.call('SmackDoFrame', h)
        if i + 1 < frames:
            s.call('SmackNextFrame', h)
            p.probe_smk_next_frame(ph)
            take()
    lib = s.wave.stream()
    s.call('SmackClose', h)
    p.probe_smk_close(ph)
    k = next((j for j in range(min(len(lib), len(port))) if lib[j] != port[j]), None)
    if k is not None:
        failures.append(f'{name} sound: byte {k} of {len(port)} differs: library {lib[k]} port {port[k]}')
        raise Fail
    if len(lib) + rate // 2 < len(port):
        failures.append(f'{name} sound: the library sent {len(lib)} bytes of the port\'s {len(port)}')
        raise Fail
    return len(lib)


def main(every=False):
    names = sorted(x.name for x in MOVIES.glob('*.SMK')) if every or os.environ.get('MCG_SMK_ALL') else QUICK
    p = port_api()
    failures = []
    frames = sound_bytes = movies = 0
    try:
        for name in names:
            rng = random.Random(name)
            frames += pictures(name, p, rng, failures)
            d = (MOVIES / name).read_bytes()[:0x68]
            if struct.unpack_from('<I', d, 0x48)[0] & 0x40000000:
                sound_bytes += sound(name, p, failures)
            movies += 1
    except Fail:
        pass
    finish(not failures, f'{movies} of {len(names)} movies, {frames} frames, {sound_bytes} bytes of sound: ' +
           ('the port matched the library' if not failures else failures[0]))


if __name__ == '__main__':
    main()
