#!/usr/bin/env python3
"""Rebuild the git-ignored game/ folder from a MechCommander Gold disc image.

    python3 -I tools/game/make_game_dir.py <image.zip | image.nrg | image.iso> [--game game] [--tmp DIR]

Makes, under --game (default game/ beside tools/):

    reference-disc/   the disc image as given (the .nrg, unzipped if needed)
    disc/             every file on the disc, as the game sees the CD
    install/          a full install (every option ticked), laid out as the disc's
                      installer script (SETUP/SETUP.INS) does it; see docs/game-files.md
    editor/           the Mission Editor's InstallShield 5 cabinet, unpacked by group
    SHA256SUMS        every file above

Needs 7-Zip (7zz or 7z) for the ISO and unshield for the editor's cabinet.
Stdlib only otherwise. Read-only on its input: the image is never moved or changed.
"""
import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

# The retail Gold disc (English), as both the reference zip and the owner's own image hold it.
KNOWN_NRG_SHA256 = 'a6edee295bc894990841544616adc22f1f7015ffcd5c89aebb0f8c30fb2f8215'
KNOWN_MCX_SHA256 = '5bf1fece0044874c9ec79dedafda889bf7e9f776ce54be66ea9dd386527044bb'


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def nrg_tracks(path):
    """Tracks of a Nero image: [(sector_size, mode, start_offset, end_offset)]. Nero 5.5+ (NER5) and older (NERO)."""
    with open(path, 'rb') as f:
        f.seek(0, 2)
        size = f.tell()
        f.seek(size - 12)
        tail = f.read(12)
        if tail[:4] == b'NER5':
            chunks = struct.unpack('>Q', tail[4:])[0]
        else:
            f.seek(size - 8)
            tail = f.read(8)
            if tail[:4] != b'NERO':
                raise SystemExit(f'{path}: not a Nero image (no NER5/NERO footer)')
            chunks = struct.unpack('>I', tail[4:])[0]
        f.seek(chunks)
        tracks = []
        while True:
            cid = f.read(4)
            length = struct.unpack('>I', f.read(4))[0]
            data = f.read(length)
            if cid in (b'DAOX', b'DAOI'):
                first, last = data[20], data[21]
                entry = 42 if cid == b'DAOX' else 30
                fmt = '>QQQ' if cid == b'DAOX' else '>III'
                for i in range(last - first + 1):
                    e = data[22 + i * entry: 22 + (i + 1) * entry]
                    sector = struct.unpack('>H', e[12:14])[0]
                    _, index1, end = struct.unpack(fmt, e[18:entry])
                    tracks.append((sector, e[14:16].hex(), index1, end))
            if cid == b'END!' or not cid:
                break
        return tracks


def carve(src, dst, start, end):
    with open(src, 'rb') as fi, open(dst, 'wb') as fo:
        fi.seek(start)
        left = end - start
        while left:
            block = fi.read(min(left, 1 << 24))
            if not block:
                raise SystemExit(f'{src}: image ends early')
            fo.write(block)
            left -= len(block)


def seven_zip():
    for name in ('7zz', '7z'):
        if shutil.which(name):
            return name
    raise SystemExit('7-Zip (7zz or 7z) is needed to read the ISO')


def find(root, rel):
    """A disc path, matched without regard to case (disc names are mostly upper case)."""
    here = root
    for part in Path(rel).parts:
        names = {p.name.lower(): p for p in here.iterdir()}
        if part.lower() not in names:
            raise SystemExit(f'not on the disc: {rel}')
        here = names[part.lower()]
    return here


def copy(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)


def glob_ci(folder, pattern):
    import fnmatch
    return sorted(p for p in folder.iterdir() if p.is_file() and fnmatch.fnmatch(p.name.lower(), pattern.lower()))


