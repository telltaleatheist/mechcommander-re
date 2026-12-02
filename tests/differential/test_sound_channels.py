"""The sound renderer's channels (docs/sound.md, "Volume and pan" and "Streams"), against the original x86.

    .venv/bin/python tests/differential/test_sound_channels.py

Installs the renderer (18 channels, as SoundSystem does) on both, over the same fake DirectSound (sound.py). Then:
each channel's properties, volume, panning and frequency set to values in and out of range; sounds played from
memory (8-bit mono, 16-bit stereo), looping or not, their status read, stopped; and music streamed from files (short
ones that wrap, one with chunks round its data, one with an odd frame size, and a tune from the disc when game/ has
it) and refilled step by step as the play cursor and the clock move on, looping or not. After each step: the
DirectSound calls each side made, the channels' fields, the rings' bytes and what the calls returned.

A looping file can be a Fatal in both, "Recursed more than 3 times into Sound Read", when a refill needs more than
three reads of it: one shorter than half the ring (4 seconds) can (docs/sound.md, Streams). The short files here are
just longer than that.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import scratch  # noqa: E402
from original import ROOT, finish  # noqa: E402
from sound import (CH_SERVICE, GOS_CREATE, GOS_DESTROY, GOS_PLAY, GOS_SET_FREQUENCY, GOS_SET_LOOPING,  # noqa: E402
                   GOS_SET_PAN, GOS_SET_PROPERTIES, GOS_SET_VOLUME, GOS_STATUS, GOS_STOP, READ_ENTRIES, Both,
                   bits, s32, wav)

MEMORY, STREAM = 1, 2
VALUES = (0.0, 1.0, 0.5, 0.25, 0.75, 0.999, 0.001, -0.5, -1.0, 1.5, 2.0, 0.0078125, 0.6, 0.3333, 100.0, -100.0,
          22050.0, 44100.0, 0.95)


class Fail(Exception):
    pass


def main():
    rng = random.Random(41)
    b = Both()
    o, p = b.o, b.probe
    folder = scratch('test_sound_channels')
    failures = []
    steps = 0

    def check(what, port, orig):
        if port != orig:
            failures.append(f'{what}: port {port} original {orig}')
            raise Fail

    def compare(what, rings=()):
        nonlocal steps
        steps += 1
        pt, ot = b.traces()
        check(f'{what}: DirectSound calls', pt, ot)
        for ch in range(18):
            pf, of = b.channel_fields(ch)
            check(f'{what}: channel {ch} fields', pf, of)
        for ch in rings:
            pr, orr = b.rings(ch)
            if pr != orr:
                first = next(i for i in range(min(len(pr), len(orr))) if pr[i] != orr[i]) if len(pr) == len(orr) \
                    else -1
                failures.append(f'{what}: channel {ch} ring differs (sizes {len(pr)}, {len(orr)}; first at {first})')
                raise Fail
        check(f'{what}: read depth', p.probe_snd_global(0x80a74c), o.r32(READ_ENTRIES))

    def both_create(name_or_image, kind):
        """A resource on both: (port, original)."""
        if kind == MEMORY:
            port_img = ctypes.create_string_buffer(name_or_image, len(name_or_image))
            keep.append(port_img)
            pr = p.probe_gos_create(ctypes.cast(port_img, ctypes.c_char_p), MEMORY)
            img = o.alloc(len(name_or_image))
            o.write(img, name_or_image)
            out = o.alloc(4)
            b.call(GOS_CREATE, args=(out, img, MEMORY, 0))
        else:
            pr = p.probe_gos_create(name_or_image.encode(), STREAM)
            out = o.alloc(4)
            b.call(GOS_CREATE, args=(out, b.cstr(name_or_image), STREAM, 0))
        return pr, o.r32(out)

    keep = []
    try:
        # Install.
        b.reset()
        b.install(18)
        compare('install')

        # The controls, in and out of range, each property set.
        for ch in range(18):
            for props in (0, 2, 8, 10, 14, 4):
                p.probe_gos_set_properties(ch, props)
                b.call(GOS_SET_PROPERTIES, args=(ch, props))
                for _ in range(3):
                    v = rng.choice(VALUES + (rng.uniform(-0.2, 1.2),))
                    fn = rng.randrange(3)
                    if fn == 0:
                        p.probe_gos_set_volume(ch, v)
                        b.call(GOS_SET_VOLUME, args=(ch, bits(v)))
                    elif fn == 1:
                        p.probe_gos_set_pan(ch, v)
                        b.call(GOS_SET_PAN, args=(ch, bits(v)))
                    else:
                        p.probe_gos_set_frequency(ch, v)
                        b.call(GOS_SET_FREQUENCY, args=(ch, bits(v)))
                    compare(f'channel {ch} properties {props} control {fn} {v}')

        # Sounds from memory: played (looping or not) with controls set, their status, stopped, played again.
        images = [wav(22050, 1, 8, 3001, seed=1), wav(22050, 2, 16, 2000, seed=2), wav(11025, 1, 16, 999, seed=3),
                  wav(44100, 2, 8, 1500, seed=4, before=b'LIST\x04\0\0\0abcd')]
        for step in range(60):
            ch = rng.randrange(16)
            pr, orr = both_create(rng.choice(images), MEMORY)
            props = rng.choice((10, 10, 14, 0, 2))
            p.probe_gos_set_properties(ch, props)
            b.call(GOS_SET_PROPERTIES, args=(ch, props))
            loop = rng.randrange(2)
            p.probe_gos_set_looping(ch, loop)
            b.call(GOS_SET_LOOPING, args=(ch, loop))
            v = rng.choice(VALUES)
            p.probe_gos_set_volume(ch, v)
            b.call(GOS_SET_VOLUME, args=(ch, bits(v)))
            v = rng.choice(VALUES)
            p.probe_gos_set_pan(ch, v)
            b.call(GOS_SET_PAN, args=(ch, bits(v)))
            check(f'memory {step}: play', p.probe_gos_play(ch, pr), s32(b.call(GOS_PLAY, args=(ch, orr))))
            compare(f'memory {step} on {ch} played', rings=(ch,))
            check(f'memory {step}: status', p.probe_gos_status(ch), s32(b.call(GOS_STATUS, args=(ch,))))
            what = rng.randrange(4)
            if what == 0:
                p.probe_gos_stop(ch)
                b.call(GOS_STOP, args=(ch,))
                check(f'memory {step}: status after stop', p.probe_gos_status(ch),
                      s32(b.call(GOS_STATUS, args=(ch,))))
            elif what == 1:
                p.probe_gos_destroy(pr)
                b.call(GOS_DESTROY, args=(orr,))
            elif what == 2:
                check(f'memory {step}: played again', p.probe_gos_play(ch, pr),
                      s32(b.call(GOS_PLAY, args=(ch, orr))))
            compare(f'memory {step} on {ch} after {what}', rings=(ch,))

        # Streams: files written here (and a tune from the disc), played on 16 or 17, refilled step by step.
        files = {
            'short16.wav': wav(22050, 2, 16, 50000, seed=5),
            'short8.wav': wav(22050, 1, 8, 50000, seed=6),
            'chunks.wav': wav(22050, 2, 16, 50001, seed=7, before=b'LIST\x06\0\0\0abcdef',
                              extra=b'cue \x08\0\0\0' + bytes(range(8)) + b'junk\x03\0\0\0xyz\0'),
            'odd.wav': wav(11025, 2, 16, 25000, seed=8)[:-3],  # its data chunk claims bytes the file hasn't
            'long16.wav': wav(22050, 2, 16, 120000, seed=9),
        }
        for name, data in files.items():
            (folder / name).write_bytes(data)
        names = list(files)
        disc = None
        for d in (ROOT / 'game' / 'install' / 'data' / 'sound', ROOT / 'game' / 'install' / 'DATA' / 'SOUND'):
            for cand in ('MUSIC21.WAV', 'music21.wav'):
                if (d / cand).is_file():
                    disc = d / cand
        if disc:
            (folder / 'disc.wav').symlink_to(disc)
            names.append('disc.wav')
        for case in range(len(names) * 4):
            name = names[case % len(names)]
            ch = 16 + (case & 1)
            loop = (case >> 1) & 1
            b.time(1000 + case * 7)
            pr, orr = both_create(name, STREAM)
            compare(f'stream {name}: opened')
            p.probe_gos_set_properties(ch, 10)
            b.call(GOS_SET_PROPERTIES, args=(ch, 10))
            p.probe_gos_set_volume(ch, 0.5)
            b.call(GOS_SET_VOLUME, args=(ch, bits(0.5)))
            p.probe_gos_set_looping(ch, loop)
            b.call(GOS_SET_LOOPING, args=(ch, loop))
            check(f'stream {name}: play', p.probe_gos_play(ch, pr), s32(b.call(GOS_PLAY, args=(ch, orr))))
            compare(f'stream {name} on {ch} loop {loop}: played', rings=(ch,))
            ring = b.probe.probe_channel_get(ch, 0x38)
            cursor = 0
            for step in range(rng.randrange(20, 60)):
                ms = rng.choice((0, 1, 11, 50, 125, 400, 1000, 1500, 3999, 4000, 4500, rng.randrange(9000)))
                b.time(b.clock + ms)
                if ring:
                    # The cursor moves on about as the time does (a frame in four bytes, 22050 a second), now and
                    # then not at all, or anywhere.
                    how = rng.randrange(5)
                    if how < 3:
                        cursor = (cursor + ms * 88) % ring
                    elif how == 3:
                        cursor = rng.randrange(ring)
                    cursor &= ~3
                    b.set_play_cursor(ch, cursor)
                if rng.randrange(8) == 0:
                    p.probe_streams_service()
                    # MouseTimer's loop (0x0061ef8a): each channel with a stream resource, streaming.
                    for c in range(18):
                        cp = b.channel_ptr(c)
                        res = o.r32(cp + 0x10) if cp else 0
                        if res and o.r32(res) == STREAM and o.r32(cp + 0x24):
                            b.call(CH_SERVICE, ecx=cp)
                    compare(f'stream {name} on {ch} step {step}: all serviced (+{ms} ms)', rings=(ch,))
                else:
                    check(f'stream {name} step {step}: service', p.probe_channel_service(ch),
                          s32(b.call(CH_SERVICE, ecx=b.channel_ptr(ch))))
                    compare(f'stream {name} on {ch} loop {loop} step {step} (+{ms} ms, cursor {cursor})',
                            rings=(ch,))
                check(f'stream {name} step {step}: status', p.probe_gos_status(ch),
                      s32(b.call(GOS_STATUS, args=(ch,))))
            if case % 3 == 0:
                p.probe_gos_stop(ch)
                b.call(GOS_STOP, args=(ch,))
                compare(f'stream {name}: stopped', rings=(ch,))
            p.probe_gos_destroy(pr)
            b.call(GOS_DESTROY, args=(orr,))
            compare(f'stream {name}: destroyed')
    except Fail:
        pass
    finish(not failures, f'{steps} steps: ' + ('the port matched the original' if not failures else failures[0]))


if __name__ == '__main__':
    main()
