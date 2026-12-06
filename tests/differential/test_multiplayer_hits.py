"""MultiPlayer::addWeaponHitChunk, both forms (0x00605f50 the chunk, 0x00606040 the target and shot), against the
original x86 (MC1-108: what a unit's refit sends, docs/pilots.md, "The refit").

    .venv/bin/python tests/differential/test_multiplayer_hits.py [rounds]

The world is test_wchunk.py's (a network game's roster, the objects of every class on Achilles, the asserts and Fatals
stood in the same on both sides). Each round a queue of 0 to 0x3ff words at random, then either form with a hit chunk
at random (the in-range kind and the others: the packed word fails the unpack check and the original reports it, with
its dump) or a target and a shot. Compared: the answer (how many are queued), the count, every queued word, the chunk
after (its packed word), and the asserts, Fatals and dump's text, as test_wchunk compares them. Not run: a full queue
(the original reports it and goes on writing past the queue; the rebuild queues nothing: docs/fixes.md, in the bounds
test).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from terrain import Fail  # noqa: E402
from test_wchunk import (HIT_FLOATS, I32, MOVERS, P, PU32, SHOT_FLOATS, SIGNATURES, TERRAIN, TRAIN, DRONE, TURRET,  # noqa: E402
                         Chunks, same)

ADD_CHUNK, ADD_SHOT = 0x00605f50, 0x00606040
MAX = 0x400
COUNT_AT, WORDS_AT = 0x438, 0x43c

SIGNATURES['probe_wc_queue'] = ([I32, ctypes.POINTER(I32), PU32, ctypes.c_char_p, P, ctypes.c_char_p, I32], I32)


class Queue(Chunks):
    def __init__(self):
        super().__init__()
        p = self.probe
        fn = p.probe_wc_queue
        fn.argtypes, fn.restype = SIGNATURES['probe_wc_queue']
        o = self.o
        self.mplayer = o.alloc(WORDS_AT + 4 * MAX + 0x40)  # (the queue's room, as the object has it)
        o.write(self.mplayer, bytes(WORDS_AT + 4 * MAX + 0x40))

    def queue(self, rng, rounds):
        o, p = self.o, self.probe
        img_o, shot_o = o.alloc(0x24), o.alloc(0x14)
        dumps = 0
        for r in range(rounds):
            self.world(1, int(rng.random() < 0.5), self.movers, rng.randrange(-1, 3))
            o.u32(0x007a9e2c, self.mplayer)
            count = rng.choice((0, 0, 1, rng.randrange(0, MAX - 1), MAX - 1, MAX - 2))
            words = [rng.getrandbits(32) for _ in range(MAX)]
            o.u32(self.mplayer + COUNT_AT, count)
            o.write(self.mplayer + WORDS_AT, struct.pack(f'<{MAX}I', *words))
            form = rng.choice((9, 10, 10))
            what = f'queue {r} form {form} count {count}'
            if form == 9:
                img = self.hit_image(rng, rng.random() < 0.85)
                o.write(img_o, img)
                answer = self.ocall(ADD_CHUNK, self.mplayer, [img_o])
                shot, target, refit = bytes(0x14), None, 0
            else:
                target = self.obj(rng)
                shot = struct.pack('<iifif', 0, rng.choice((-3, 0, 1, 2, 3, 6, 7, 299)),
                                   self.damage(rng, quarter=rng.random() < 0.9), rng.randrange(-1, 12), self.angle(rng))
                refit = rng.randrange(0, 2)
                o.write(shot_o, shot)
                img = bytes(0x24)
                answer = self.ocall(ADD_SHOT, self.mplayer, [target[0], shot_o, refit])
            n, buf = I32(count), ctypes.create_string_buffer(img, 0x24)
            port_words = (ctypes.c_uint32 * MAX)(*words)
            port = p.probe_wc_queue(form, ctypes.byref(n), port_words, buf, target[1] if target else None,
                                    ctypes.create_string_buffer(shot, 0x14), refit)
            if answer != port:
                raise Fail(f'{what}: answer original {answer}, port {port}')
            on = o.r32(self.mplayer + COUNT_AT)
            if on != n.value:
                raise Fail(f'{what}: count original {on}, port {n.value}')
            ow = struct.unpack(f'<{MAX}I', o.read(self.mplayer + WORDS_AT, 4 * MAX))
            if list(ow) != list(port_words):
                k = next(i for i in range(MAX) if ow[i] != port_words[i])
                raise Fail(f'{what}: word {k} original {ow[k]:#x}, port {port_words[k]:#x}')
            if form == 9 and not same(o.read(img_o, 0x24), buf.raw[:0x24], HIT_FLOATS):
                raise Fail(f'{what}: the chunk after: original {o.read(img_o, 0x24).hex()}, port {buf.raw[:0x24].hex()}')
            dumps += self.take(what)
            self.seen[f'form {form}'] = self.seen.get(f'form {form}', 0) + 1
        return rounds, dumps


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 1000
    rng = random.Random(10803)
    b = Queue()
    try:
        name = 'Achilles'
        if b.load(name) != 0:
            raise Fail(f'{name}: the map did not load')
        b.meters_side = struct.unpack('<f', b.o.read(0x00809f40, 4))[0]
        b.file_stubs()
        b.movers = b.make_objects(rng)
        n, dumps = b.queue(rng, rounds)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    finish(True, f'ok: {n} queued ({dumps} dumped; {", ".join(f"{k.strip()!r} {v}" for k, v in b.seen.items())}) '
                 f'on {name}: as the original')


if __name__ == '__main__':
    main()
