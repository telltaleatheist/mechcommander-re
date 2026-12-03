"""Which shape-table entries whose offset is 0 the game can draw (docs/sprites.md, "Shapes whose offset is 0";
docs/appearance.md). For every shape table in SHAPES.PAK and SHAPES90.PAK: its count and its real entries (offset
not 0); for every appearance type naming it, the frame counts its FIT gives the states that use it.

    .venv/bin/python -I tools/analysis/appearance_frames.py [game/install]

Packed packets are unpacked with the port's LZ decoder (the probe library, build/)."""
import ctypes
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tests' / 'differential'))
from original import load_probe  # noqa: E402

probe = load_probe()
probe.probe_lzdecomp.restype = ctypes.c_int32


def packets(data):
    """Each packet's bytes (None for an empty one), docs/packetfile.md."""
    end = struct.unpack_from('<I', data, 4)[0] & 0x1fffffff
    entries = struct.unpack_from(f'<{end // 4 - 1}I', data, 4)
    out = []
    for i, e in enumerate(entries):
        kind, at = e >> 29, e & 0x1fffffff
        nxt = entries[i + 1] & 0x1fffffff if i + 1 < len(entries) else len(data)
        if kind == 7 or nxt == at:
            out.append(None)
        elif kind == 2:
            size = struct.unpack_from('<I', data, at)[0]
            src = data[at + 4:nxt]
            dest = ctypes.create_string_buffer(size + 16)
            n = probe.probe_lzdecomp(dest, src, len(src))
            out.append(dest.raw[:n])
        else:
            out.append(data[at:nxt])
    return out


def table_counts(table):
    """(count, real, boxes of the offset-0 entries by index) of one shape table: its entries, those whose offset
    isn't 0, and the box each offset-0 entry's header gives (the table's own bytes 8..24: docs/sprites.md). None if
    not a table."""
    head = 6 if table[:2] != b'1.' and table[6:8] == b'1.' else 0  # a 6-byte head before the table
    t = table[head:]
    if len(t) < 8 or t[:4] != b'1.10':
        return None
    count = struct.unpack_from('<i', t, 4)[0]
    if count <= 0 or 8 + 8 * count > len(t):
        return None
    offs = struct.unpack_from(f'<{2 * count}I', t, 8)[0::2]
    box = struct.unpack('<4i', (t[8:24] + bytes(16))[:16])
    return count, sum(1 for o in offs if o != 0), {i: box for i, o in enumerate(offs) if o == 0}


CLASS = {1: 'mech', 2: 'VFX', 4: 'line', 5: 'vehicle', 6: 'arm', 7: 'building', 8: 'elemental', 9: 'power-up'}


def fit_blocks(text):
    blocks, cur = {}, None
    for line in text.decode('latin-1').splitlines():
        m = re.match(r'\s*\[(.+)\]', line)
        if m:
            cur = blocks.setdefault(m.group(1), {})
            continue
        m = re.match(r'\s*\w+\s+(\w+)\s*=\s*([^\s/]*)', line)
        if m and cur is not None:
            cur[m.group(1)] = m.group(2)
    return blocks


def main():
    install = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game' / 'install'
    sprites = install / 'data' / 'sprites'
    shapes = packets((sprites / 'SHAPES.PAK').read_bytes())
    shapes90 = packets((sprites / 'SHAPES90.PAK').read_bytes())
    fits = packets((sprites / 'SPRITES.PAK').read_bytes())
    # Each appearance's tables: the 90-pixel file's packet unless it is empty there (SpriteManager::getShapeData).
    tables = {}
    for p in range(max(len(shapes), len(shapes90))):
        whole = (shapes90[p] if p < len(shapes90) else None) or (shapes[p] if p < len(shapes) else None)
        if whole is None or whole[:4] != b'\xce\xfa\xed\xfe':
            continue
        tables[p] = [table_counts(t) if t else None for t in packets(whole)]
    classes = {}
    for data in packets((install / 'data' / 'objects' / 'OBJECT2.PAK').read_bytes()):
        for m in re.finditer(rb'\bl\s+Appearance\s*=\s*(-?\w+)', data or b''):
            v = int(m.group(1), 0) & 0xffffffff
            classes.setdefault(v & 0xffffff, set()).add(CLASS.get(v >> 24, str(v >> 24)))
    with_zero = {p: [k for k, c in enumerate(ts) if c and c[2]] for p, ts in tables.items()}
    with_zero = {p: ks for p, ks in with_zero.items() if ks}
    print(f'{sum(len(k) for k in with_zero.values())} tables with offset-0 entries in {len(with_zero)} shape packets '
          f'(of {len(tables)})')
    over, checked = [], 0
    for p, ks in sorted(with_zero.items()):
        fit = fit_blocks(fits[p]) if p < len(fits) and fits[p] else {}
        scaled = fit.get('States', {}).get('Scaled', '0') not in ('0', '')
        states = [(name, b) for name, b in fit.items() if 'NumFrames' in b and 'BasePacketNumber' in b]
        kinds = 'VFX states' if 'States' in fit and states else ('no FIT' if not fit else 'other: ' + ','.join(sorted(fit)[:6]))
        used = set()
        for name, b in states:
            frames, base = int(b['NumFrames']), int(b['BasePacketNumber'])
            rots = max(1, int(b.get('NumRotations', '1') or 1))
            for f in range(rots):
                for k in ((base + 2 * f, base + 2 * f + 1) if scaled else (base + f,)):
                    if k < len(tables[p]) and tables[p][k]:
                        used.add(k)
                        checked += 1
                        count, real, zero = tables[p][k]
                        drawn = sorted(i for i in zero if i < min(frames, count))  # the element clamps to count - 1
                        if drawn:
                            over.append((p, name, k, frames, count, real, drawn, zero[drawn[0]]))
        named = '/'.join(sorted(classes.get(p, {'no object'})))
        print(f'  packet {p} ({named}): {len(ks)} tables ({kinds}); used by a state: {len(used & set(ks))}')
    print(f'{checked} (state, table) pairs checked; states that reach an offset-0 entry: {len(over)}')
    for p, name, k, frames, count, real, drawn, box in over:
        w, h = box[2] - box[0] + 1, box[3] - box[1] + 1
        print(f'   shape packet {p} {name} table {k}: NumFrames {frames}, count {count}, real {real}; offset-0 '
              f'entries drawn {drawn}, box {box} ({w} x {h}{", larger than the screen" if w > 640 or h > 480 else ""})')


if __name__ == '__main__':
    main()