# What SETUP.INS copies for a full install, in its order. (source folder on the disc, patterns, target folder)
INSTALL_COPIES = [
    ('', ['*.fst', '*.dll', 'windows.fit', 'FASA.url', 'mplayer.url', 'thezone.url', 'mcx.exe', 'mcxtract.exe',
          'mplaynow.*', 'readme.txt'], ''),
    ('THEZONE', ['zonea502.exe'], 'TheZone'),
    ('DATA/ART', ['art.pak'], 'data/art'),
    ('DATA/SAVEGAME', ['*.pkk', '*.mpk', '*.sol'], 'data/savegame'),
    ('DATA/MOVIES', ['opvid*.smk', 'mcxvid*.smk', 'pilot*.smk'], 'data/movies'),
    ('DATA/OBJECTS', ['object2.pak'], 'data/objects'),
    ('DATA/SOUND', ['*.wav', '*.pak'], 'data/sound'),
    ('DATA/SPRITES', ['larms.pak', 'rarms.pak', 'torsos.pak', 'legs.pak', 'larms90.pak', 'rarms90.pak',
                      'torsos90.pak', 'legs90.pak', 'shapes90.pak', 'shapes.pak', 'sprites.pak', 'feet.pak',
                      'crater.pak', 'shadow.pak', 'blip.pak', 'cursors.pak'], 'data/sprites'),
    ('DATA/TILES', ['tiles.pak', 'gtiles.pak', 'tiles90.pak', 'gtiles90.pak'], 'data/tiles'),
    ('', ['hsbrmp.exe'], ''),
]
# Folders the installer makes even when nothing is copied into them.
INSTALL_DIRS = ['data/terrain', 'data/savegame/temp', 'MPLAYNOW/MPLAYER']

# system.cfg and prefs.cfg line for line as SETUP.INS writes them for a full install (decoded from the
# script's write calls, not taken from a real install: see docs/game-files.md). CD paths take the CD's
# drive, here D:\. "FIle3", "FIle4" and "PermOdule" are spelled so in the script.
SYSTEM_CFG = r'''FITini

[UseSound]

[UseMusic]

[ABL]
ul SymbolTableHeapSize = 1023999
ul StackHeapSize = 511999
ul CodeHeapSize = 307199
ul RunTimeStackSize = 20479
ul MaxCodeBlockSize = 51199
ul MaxRegisteredModules = 200
ul MaxStaticVariables = 1000
l MaxWatchesPerModule = 20
l MaxBreakPointsPermOdule = 20
ul DebuggerEnabled = 0
ul IncludeDebugInfo = 0

[systemHeap]
ul systemHeapSize=4095999
ul guiHeapSize=4095999
ul soundHeapSize=1023999
ul logisticsHeapSize=16777215

[systemPaths]

st terrainPath = "data\terrain\"
st palettePath = "data\palette\"
st paletteName = "palette"
st artPath = "data\art\"
st fontPath = "data\fonts\"
st savePath = "data\savegame\"
st spritePath = "data\sprites\"
st CDspritePath = "D:\data\sprites\"
st shapesPath = "data\sprites\"
st soundPath = "data\sound\"
st CDsoundPath = "data\sound\"
st objectPath = "data\objects\"
st cameraPath = "data\cameras\"
st tilePath = "data\tiles\"
st tile90Path = "data\tiles\"
st missionPath = "data\missions\"
st missionName = "MechCmdr1"
st warriorPath = "data\missions\warriors\"
st profilePath = "data\missions\profiles\"
st interfacepath = "data\iface\"
st CDmoviepath = "D:\data\movies\"
st moviepath = "data\movies\"

[FastFiles]
l NumFastFiles = 5

st File0="art.fst"
st File1="mission.fst"
st File2="misc.fst"
st FIle3="terrain.fst"
st FIle4="shapes.fst"

FITend
'''
# More than 60,000K of RAM; under 20,000K or 60,000K the script writes the lower-memory variants.
PREFS_CFG = '''FITini

[MechCommander]
b PaletteCycle = T
b DirectDraw = T
b Use90Pixel = t
b Force45Pixel = f

FITend
'''


def build_install(disc, install):
    for src_dir, patterns, dst_dir in INSTALL_COPIES:
        folder = find(disc, src_dir) if src_dir else disc
        for pattern in patterns:
            matches = glob_ci(folder, pattern)
            if not matches:
                raise SystemExit(f'installer pattern matched nothing: {src_dir}/{pattern}')
            for src in matches:
                copy(src, install / dst_dir / src.name)
    for d in INSTALL_DIRS:
        (install / d).mkdir(parents=True, exist_ok=True)
    mplaynow = find(disc, 'MPLAYNOW')
    for src in sorted(mplaynow.rglob('*')):
        if src.is_file():
            copy(src, install / 'MPLAYNOW' / src.relative_to(mplaynow))
    (install / 'system.cfg').write_bytes(SYSTEM_CFG.replace('\n', '\r\n').encode('latin1'))
    (install / 'prefs.cfg').write_bytes(PREFS_CFG.replace('\n', '\r\n').encode('latin1'))


