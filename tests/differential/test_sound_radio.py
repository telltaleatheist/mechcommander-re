"""The radio's queue and playback (docs/sound.md, "The radio"), against the original x86.

    .venv/bin/python tests/differential/test_sound_radio.py

A SoundSystem on both. Messages (RadioData) from four pilots at priorities 1 to 4, of a few types and turns, some
the same turn and packet as one already queued; each with one to three fragments of words and static (a fragment
without words, or without static after the first, now and then). Then, at random: a message queued, asked about
(checkMessage), one removed from the queue, the next moved to playing, the playing one removed, frames of
SoundSystem::update with the radio's sound ending between some of them. After each: what each call returned, the
queue and the message playing (each message known by the order it was made), the system's fields, the channels', the
DirectSound calls.

Not compared: a message whose first static is missing, which the original plays from address 0, and a message put
in ahead of others in a full queue, after which the original can play a message that isn't there (both the port's
FIX (A); test_sound.cpp checks them).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from sound import (SS_CHECK, SS_MOVE, SS_QUEUE, SS_REMOVE_CURRENT, SS_REMOVE_QUEUED, Both, System,  # noqa: E402
                   bits, s32, wav)

SCENARIO, START_MUSIC, USE_SOUND, USE_MUSIC, FRAME = 0x809404, 0x809410, 0x7a5460, 0x7a2f10, 0x794730


class Fail(Exception):
    pass


def main():
    rng = random.Random(4103)
    b = Both()
    o, p = b.o, b.probe
    failures = []
    steps = 0

    def check(what, port, orig):
        if port != orig:
            failures.append(f'{what}: port {port} original {orig}')
            raise Fail

    try:
        for case in range(6):
            b.reset()
            ss = System(b)
            ss.bites([wav(22050, 1, 8, 400, seed=i) for i in range(30)], [1.0] * 30)
            ss.set(0x299, rng.choice((0x7f, 64, 0, 200)))
            b.set_global(USE_SOUND, 1)
            b.set_global(USE_MUSIC, 1)
            b.set_global(SCENARIO, case != 5)
            b.set_global(START_MUSIC, 1)
            b.set_global(FRAME, bits(0.1))
            b.eye(True, 0.0, 0.0)
            heap = o.alloc(0x40)  # radioHeap: its free is a stand-in that keeps everything
            port_ids, orig_ids = {}, {}
            made = 0

            def ident(table, ptr):
                return table.get(ptr, f'?{ptr:#x}') if ptr else None

            def compare(what):
                nonlocal steps
                steps += 1
                out = (ctypes.c_void_p * 9)()
                p.probe_ss_queue_list(ss.port, out)
                pq = [ident(port_ids, v or 0) for v in out]
                oq = [ident(orig_ids, o.r32(ss.orig + 0x26c + 4 * i)) for i in range(8)]
                oq.append(ident(orig_ids, o.r32(ss.orig + 0x264)))
                check(f'{what}: queue and playing', pq, oq)
                pt, ot = b.traces()
                check(f'{what}: DirectSound calls', pt, ot)
                pf, of = ss.fields()
                for (off, a), (_, c) in zip(pf, of):
                    check(f'{what}: field +{off:#x}', a, c)
                for ch in range(18):
                    pc, oc = b.channel_fields(ch)
                    check(f'{what}: channel {ch}', pc, oc)

            def new_message(prio=None, turn=None):
                nonlocal made
                pilot = rng.randrange(1, 5)
                prio = prio or rng.choice((1, 2, 2, 3, 3, 4, 4, 4))
                mtype = rng.randrange(6)
                turn = rng.randrange(4) if turn is None else turn
                msg = rng.randrange(8)
                pm = p.probe_rd_new(msg, mtype, turn, prio, pilot)
                om = o.alloc(0xac)
                o.write(om, struct.pack('<IIII', msg, mtype, 0, 0))
                o.u32(om + 0x90, heap)
                o.u32(om + 0x94, turn)
                o.write(om + 0xa0, bytes([prio]))
                o.u32(om + 0xa8, pilot)
                for k in range(rng.randrange(1, 4)):
                    words = wav(22050, 1, 8, rng.randrange(100, 600), seed=made * 7 + k) \
                        if rng.random() < 0.9 else None
                    noise = wav(11025, 1, 8, rng.randrange(50, 300), seed=made * 5 + k) \
                        if k == 0 or rng.random() < 0.8 else None
                    p.probe_rd_fragment(pm, k, words, len(words) if words else 0, noise, len(noise) if noise else 0)
                    for off, img in ((0x10, words), (0x50, noise)):
                        if img:
                            a = o.alloc(len(img))
                            o.write(a, img)
                            o.u32(om + off + 4 * k, a)
                port_ids[pm] = made
                orig_ids[om] = made
                made += 1
                return pm, om, pilot, prio, mtype

            compare(f'case {case}: made')
            for step in range(500):
                r = rng.random()
                if r < 0.3:
                    queued = [o.r32(ss.orig + 0x26c + 4 * i) for i in range(8)]
                    if all(queued):
                        # Full: only one that comes last (refused). One put in ahead would leave the count one more
                        # than the queue holds, and the original then plays a message that isn't there (a crash; the
                        # port's FIX (A)): test_sound.cpp has that.
                        last = max(o.read(m + 0xa0, 1)[0] for m in queued)
                        if last == 1:
                            continue
                        pm, om, pilot, prio, mtype = new_message(last, 100 + step)
                    else:
                        pm, om, pilot, prio, mtype = new_message()
                    ask = (rng.randrange(1, 5), rng.randrange(1, 5), rng.randrange(6))
                    check(f'case {case} step {step}: checkMessage{ask}', p.probe_ss_check(ss.port, *ask),
                          s32(b.call(SS_CHECK, ecx=ss.orig, args=ask)))
                    check(f'case {case} step {step}: queueRadioMessage (pilot {pilot}, priority {prio})',
                          s32(p.probe_ss_queue(ss.port, pm)), s32(b.call(SS_QUEUE, ecx=ss.orig, args=(om,))))
                    compare(f'case {case} step {step}: queued {made - 1}')
                elif r < 0.36:
                    i = rng.randrange(-1, 9)
                    p.probe_ss_remove_queued(ss.port, i)
                    b.call(SS_REMOVE_QUEUED, ecx=ss.orig, args=(i & 0xffffffff,))
                    compare(f'case {case} step {step}: removed queued {i}')
                elif r < 0.39:
                    p.probe_ss_move(ss.port)
                    b.call(SS_MOVE, ecx=ss.orig)
                    compare(f'case {case} step {step}: moved to playing')
                elif r < 0.41:
                    p.probe_ss_remove_current(ss.port)
                    b.call(SS_REMOVE_CURRENT, ecx=ss.orig)
                    compare(f'case {case} step {step}: removed playing')
                else:
                    if rng.random() < 0.6:
                        b.end_sound(0)
                    ss.update()
                    compare(f'case {case} step {step}: update')
    except Fail:
        pass
    finish(not failures, f'{steps} calls and frames: ' + ('the port matched the original' if not failures
                                                          else failures[0]))


if __name__ == '__main__':
    main()
