# Fonts: the bitmap fonts and the line font

The game draws text two ways: **bitmap fonts** (`data\fonts\*.FNT`, 30 of them in `MISC.FST`), drawn by the VFX
library's `VFX_character_draw` and `VFX_string_draw` (the interface's `aFont` reaches them), and **the line font**
(`data\fonts\font.bin`), letters made of lines, drawn by `Font` (`Engine/font.cpp`) through `VFX_line_draw`. This is
how the original does them (`MCX.EXE` 2.99.7.2601) and how the port does (`src/Vfx/vfxa.cpp`,
`src/Engine/font.cpp`, MC1-29). `fontPath` (`0x007aaeec`) is `data\fonts\` from `system.cfg`.

## The bitmap fonts (.FNT)

| Offset | What |
|---|---|
| `+0x00` | `"1."` and two zeros (version) |
| `+0x04` | the count of offsets that follow (`char_count`): 280, 770 or 140 |
| `+0x08` | the height of every character, in rows (`char_height`): 6 to 12 |
| `+0x0c` | 10, 0, 31 or 254 (`font_background`; nothing reads it) |
| `+0x10` | the offsets, one 32-bit number for each character, from the font's start |

At each offset a character: its width (32 bits), then `width × height` bytes, row after row, each a palette index.
The fonts: `BLKFNT`, `BLUE`, `GREEN`, `GRYFNT`, `RED`, `WHITE`, `YELLOW` (8 rows) and their `10` versions (10 rows),
and `BLKFNT12`, `GRYFNT12`, `WHITE12` (12 rows) have 280 offsets; `LBLACK`, `LBLUE`, `LRED`, `LWHITE` (6 rows, many
characters of width 0) have 770; `BLUE12`, `GREEN12`, `RED12`, `YELLOW12`, `DIM`, `DIM10` and `DIM12` have only
**140**; `YELLDRP` and `BLUEDRP` (8 rows) have 280. `DIM` has 7 rows.

The routines always read 256 offsets. In a font of 140, characters 140 to 255 take their "offsets" from the first
characters' pixels: mostly `0xffffffff` (in 32 bits the byte before the font), or a width read as an offset. In the
original those characters draw garbage from whatever memory is there; English text never uses them.

**FIX (A) (MC1-31):** what lies outside the font can't match the original anyway (the memory there differs), so the
port keeps to the font's data: its head, its table, and the pixels of the characters the table holds (where those
end is worked out from them). A character in the table whose pixels lie in the data is drawn as the original does
(every character of every shipped font). A character past the table, or whose pixels would run past the data, is
never drawn; its width (what `VFX_character_width` returns, and how far `VFX_character_draw` steps) is the number
its offset finds inside the data, or 0 when the offset lands outside it. `test_vfx_font_bounds.cpp` checks every
character number of a 140-offset font, and some far out, with the font in an allocation of exactly its size, under
the address sanitizer too; the differential test draws each font's own characters.

- **`VFX_font_height(font)`** (`0x00771488`): `+0x08`.
- **`VFX_character_width(font, c)`** (`0x0077149b`): the character's width.
- **`VFX_character_draw(pane, x, y, font, c, table)`** (`0x007714bb`): the character with its top left at `(x, y)`
  in the pane. The window and pane checks are VFX's own (`vfx.md`: -1 for a window of no width or height, -2 for an
  empty pane). The character is cut on the right, then the left, then the bottom, then the top. Without a table
  every pixel is copied, 0 included (so a character is a solid block of its background color); with one, each pixel
  is looked up in the 256-byte table, and an entry of 255 leaves the pixel alone (transparent). **It returns the
  character's width whether any of it was drawn or not**, so a string keeps its spacing past the pane's edge; a
  character of width 0 returns 0.
- **`VFX_string_draw(pane, x, y, font, text, table)`** (`0x0077164e`): each character at `x`, then `x` moved on by
  what `VFX_character_draw` returned. Returns the last character's result. It draws the first byte before checking
  for the end, so **an empty string draws character 0** (kept). The original then reads on past the string's end,
  drawing whatever follows until a zero; the port stops (FIX (bug), MC1-31, checked under the address sanitizer
  with the string in an allocation of one byte).

FIX (bug): a font of no rows, or a character of negative width, draws nothing; the original would count its rows
down from 0 through 2^32. No shipped font has either.

## The line font (font.bin)

A run of letters, each:

| Bytes | What |
|---|---|
| 1 | its code (0 ends the file) |
| 1 | its width |
| 1 | its height |
| 5 each | its strokes: a type, then four numbers; a type of 0 ends the letter (one byte) |

Stroke type 1 is a line from `(a, b)` to `(c, d)` in the letter's units; type 2 (none in the shipped file) is a line
between points in 256ths of the letter's width and height. The shipped `font.bin` has 255 letters and 887 strokes
(type 1 only): the printable ASCII letters, the ones from 127 to 254, and 31 fillers with the code 255.

`Font` (`0x420` bytes): `+0x00` x, `+0x04` y (where the next letter goes), `+0x08` the color, `+0x0c` the tallest
letter's height (a byte), `+0x10` the scale (a float), `+0x14` 0, `+0x18` whether to scale, `+0x1c` the file (from
`systemHeap`), `+0x20` each letter's place in it once found (256 pointers, -1 until looked up).

- **`init(name)`** (`0x00646960`): x and y 0, the color 15, the scale 2 and on, every letter -1; reads
  `<fontPath><name>.bin` whole; the height is the tallest letter's, leaving out the code-255 fillers. It clears the
  old file's pointer before freeing it, so a second `init` keeps the first file's memory taken (kept). A file that
  isn't there returns `File::open`'s error and leaves no file.
- **`find(c)`** (`0x00646a70`): the letter's place, walked to from the file's start and kept; null when the file
  hasn't it or there is no file; letter 0 is never found. **`findLetter(c)`** (`0x00646ad0`): a small letter the
  file hasn't is found as its capital (the shipped file has them all).
- **`printWidth(c)`** (`0x00646b00`): its width, scaled: `floor(width × scale)` through the C runtime's `_ftol`, then
  **cut to 16 bits** (a scale of 300 makes a width of 255 wrap negative). `printWidth(text, multiline)`
  (`0x00646b60`): the sum; with `multiline`, the widest line's.
- **`print(c, pane)`** (`0x00646c30`): each stroke drawn with `VFX_line_draw` in the color, at `(x, y)` plus its
  scaled points (each scaled and cut to 16 bits on its own). Returns the scaled width; x isn't moved.
- **`print(text, color, pane)`** (`0x00646e30`), `print(x, y, text, color, pane)` (`0x00646e70`),
  `printToNewline` (`0x00646ea0`, `0x00646ef0`, which stop at a newline and return how many letters): x moves on by
  each letter's width; a color of -1 keeps the last one. `print` draws a newline as a letter (there is none: nothing,
  and x doesn't move). The ones that take x and y do nothing without a pane; the others need one.

## The tests

- `test_vfx_fonts.py` (`diff_vfx_fonts`): every character of the 30 fonts (13,736 draws) drawn whole on random
  pixels, plain and translated; 60,000 characters and 15,000 strings (empty ones included) at random places across
  random panes' edges, empty panes, single pixels and windows of no width or height; every result and the window
  after each call. 11 s.
- `test_font.py` (`diff_font`): `font.bin` loaded; every letter found, measured and drawn at 11 scales (2, 1, 0.5,
  1.7, 3.3, 0.25, 0, -1.5, 300, 10^10, NaN) and without scaling; 6,000 random prints, prints to a newline and
  widths across random panes; the fields (each letter's place included) and the window after each call; a missing
  file. 14 s.

## The font elements and their functions (`src/Engine/font*`, `cfont*`, MC1-141)

Struct fields (the offset and what the header says the field holds):

### Font (`font.h`)

| Field | Offset | Meaning |
|---|---|---|
| `x` | +0x00 | where the next letter goes |
| `height` | +0x0c | the tallest letter's |
| `field14` | +0x14 | set to 0, never read |
| `scaled` | +0x18 | the sizes are multiplied by scale |
| `data` | +0x1c | the file, from systemHeap |
| `letters` | +0x20 | each letter's place in it once found; NOT_LOOKED_UP until then |

### FontElement (`cfont.h`)

| Field | Offset | Meaning |
|---|---|---|
| `at` | +0x10 | the text's top left, in screen pixels |
| `text` | +0x18 | not copied: the caller's string must live until the list is drawn |

Functions not named above:

- `Font::init` (0x00646960): <fontPath><fontName>.bin read whole. The scale starts at 2 and on. Quirk (kept): the old file's pointer is cleared before it is freed, so a second init keeps the first file's memory taken.
- `Font::find` (0x00646a70): The letter's place in the file (its code, width, height, then its strokes), kept once found; null when the file hasn't it, or none is loaded.
- `Font::findLetter` (0x00646ad0): A small letter the file hasn't is drawn as its capital.
- `Font::printWidth` (0x00646b60): The text's width; with `multiline`, its widest line's.
- `Font::getHeight` (0x00646bf0): The tallest letter's height, letters with the code 255 left out.
- `Font::print` (0x00646c30): The letter at (x, y) in the color, stroke by stroke: type 1, a line between two points in the letter's own units (scaled); type 2, between two points in 256ths of its width and height; others, nothing. Returns its width (0 when the font hasn't it); x isn't moved.
- `Font::print` (0x00646e30): The text from x on, x moved past each letter; the color changed unless newColor is -1. A newline is a letter like any other (none in the font: nothing drawn).
- `Font::printToNewline` (0x00646ea0): As print, up to the end or a newline; returns how many letters.
- `FontElement::draw` (0x006448b0): With a font and a text: writeString into globalPane at the place (truncated toward zero), no width limit.
