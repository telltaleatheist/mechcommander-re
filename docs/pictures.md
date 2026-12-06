# Pictures: the GIF, PCX and IFF readers and the screenshot writers (MC1-35)

`src/Vfx/vfx_pictures.cpp` (vfx.lib's readers) and `src/Engine/Writegif.cpp` (the screenshots). Tests:
`test_pictures.py` (`diff_pictures`) and `test_screenshots.py` (`diff_screenshots`).

## What the game uses

- **GIF:** `VFX_GIF_resolution` and `VFX_GIF_draw` have two callers: `aPort::init` (`0x0060c580`, a screen's
  picture) and `TacticalMap::setRevealedBitmap` (`0x007405f0`). Each reads the whole file into memory, asks its size,
  takes a decoder buffer of `0x502e` bytes (`malloc`) and draws into a pane. `VFX_GIF_palette` is never called. The
  game ships 46 GIFs: `data\palette\palettex.gif` in `MISC.FST` (640x400) and 45 in `data\art\ART.PAK`.
- **PCX and IFF:** nothing calls `VFX_PCX_*` or `VFX_ILBM_*`, and the game ships no such file. Preserved.
- **Screenshots:** `UpdateDisplay` (`0x0061e2e0`) names the next one `scrn%04d.tga` (`shotNum`, `0x007bbbc4`) and
  writes the screen through `writeTGA8Bit`. `Engine/Writegif.cpp` holds no GIF writer: both its routines write TGA.
  `writeTGA` (24-bit) is never called.

## The shared block

The readers share one block of the exe's data (`0x007a8645`): the row buffer (`0xd00` bytes), the IFF reader's
unpacked row (`0x600`, `0x007a9345`), the GIF decoder's code masks (9 bytes: `0, 1, 3, ... 0xff`, `0x007a9945`), its
interlace steps (`8, 8, 4, 2, 0`, `0x007a994e`) and starts (`0, 4, 2, 1, 0`, `0x007a9953`), then the pane the GIF
draws into (`0x007a9958`). A row longer than its buffer runs on into the next, as in the exe: a GIF wider than 3,328
pixels writes over the unpacked row, then (past 4,864) over the masks and the interlace tables, and decodes on with
them changed. The port keeps the block in one array laid out the same; **FIX (A):** past the tables (the pane
pointer and the exe's other data) nothing is written and 0 is read, and a row copied into the pane takes at most the
block's 4,883 bytes.

## GIF (`VFX_GIF_draw`, `0x00771c39`)

- **The header:** the descriptor is taken right after the global color table, so a GIF89a file with an extension
  block before its picture is misread (the game's files have none). Only the first picture is drawn. Returns the
  background color's index (byte 11).
- **The decoder's buffer** (the caller's `0x502e` bytes) holds its state and tables: the first `0x2e` bytes cleared,
  then the next code, the code at which the code size grows, the row's next pixel, the row, the bytes left in the
  data block, the bits read ahead and their count, the code size, the pixels left in the row, the width, the
  height, the interlace flag and pass (+0 to +0x2d); a code's bytes as they're found (4,096 at +0x2e), each code's
  first byte (+0x102e), its last byte (+0x202e) and the code before it (16 bits, +0x302e: 0xffff none, 0xfffe not
  yet a code).
- **LZW:** codes of more than 8 bits are read as 8 bits then the rest. A code not yet in the table takes the previous
  code plus its own first byte, whatever its number (no check that it is the next one). The code size grows when
  the next code reaches the limit, up to 12; past 4,096 codes (an encoder that lets the table run full) the
  decoder adds codes on past its tables, into the buffer's other parts and past its end. A first code after a
  clear that isn't in the table makes a code from "no code" (0xffff), whose first byte lies past the buffer.
- **Rows:** each row is copied with `VFX_line_to_pane` once `width` pixels are decoded; the row then goes 1 on
  (back to 0 past the last), or interlaced by the step tables (rows 0, 8, ...; 4, 12, ...; 2, 6, ...; 1, 3, ...).
  After the fourth pass the step is 0, so further rows all go to row 0. A picture of no width never copies a row.
- **A data block of length 0** isn't the end: the next byte is read as data and the count goes below 0, so the rest
  is read with no more block lengths.
- **The end code** skips the rest of the blocks and ends the draw. The code bits per pixel (`edx`) is always 8, so
  the decoder's path for 1-bit pictures (two pixels a byte) never runs; ported as it is.
- `VFX_GIF_palette` (`0x00771e52`): the global table, then the picture's own table over it, each byte `>> 2`.
  `VFX_GIF_resolution` (`0x00771eb3`): width `<< 16` | height of the picture.

## PCX (`VFX_PCX_*`, never called)

`VFX_PCX_draw` (`0x007719fb`): rows `ymax - ymin` (16 bits) plus one, each `bytesPerLine` (+0x42) bytes unpacked
from byte 0x80 on: a byte `0xc0 | n` then a color is n of it (n may be 0), any other byte is itself. A run past the
row's end goes into the buffer and is lost (the next row starts at the buffer's start). One plane only. Returns 0.
`VFX_PCX_palette` (`0x00771a7d`, file, size, palette): the file's last 768 bytes `>> 2`. `VFX_PCX_resolution`
(`0x00771aa8`): `(xmax - xmin + 1) << 16 | (ymax - ymin + 1)`, each in 16 bits.

## IFF (`VFX_ILBM_*`, never called)

- `find_ILBM_property` (`0x00771794`): from byte 12, zero bytes skipped, each chunk passed by the low 16 bits of its
  length. Never fails: it searches on until it finds the tag.
- `VFX_ILBM_draw` (`0x007717d6`): `FORM ILBM` is 8 bit planes; any other form (PBM) a byte a pixel. The width and
  rows are cut to the pane's. Masking 1 draws nothing (and returns what was on the stack; the port returns 0).
  Compression 1 is ByteRun1 into the unpacked row; any other value, none. Returns BMHD's transparent color's low
  byte. Quirks kept: a row's length is the width rounded to even, for planes too (a planar row holds 8 planes of
  `ceil(width / 16) * 2` bytes, so unpacked or read raw, a width that isn't a multiple of 16 takes the wrong bytes
  from the second row on); the number of planes in BMHD isn't read.
