# MCG-NG as a cross-check

MCG-NG (`sp00nznet/mcgoldng` on GitHub, MIT license, 8 commits on 2026-02-01 and 02) is a new engine for
MechCommander Gold's data, about 11,000 lines of C++ with SDL 2. Its readers and its `docs/FILE_FORMATS.md` were
checked here against the exe (`MCX.EXE` 2.99.7.2601) and against every archive in a full install (`game/install/`,
`docs/game-files.md`). Its game logic (combat, mechs, missions) is its own invention, not the original's, and is
not a reference for anything.

**No MCG-NG code is used in this project.** Its code was only compiled and run on the side, to test it. If any is
ever reused, it is credited here and its MIT notice goes beside it.

## What it gets right, and where it differs

| Format | MCG-NG | The exe | Verdict |
|---|---|---|---|
| FST archive | count, then 262-byte entries: offset, packed size, size, 250-byte name | the same (`FastFile::open` `0x00644d80`) | **Right.** |
| FST compression | packed when the packed size is less than the size | packed when the two sizes *differ* (`FastFile::readFast` `0x006450f0`) | Near enough: none of the disc's 4,748 entries has a packed size larger than its size. |
| PAK header | `0xFEEDFACE`, then a table of 29-bit offsets with a 3-bit type; count = first offset / 4 − 2 | the same layout (`PacketFile::afterOpen` `0x0064d050`, `readPacketOffset` `0x0064d210`), but the first dword may also be a checksum: the sum of every byte after it | **Right** for the disc: all 61 PAK files start with `0xFEEDFACE`. Its code reads the table correctly; its doc's diagram doesn't show the count dword at offset 4. |
| PAK storage types | 0 raw, 1 FWF, 2 LZ, 3 Huffman, 4 zlib, 7 empty | 0 and 1 read raw, 2 LZ, 7 empty; any other is an error (`PacketFile::seekPacket` `0x0064d430`) | **Wrong** on Huffman and zlib: the exe has neither. The disc uses 0 (5,113 packets), 2 (16,355) and 7 (13,204). |
| LZ | LZW, codes 9 to 12 bits, 256 clears, 257 ends, 258 is the first free code | the same constants (`LZDecomp` `0x0064cc80`) | **Its decoder is broken.** On `ART.FST` it gave the wrong size for each of the first 5 packed entries and then never returned on the 6th. It reads the stream's first code (the clear code) as a byte, and it loops forever once the input runs out. A decoder written from the exe's code gives the exact size for all 4,694 packed entries in the five FSTs. |
| FIT text files | `FITini`, `[Block]`, `type name = value`, `FITend`; `TRUE`/`FALSE`; comments `//` or `;` | see below (`Lib/Inifile.cpp`, `FitIniFile`) | **Mostly right; differs in the details** that decide what a file means (below). |
| Shapes (VFX) | per-shape header `bounds, origin, xmin, ymin, xmax, ymax` | the exe's own debug information has `SHAPEHEADER` with the same six fields (`docs/debug-types.h`) | **The header is right.** Its RLE decoding is not checked: the exe's is in assembly (`VFX_shape_draw`, `vfxa.asm`), and MCG-NG's own history calls its mech-sprite decoding unfinished ("multiple RLE decoding strategies attempted"). |
| Smacker | — | `smackw32.dll` | A stub in MCG-NG; nothing to check. |
| Palettes, TGA | 6-bit palettes widened to 8 bits; a TGA loader | not checked here | Left to the stories that port them. |

### FIT files as the exe reads them

Checked across all 774 `.fit` files in the FSTs:

- **The header** is found by searching the first line for `FITini` (`FitIniFile::afterOpen` `0x00649250`). Every
  file has it.
- **The end marker is never read.** `FITend` is written only when the game writes a FIT file (`atClose`); reading
  stops at the file's end. The disc spells it `FITEnd` (488 files), `FITend` (253) and `[FITend]` (4, which the exe
  counts as an empty block), and 9 files have stray bytes after it. None of that matters to the game.
- **A block** is any line starting with `[` (`findNextBlockStart` `0x006490f0`).
- **A value is found by its type and name together.** `readIdLong` (`0x0064a190`) looks for a line starting with
  `l <name>` (case ignored), then spaces, then `=`. So `l Speed` and `f Speed` are different keys, and a type
  mismatch reads as "not found", not as a conversion. The prefixes on the disc: `f`, `ul`, `l`, `uc`, `st`, `c`,
  `b`, `s` and the arrays `l[n]`, `f[n]`, `uc[n]`, `c[n]`. `us` is never used. No line uses `;` as a comment.
- **Booleans** are true when their first non-space letter is `T` (any case), as in `b UseBackPalette = T`.
  Anything else is read as a number (`booleanToLong` `0x00649af0`).
- **Numbers** are hexadecimal when they hold `0x`, otherwise read with `atol` (`textToLong` `0x006494b0`).
- **Names may hold a colon** (`uc[2] Component:0 = ...`).

## What it is good for

- The FST and PAK layouts: a second reading that agrees with the exe.
- `docs/FILE_FORMATS.md` as a quick overview, with the corrections above.
- Nothing else: the LZ decoder, the storage types and the FIT rules have to come from the exe, and are ported from
  it (MC1-24 for FST and LZ, `docs/fastfile.md`; PAK with `PacketFile`, later).

## How this was checked

The exe's functions were read in `analysis-output/decomp/`. The archives were scanned with throwaway scripts: one
ran MCG-NG's `lzDecompress` on the packed FST entries; one decoded every packed entry with a decoder written from
`LZDecomp`'s code and compared the sizes with the FST table; and one read every FIT file. Those scripts are not
kept. MC1-24's port of `LZDecomp` is checked byte for byte against the original running in Unicorn, on every
entry (`docs/fastfile.md`).
