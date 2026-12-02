"""The music (docs/sound.md, "The music"): which tune plays when, and its fades, against the original x86.

    .venv/bin/python tests/differential/test_sound_music.py

A SoundSystem on both (SoundSystem::init, the renderer under it over sound.py's fake DirectSound), with a tune list
of 49 like the disc's sound.snd (two "NONE", two whose files aren't there) and the bites the update reaches (the
fire's). Then frames, as the game runs them: the clock on by the frame, each music channel's play cursor moved on,
MouseTimer's refill, then SoundSystem::update. Between frames, what the game would change: combat or contact
starting and ending, a kill on either side, something on fire, the mission there or not, its opening tune still to
come, the demo, Desperate Measures's campaign, the frame's length, the fade's length, the music's volume, the random
seed, a mission script's tune (playDigitalMusic straight, any number, looping or not). After each frame and call:
what playDigitalMusic returned, the system's fields, the channels', the DirectSound calls, the game's globals, the
random seed and how often each asked who is in combat.

Not compared: in Desperate Measures's campaign, a tune of 24 or more, which the original reads past its list for
(the port's FIX (A) refuses it; test_sound.cpp checks that).
"""
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import scratch  # noqa: E402
from original import finish  # noqa: E402
from sound import GLOBALS, Both, System, bits, service_streams, wav  # noqa: E402

SCENARIO, START_MUSIC, IN_DEMO, CUR_PLANET, FRAME = 0x809404, 0x809410, 0x808798, 0x807fe8, 0x794730
IN_COMBAT, IN_CONTACT, FRIENDLY, ENEMY, FIRE, RAND = 0x80945c, 0x809460, 0x809464, 0x809468, 0x809470, 0x7a7074
USE_SOUND, USE_MUSIC = 0x7a5460, 0x7a2f10


class Fail(Exception):
    pass


def main():
    rng = random.Random(4101)
    b = Both()
    o, p = b.o, b.probe
    folder = scratch('test_sound_music')
    failures = []
    steps = 0

    # The tunes: 2.5 seconds each (a looping one must be over half the ring: docs/sound.md, Streams), two formats.
    names = []
    for i in range(49):
        if i in (3, 30):
            names.append('NONE')
            continue
        name = f'tune{i:02d}'
        names.append(name)
        if i in (8, 34):
            continue
        data = wav(22050, 1, 8, 55125, seed=i) if i % 3 else wav(11025, 2, 16, 27563, seed=i)
        (folder / f'{name}.wav').write_bytes(data)
    b.sound_path(b'')  # the scratch folder is the current one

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
        pg, og = b.globals(GLOBALS)
        for addr, a, c in zip(GLOBALS, pg, og):
            check(f'{what}: global {addr:#x}', a, c)
        check(f'{what}: combat checks', p.probe_snd_combat_checks() - base[0], b.combat_checks)

    base = [0]
    try:
        for case in range(6):
            b.reset()
            ss = System(b)
            ss.tunes(names)
            fire = wav(22050, 1, 8, 4000, seed=99)
            ss.bites([wav(22050, 1, 8, 500 + 7 * i, seed=i) if i != 22 else fire for i in range(30)],
                     [0.5 + 0.01 * i for i in range(30)])
            ss.set(0x1f8, 2800.0)
            ss.set(0x254, rng.choice((1.0, 2.5, 0.5, 3.0)))
            ss.set(0x29a, rng.choice((0x7f, 64, 0, 0xff, 100)))
            b.set_global(USE_SOUND, 1)
            b.set_global(USE_MUSIC, 1)
            b.set_global(SCENARIO, 1)
            b.set_global(START_MUSIC, 0)
            b.set_global(IN_DEMO, int(case == 4))
            b.set_global(CUR_PLANET, int(case in (2, 5)))
            for g in (IN_COMBAT, IN_CONTACT, FRIENDLY, ENEMY, FIRE):
                b.set_global(g, 0)
            b.set_global(RAND, 1 + case)
            b.set_global(FRAME, bits(0.1))
            b.eye(True, 1000.0, 2000.0)
            b.time(5000)
            base[0] = p.probe_snd_combat_checks()  # hooks the counter in (reset lets it go); both from zero here
            b.combat_checks = 0
            compare(f'case {case}: made', ss)
            frame = 0.1
            cursor = {16: 0, 17: 0}
            for f in range(700):
                # What the game changes between frames.
                r = rng.random()
                if r < 0.04:
                    b.set_global(IN_COMBAT, rng.randrange(2))
                elif r < 0.08:
                    b.set_global(IN_CONTACT, rng.randrange(2))
                elif r < 0.10:
                    b.set_global(ENEMY, 1)
                elif r < 0.12:
                    b.set_global(FRIENDLY, 1)
                elif r < 0.14:
                    b.set_global(FIRE, 1)
                elif r < 0.15:
                    b.set_global(SCENARIO, rng.randrange(4) != 0)
                elif r < 0.16:
                    b.set_global(START_MUSIC, rng.randrange(3) == 0)
                elif r < 0.18:
                    frame = rng.choice((0.1, 0.05, 1 / 30, 0.25, 1.0, 0.5, 0.0, 2.0, 0.07))
                    b.set_global(FRAME, bits(frame))
                elif r < 0.19:
                    ss.set(0x254, rng.choice((1.0, 2.5, 0.5, 3.0, 0.1)))
                elif r < 0.20:
                    ss.set(0x29a, rng.randrange(256))
                elif r < 0.21:
                    b.set_global(RAND, rng.randrange(1 << 32))
                elif r < 0.23:
                    tune = rng.choice((rng.randrange(-3, 52), 21, 12, 13, 5, 16, 0, 4, 24, 25, 48, 49))
                    if b.globals([CUR_PLANET])[1][0] == 1 and 24 <= tune < 49:
                        tune -= 25  # past the list after the 25: the port's FIX (A), not the original's to compare
                    loop = rng.randrange(2)
                    pr, orr = ss.play_music(tune, loop)
                    check(f'case {case} frame {f}: playDigitalMusic({tune}, {loop})', pr, orr)
                    compare(f'case {case} frame {f}: after playDigitalMusic({tune}, {loop})', ss)
                elif r < 0.24:
                    ss.set(0x2b4, rng.randrange(2))  # a mission script's tune (ablTune)
                elif r < 0.245:
                    b.set_global(USE_MUSIC, rng.randrange(4) != 0)
                # The frame: the clock, the cursors, the refill, the update.
                b.time(b.clock + int(frame * 1000))
                for ch in (16, 17):
                    ring = p.probe_channel_get(ch, 0x38)
                    if ring and p.probe_channel_get(ch, 0x14):
                        cursor[ch] = (cursor[ch] + int(frame * 1000) * 22) % ring & ~3
                        b.set_play_cursor(ch, cursor[ch])
                service_streams(b)
                ss.update()
                compare(f'case {case} frame {f} ({frame} s)', ss)
    except Fail:
        pass
    finish(not failures, f'{steps} frames and calls: ' + ('the port matched the original' if not failures
                                                          else failures[0]))


if __name__ == '__main__':
    main()
