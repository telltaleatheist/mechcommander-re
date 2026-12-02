"""The sound effects (docs/sound.md, "Sound effects" and "Volume and pan"): where each plays, on which channel, how
loud, against the original x86.

    .venv/bin/python tests/differential/test_sound_samples.py

A SoundSystem on both with 40 bites (WAV images, three not WAVs at all, each case's last call), MaxSoundDistance 2800 and the eye somewhere
on the map. Then calls of playDigitalSample: bites in and past the list, at the eye or at objects all round it (on
its axes and diagonals, near, at the edge of hearing, past it and 15 times past it), ambient or not, `farther` or
not, with the effects' volume, the distance and the eye changing between; between them, frames of
SoundSystem::update, sounds that end, the eye gone or the mission. After each: what it returned, the system's
fields (each channel's bite, position and fade), the channels' (volume and pan), the DirectSound calls.
"""
import math
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from sound import Both, System, bits, wav  # noqa: E402

SCENARIO, FRAME, USE_SOUND, USE_MUSIC = 0x809404, 0x794730, 0x7a5460, 0x7a2f10
START_MUSIC = 0x809410
JUNK = (7, 20, 33)  # bites that aren't WAVs


class Fail(Exception):
    pass


def main():
    rng = random.Random(4102)
    b = Both()
    p = b.probe
    failures = []
    steps = 0

    def check(what, port, orig):
        if port != orig:
            failures.append(f'{what}: port {port} original {orig}')
            raise Fail

    def compare(what, ss):
        nonlocal steps
        steps += 1
        pt, ot = b.traces()
        check(f'{what}: DirectSound calls', pt, ot)
        pf, of = ss.fields()
        for (off, a), (_, c) in zip(pf, of):
            check(f'{what}: field +{off:#x}', a, c)
        for ch in range(18):
            pc, oc = b.channel_fields(ch)
            check(f'{what}: channel {ch}', pc, oc)

    try:
        for case in range(8):
            b.reset()
            ss = System(b)
            images = []
            for i in range(40):
                if i in JUNK:
                    images.append(b'JUNK' + bytes(60))
                else:
                    images.append(wav(22050, 1 + i % 2, 8 * (1 + i % 2), 300 + 37 * i, seed=i))
            ss.bites(images, [rng.choice((1.0, 0.5, 0.75, 0.3, 1.2, 0.0)) for _ in images])
            dist = rng.choice((2800.0, 1000.0, 2800.0, 50.0))
            ss.set(0x1f8, dist)
            ss.set(0x298, rng.choice((0x7f, 64, 0, 0xff, 100)))
            b.set_global(USE_SOUND, 1)
            b.set_global(USE_MUSIC, 0 if case == 3 else 1)  # without music, update does nothing (a quirk)
            b.set_global(SCENARIO, 1)
            b.set_global(START_MUSIC, 1)  # no tunes here: test_sound_music.py has them
            b.set_global(FRAME, bits(0.1))
            ex, ey = rng.uniform(-5000, 5000), rng.uniform(-5000, 5000)
            b.eye(True, ex, ey)
            compare(f'case {case}: made', ss)
            for step in range(400):
                r = rng.random()
                if r < 0.55:
                    bite = rng.choice((rng.randrange(40), rng.randrange(45), 22, 0))
                    if bite in JUNK:
                        bite += 1
                    ambient = int(rng.random() < 0.3)
                    farther = int(rng.random() < 0.2)
                    obj = None
                    if rng.random() < 0.8:
                        how = rng.randrange(6)
                        if how == 0:
                            ang = rng.choice(range(0, 360, 45))
                            r_ = rng.choice((1.0, 100.0, dist * 0.99, dist, dist * 1.01, dist * 14.9, dist * 15.1))
                        elif how == 1:
                            ang, r_ = rng.uniform(0, 360), rng.uniform(0, dist * 1.2)
                        elif how == 2:
                            ang, r_ = 0, 0.0
                        else:
                            ang, r_ = rng.uniform(0, 360), rng.uniform(0, dist)
                        x = ex + r_ * math.cos(math.radians(ang))
                        y = ey + r_ * math.sin(math.radians(ang))
                        obj = b.add_object(x, y)
                    pr, orr = ss.play_sample(bite, obj, ambient, farther)
                    check(f'case {case} step {step}: playDigitalSample({bite}, ambient {ambient}, farther {farther})',
                          pr, orr)
                    compare(f'case {case} step {step}: sample {bite}', ss)
                elif r < 0.75:
                    ss.update()
                    compare(f'case {case} step {step}: update', ss)
                elif r < 0.9:
                    ch = rng.choice((1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 13))
                    b.end_sound(ch)
                elif r < 0.93:
                    ex, ey = ex + rng.uniform(-3000, 3000), ey + rng.uniform(-3000, 3000)
                    b.eye(True, ex, ey)
                elif r < 0.95:
                    ss.set(0x298, rng.randrange(256))
                elif r < 0.96:
                    b.eye(False)
                    pr, orr = ss.play_sample(rng.randrange(40), None, 0, 0)
                    check(f'case {case} step {step}: no eye: playDigitalSample', pr, orr)
                    compare(f'case {case} step {step}: no eye', ss)
                    b.eye(True, ex, ey)
                elif r < 0.97:
                    b.set_global(SCENARIO, 0)
                    pr, orr = ss.play_sample(rng.randrange(40), b.add_object(ex + 10, ey), 0, 0)
                    check(f'case {case} step {step}: no mission: playDigitalSample', pr, orr)
                    ss.update()
                    compare(f'case {case} step {step}: no mission', ss)
                    b.set_global(SCENARIO, 1)
                elif r < 0.98:
                    b.set_global(USE_SOUND, 0)
                    pr, orr = ss.play_sample(rng.randrange(40), None, 0, 0)
                    check(f'case {case} step {step}: no sound: playDigitalSample', pr, orr)
                    b.set_global(USE_SOUND, 1)
                else:
                    dist = rng.choice((2800.0, 1000.0, 500.0))
                    ss.set(0x1f8, dist)
            # Last, a bite that isn't a WAV: its channel keeps the sound it let go (a quirk whose effect turns on the
            # heap reusing that memory, which the two sides' heaps don't do alike: docs/sound.md), so nothing after.
            pr, orr = ss.play_sample(rng.choice(JUNK), None, case & 1, 0)
            check(f'case {case}: not a WAV: playDigitalSample', pr, orr)
            compare(f'case {case}: not a WAV', ss)
    except Fail:
        pass
    finish(not failures, f'{steps} calls and frames: ' + ('the port matched the original' if not failures
                                                          else failures[0]))


if __name__ == '__main__':
    main()