- `VFX_ILBM_palette` (`0x0077199d`): CMAP's first 768 bytes `>> 2` (whatever its length).
  `VFX_ILBM_resolution` (`0x007719ce`): BMHD's width `<< 16` | height.

## Screenshots (`Engine/Writegif.cpp`)

`writeTGA8Bit(name, pixels, width, height)` (`0x006b4fe0`): an 18-byte TGA head (color-mapped, 256 entries of 24
bits, top row first), `gamePalette`'s 256 colors as blue, green, red each `<< 2` (6 bits to 8, the low 2 bits 0), then
the pixels. `writeTGA` (`0x006b50d0`, never called): a 24-bit head and each pixel's color. Both write through
`File`, a byte at a time.

## Changes (FIX), all in docs/fixes.md

- **FIX (A), the readers take the file's size** (a last argument; `VFX_PCX_palette` had one). The original trusts
  the file's numbers and reads on past its end: a chunk it can't find, a truncated picture, a GIF with no end code.
  The port reads 0 past the end and ends the draw at the first row or code that starts past it (and, for IFF, at a
  missing chunk). A GIF whose code's bytes would run past the decoder's buffer ends there too; a byte past the
  buffer isn't written and reads 0. An IFF picture of width 0 draws nothing (the original's row copy runs through
  2^32 bytes).
- **FIX (A), the block's end** (above).
- **FIX (A), screenshots go in the player's write folder** (`Lib/writefolder.h`), not the game's; a palette of fewer
  than 256 colors reads 0 past them (the original reads what follows).

## The screenshot writer's functions (`src/Engine/Writegif.*`, MC1-141)

## The picture readers' comments (`src/Vfx/vfx_pictures.cpp`, MC1-141)

Functions not named above:

- `(the` (0x007a8645): 0x007a9945 (the GIF code masks, 9 bytes), 0x007a994e (the interlace steps, 5), 0x007a9953 (the interlace starts, 5): one block, as in the exe, so a row that overruns one runs into the next as there (docs/pictures.md).

## Tests

- `test_pictures.py`: every GIF the game ships through random panes, with its palette and size; then made-up GIF,
  PCX and IFF files, whole and broken. After each draw the window, the result, the GIF decoder's buffer and the
  block are compared. A memory hook watches every access the readers make: where the original reads or writes
  outside the file, its buffers and the window (only broken files), nothing is compared, and the port must end.
- `test_screenshots.py`: random pictures and palettes written by both; the files compared, the port's in the write
  folder.