def main():
    here = Path(__file__).resolve().parents[2]
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('image', help='the disc image: a .zip holding one .nrg/.iso, a .nrg, or an .iso')
    ap.add_argument('--game', default=str(here / 'game'), help='the folder to fill (default: game/ in the repo)')
    ap.add_argument('--tmp', help='scratch folder for the carved ISO (default: a system temp folder)')
    ap.add_argument('--force', action='store_true', help='replace disc/, install/ and editor/ if they exist')
    args = ap.parse_args()

    image = Path(args.image).expanduser().resolve()
    game = Path(args.game).resolve()
    for sub in ('disc', 'install', 'editor'):
        if (game / sub).exists():
            if not args.force:
                raise SystemExit(f'{game / sub} exists; pass --force to rebuild it')
            shutil.rmtree(game / sub)
    ref = game / 'reference-disc'
    ref.mkdir(parents=True, exist_ok=True)

    if image.suffix.lower() == '.zip':
        with zipfile.ZipFile(image) as z:
            members = [m for m in z.namelist() if m.lower().endswith(('.nrg', '.iso'))]
            if len(members) != 1:
                raise SystemExit(f'{image}: expected one .nrg or .iso inside, found {members}')
            target = ref / Path(members[0]).name
            if not target.exists():
                print(f'unzipping {members[0]}')
                with z.open(members[0]) as fi, open(target, 'wb') as fo:
                    shutil.copyfileobj(fi, fo, 1 << 24)
            image = target
    elif not (ref / image.name).exists():
        shutil.copy2(image, ref / image.name)

    digest = sha256(image)
    print(f'{image.name}: sha256 {digest}' + ('  (the known retail Gold disc)' if digest == KNOWN_NRG_SHA256 else
                                             '  (NOT the known retail Gold image: check every step)'))

    with tempfile.TemporaryDirectory(dir=args.tmp) as tmp:
        iso = image
        if image.suffix.lower() == '.nrg':
            tracks = nrg_tracks(image)
            for n, (sector, mode, start, end) in enumerate(tracks, 1):
                print(f'track {n}: {sector}-byte sectors, mode {mode}, {(end - start) // sector} sectors')
            data = [t for t in tracks if t[0] == 2048]
            if len(data) != 1 or len(tracks) != 1:
                raise SystemExit('expected one 2048-byte data track and nothing else (CD audio is not handled)')
            iso = Path(tmp) / 'disc.iso'
            carve(image, iso, data[0][2], data[0][3])
        disc = game / 'disc'
        subprocess.run([seven_zip(), 'x', '-y', '-bso0', '-bsp0', f'-o{disc}', str(iso)], check=True)

    mcx = sha256(find(disc, 'MCX.EXE'))
    print(f'MCX.EXE: sha256 {mcx}' + ('  (2.99.7.2601, the retail exe)' if mcx == KNOWN_MCX_SHA256 else '  (unknown build)'))

    print('laying out a full install')
    build_install(disc, game / 'install')

    if shutil.which('unshield'):
        print('unpacking the Mission Editor cabinet')
        editor = game / 'editor'
        editor.mkdir()
        subprocess.run(['unshield', '-d', str(editor), 'x', str(find(disc, 'MCEDSETP/DISK1/DATA1.CAB'))],
                       stdout=subprocess.DEVNULL,
                       check=True)
    else:
        print('unshield not found: editor/ skipped')

    print('writing SHA256SUMS')
    lines = []
    for p in sorted(game.rglob('*')):
        if p.is_file() and p.name != 'SHA256SUMS':
            lines.append(f'{sha256(p)}  {p.relative_to(game).as_posix()}\n')
    (game / 'SHA256SUMS').write_text(''.join(lines))
    print(f'done: {len(lines)} files')

    known = here / 'docs' / 'game-files' / 'SHA256SUMS'
    if known.exists():
        want, got = set(known.read_text().splitlines()), {l.rstrip('\n') for l in lines}
        if want == got:
            print(f'matches {known.relative_to(here)}: the same files as the reference build')
        else:
            for l in sorted(want - got):
                print('  missing or different:', l)
            for l in sorted(got - want):
                print('  not in the reference build:', l)
            print(f'differs from {known.relative_to(here)}: see above')
            sys.exit(1)


if __name__ == '__main__':
    main()
