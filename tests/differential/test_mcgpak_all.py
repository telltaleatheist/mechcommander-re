"""Every archive in the install through mcgpak (tools/mcgpak), and what it packs read back through the original's own
FastFile and PacketFile (lib\\ffile.cpp, lib\\Packet.cpp, LZDecomp) in the emulator, and the port's: 5 FastFiles and
61 packet files; about 10 minutes.

    .venv/bin/python tests/differential/test_mcgpak_all.py [count]

For each archive: unpack it, and pack the folder again; that comes out byte for byte the archive (the original's
readers already read those in test_fastfile_all and test_packetfile_all). Then the index flipped, every stored entry
packed and every packed one stored, with a checksum on the packet files under 4 MB that have none and none on those
that do: an archive no original tool made. That one is opened by both sides and every entry read (FastFile:
openFast by its name, sizeFast, lzSizeFast, readFast; packet files: seekPacket and readPacket, the fields after
each), each result the same on both sides and each entry's bytes the unpacked file's. `count` takes only the first
archives (a quick look; the test is all of them). The tool is the build's mcgpak, beside the probe (MCGPAK names
another).
"""
import ctypes
import os
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import FF_CLOSE, FF_CTOR, FF_LZSIZE, FF_OPEN, FF_OPENFAST, FF_READ, FF_SIZE, s32, scratch  # noqa: E402
from original import HEAP, ROOT, finish  # noqa: E402
from packfiles import LZ_PACKET_SIZE, PAK_CLOSE, PAK_CTOR, PAK_OPEN, PAK_READ, PAK_SEEK, Packs  # noqa: E402

READ = 1
INDEX = 'mcgpak-index.txt'
CHECKSUM_UNDER = 4 << 20


def tool_path():
    if os.environ.get('MCGPAK'):
        return Path(os.environ['MCGPAK'])
    exe = 'mcgpak.exe' if os.name == 'nt' else 'mcgpak'
    for d in ([Path(os.environ['MCG_PROBE']).parent] if os.environ.get('MCG_PROBE') else []) + [ROOT / 'build']:
        if (d / exe).exists():
            return d / exe
    raise SystemExit('no mcgpak beside the probe or in build/ (cmake --build build --target mcgpak)')


def flip(folder, packet, size):
    """The index with stored and packed swapped (auto lines don't occur in an unpacked one), and a packet file's
    checksum turned on when it is small and has none, off when it has one. The count of entries flipped."""
    lines, flipped = [], 0
    for line in (folder / INDEX).read_text(encoding='latin-1').split('\n'):
        word, _, rest = line.partition(' ')
        if word in ('stored', 'packed') and rest:
            line = ('packed ' if word == 'stored' else 'stored ') + rest
            flipped += 1
        elif line == 'checksum no' and size < CHECKSUM_UNDER:
            line = 'checksum yes'
        elif line == 'checksum yes':
            line = 'checksum no'
        lines.append(line)
    (folder / INDEX).write_text('\n'.join(lines), encoding='latin-1')
    return flipped


def main():
    limit = int(sys.argv[1]) if len(sys.argv) > 1 else None
    install = ROOT / 'game' / 'install'
    fsts = sorted(p for p in install.iterdir() if p.suffix.lower() == '.fst')
    paks = sorted(install.rglob('*.[pP][aA][kK]'))
    if not fsts or not paks:
        raise SystemExit('no .fst or .pak in game/install (docs/game-files.md)')
    mcgpak = tool_path()
    work = scratch('mcgpak-all')
    b = Packs()
    o, p = b.o, b.probe
    # 256 MB of heap (the stand-in never frees): the tables, each growth of the unpack buffer, and the whole file the
    # original's checkSumFile reads into memory for each of the 47 checksums (25 MB).
    o.uc.mem_map(HEAP + 0x1000000, 0xf000000)
    room = 8 << 20  # the largest entry or packet unpacked is 6 MB
    buf = o.alloc(room)
    pbuf = ctypes.create_string_buffer(room)
    names = b.cstr('x' * 260)
    counts = {'archives': 0, 'entries': 0, 'flipped': 0, 'bytes': 0, 'checksums': 0}

    def run(*args):
        r = subprocess.run([str(mcgpak), *map(str, args)], capture_output=True, text=True)
        if r.returncode != 0:
            finish(False, f'FAIL: mcgpak {" ".join(map(str, args))}: {r.stderr.strip()}')

    for path in (fsts + paks)[:limit]:
        rel = path.relative_to(install)
        packet = path.suffix.lower() == '.pak'
        unpacked, same, flipped = work / 'u', work / ('same' + path.suffix), work / ('flip' + path.suffix)
        shutil.rmtree(unpacked, ignore_errors=True)
        run('unpack', path, unpacked)
        run('pack', unpacked, same)
        if same.read_bytes() != path.read_bytes():
            finish(False, f'FAIL: {rel}: packed again, not the same bytes')
        had_sum = 'checksum yes' in (unpacked / INDEX).read_text(encoding='latin-1')
        counts['flipped'] += flip(unpacked, packet, path.stat().st_size)
        run('pack', unpacked, flipped)
        index = [l for l in (unpacked / INDEX).read_text(encoding='latin-1').split('\n')
                 if l and not l.startswith(('#', 'mcgpak ', 'checksum '))]
        counts['checksums'] += packet and not had_sum and path.stat().st_size < CHECKSUM_UNDER
        name = str(flipped)
        if not packet:
            ff = o.alloc(0x18)
            b.call(FF_CTOR, ecx=ff)
            a = b.call(FF_OPEN, ecx=ff, args=(b.cstr(name),))
            pf = p.probe_ff_new()
            c = p.probe_ff_open(pf, name.encode('latin-1'))
            if a != c or a != 0:
                finish(False, f'FAIL: {rel} flipped: open: original {a}, port {c}')
            for line in index:
                entry = line.partition(' ')[2]
                want = (unpacked / Path(*entry.split('\\'))).read_bytes()
                what = f'{rel} flipped: {entry}'
                o.write(names, entry.encode('latin-1') + b'\0')
                i, pi = b.call(FF_OPENFAST, ecx=ff, args=(names,)), p.probe_ff_openfast(pf, entry.encode('latin-1'))
                got = [(i, pi), (b.call(FF_SIZE, ecx=ff, args=(i,)), p.probe_ff_size(pf, pi)),
                       (b.call(FF_LZSIZE, ecx=ff, args=(i,)), p.probe_ff_lzsize(pf, pi))]
                n = len(want)
                o.write(buf, b'\xcd' * (n + 16))
                ctypes.memset(pbuf, 0xcd, n + 16)
                got.append((b.call(FF_READ, ecx=ff, args=(i, buf, n)), p.probe_ff_read(pf, pi, pbuf, n)))
                for k, (x, y) in enumerate(got):
                    if x != y:
                        finish(False, f'FAIL: {what}: {("openFast", "sizeFast", "lzSizeFast", "readFast")[k]} '
                                      f'original {x}, port {y}')
                if got[3][0] != n or got[1][0] != n:
                    finish(False, f'FAIL: {what}: read {got[3][0]} of {n} bytes on both sides')
                if o.read(buf, n + 16) != want + b'\xcd' * 16 or pbuf.raw[:n + 16] != want + b'\xcd' * 16:
                    finish(False, f'FAIL: {what}: the bytes read are not the file\'s')
                counts['entries'] += 1
                counts['bytes'] += n
            b.call(FF_CLOSE, ecx=ff)
            p.probe_ff_close(pf)
            p.probe_ff_delete(pf)
        else:
            f = o.alloc(0x70)
            b.call(PAK_CTOR, ecx=f)
            pf = p.probe_pak_new()
            a = b.call(PAK_OPEN, ecx=f, args=(b.cstr(name), READ, 50))
            c = p.probe_pak_open(pf, name.encode('latin-1'), READ)
            if a != c or a != 0:
                finish(False, f'FAIL: {rel} flipped: open: original {a}, port {c}')
            b.compare_pak(f, pf, f'{rel} flipped, after open')
            if s32(o.r32(f + 0x4c)) != len(index):
                finish(False, f'FAIL: {rel} flipped: {s32(o.r32(f + 0x4c))} packets, the index has {len(index)}')
            for i, line in enumerate(index):
                word, _, file = line.partition(' ')
                want = b'' if word == 'empty' else (unpacked / file).read_bytes()
                what = f'{rel} flipped: packet {i}'
                a, c = b.call(PAK_SEEK, ecx=f, args=(i,)), p.probe_pak_seek(pf, i)
                if a != c or a != 0:
                    finish(False, f'FAIL: {what}: seekPacket: original {a}, port {c}')
                b.compare_pak(f, pf, f'{what} after seekPacket')
                kind = s32(o.r32(f + 0x5c))
                if kind != {'empty': 7, 'stored': 0, 'packed': 2}[word]:
                    finish(False, f'FAIL: {what}: stored as type {kind}, the index says {word}')
                n = len(want)
                o.write(buf, b'\xcd' * (n + 16))
                ctypes.memset(pbuf, 0xcd, n + 16)
                a, c = b.call(PAK_READ, ecx=f, args=(i, buf)), p.probe_pak_read(pf, i, pbuf)
                if a != c or a != n:
                    finish(False, f'FAIL: {what}: readPacket: original {a}, port {c}, the file {n} bytes')
                if o.read(buf, n + 16) != want + b'\xcd' * 16 or pbuf.raw[:n + 16] != want + b'\xcd' * 16:
                    finish(False, f'FAIL: {what}: the bytes read are not the file\'s')
                b.compare_pak(f, pf, f'{what} after readPacket')
                counts['entries'] += 1
                counts['bytes'] += n
            b.call(PAK_CLOSE, ecx=f)
            p.probe_pak_close(pf)
            p.probe_pak_delete(pf)
        if o.r32(LZ_PACKET_SIZE) != p.probe_lz_packet_buffer_size():
            finish(False, f'FAIL: {rel}: the unpack buffer\'s size: original {o.r32(LZ_PACKET_SIZE)}, port '
                          f'{p.probe_lz_packet_buffer_size()}')
        counts['archives'] += 1
        shutil.rmtree(unpacked, ignore_errors=True)
        same.unlink()
        flipped.unlink()
    os.chdir(ROOT)
    shutil.rmtree(work, ignore_errors=True)
    finish(True, f'ok: {counts["archives"]} archives packed again the same; flipped ({counts["flipped"]:,} entries '
                 f'asked the other storage, {counts["checksums"]} checksums added), {counts["entries"]:,} entries '
                 f'({counts["bytes"]:,} bytes) read by the original and the port as the files')


if __name__ == '__main__':
    main()
