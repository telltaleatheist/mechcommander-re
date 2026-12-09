# FIT files (.fit)

The game's settings, missions, objects and art lists are text files the code calls **FIT files** (`FitIniFile`, the
original's `L:\mcx\Lib\Inifile.cpp`): typed `name=value` lines in named blocks. `windows.fit` (the screens' layout) is
loose in the install; the other 774 are in the archives (9 in `ART.FST`, 11 in `MISC.FST`, 681 in `MISSION.FST`,
73 in `TERRAIN.FST`). This is how the original reads and writes them (`MCX.EXE` 2.99.7.2601) and how the port does
(`src/Lib/Inifile.cpp`, MC1-25). A `FitIniFile` is a `File` (`docs/fastfile.md`), so it reads from disk or an
archive the same way.

## The format

```
FITini
[Info]
l Version=3
st Name="Davion Guard"
f[3] Position=1.5, 2.0,
  3.25
b TacHidden=TRUE
FITend
```

- The first line holds `FITini` within its first 11 bytes, or the file isn't a FIT file (`0xfada0004`). Writing
  puts `FITini \r\n` first and `FITend \r\n` last; reading never looks for `FITend`.
- A line starting `[` opens a block, named up to `]` (a name with no `]` on its line is `0xfada000a`). A block's
  lines run to the next block's `[` line. Names are kept in 0x34 bytes each.
- A value line is `<type> <name>=<value>`, spaces allowed before the `=`. The types: `f` float, `l` long, `s` short,
  `c` char, `ul`, `us` and `uc` unsigned, `b` boolean, `st` string (in `"`). An array is `<type>[<count>] <name>=`
  then the values, parted by spaces, tabs or commas, going on over the next lines if they don't fit on one. A `/`
  where a value would start ends the line (a comment); `//` comments after a block's name are common.
- Numbers: decimal, or hex after a `0x`. Booleans: anything starting `T` or `t` is 1, anything else is read as a
  number, so `FALSE` (and `yes`) is 0.

## Reading

- `open` (`0x00649ed0`) reads the header, counts the blocks, then reads each block's name and where its lines start
  into a table (`afterOpen` `0x00649250`). A child `FitIniFile` on part of another file (`0x00649f10`) is always
  read whole into memory, whatever the caller asks.
- `seekBlock(name)` (`0x00649f70`) finds a block by its exact name (case counts) and makes it current; `0xfada0000`
  when there's none.
- `readIdFloat`, `readIdLong` and the rest (`0x0064a050` to `0x0064a8a0`) look through the current block's lines for
  `<type> <name>` in any case, then spaces and `=`, and give the value after it. A name not there is `0xfada0009`
  and a value of 0. `readIdString` (`0x0064aa30`) copies the text between the first two `"`;
  `getIdStringLength` (`0x0064ab50`) gives its length plus 1.
- The array readers (`0x0064ac70` to `0x0064b760`) and `getId...ArrayElements` (`0x0064b930` to `0x0064bed0`) find
  the line by `<type>[` and `] <name>` anywhere in it. A count of more than 9 characters is `0xfada000e`; more
  values than the caller's room is `0xfada000d`; fewer values than the count, `0xfada000b`.

### Quirks (all kept)

- **A key on the file's last line isn't found.** The search stops once the file's position reaches the block's end,
  and reading the file's last line puts it there, so the test for "found" fails even when that line matched. Files
  end with `FITend`, so this only bites a file cut short.
- **A block header on the last line isn't counted** (`findNextBlockStart` `0x006490f0` stops at the end of the file).
- **Array lines are found by pieces.** `c[` is found inside `uc[`, and `] Pos` is found in `] Position`, so a
  shorter name can pick up a longer name's line when it comes first in the block.
- **Hex is found anywhere:** `12x0x10` reads as 0x10. The hex reader stops at the first character that isn't a hex
  digit, and its shifts wrap at 32 as x86's do, so a ninth digit from the right is added in at the bottom again.
- **Numbers wrap:** `99999999999` reads as the 32-bit wrap of it, as Visual C++ 6's `atol` gives, not clamped.
  Floats are read by the C library's `atof` of the time: digits, a point, digits, and an exponent after `e` or `d`.
- **Zero comes back positive.** A value that reads as 0 is passed through the unfinished `mathTo...` helpers, which
  return 0, so `-0.0` is read as `0.0`.
- **Strings.** `readIdString` looks for the first `"` past the `=` without stopping at the line's end, and then for
  the second the same way. A string broken over two lines (`desc.fit`, `[Desc331]`) or missing its opening quote
  (`desc.fit`, `[Desc480]` reads `ACE"`) makes the original read on through whatever was left on its stack. The
  port stops at the line's end (FIX (bug)): for the broken line it gives the same text the game shows (the part on
  the first line, where the original's copy has its first end); for `[Desc480]`, the rest of the line after its one
  `"`.
  A value with no `"` at all (`st name = text`) gives `0xfada0003` in both (the original, with a long text after the next
  `"` it finds in memory, fills the room; MC1-213, `test_fit_write.py`).

## Writing

`create` (`0x00649f40`) writes `FITini`; `writeBlock` (`0x0064bfc0`) writes `\r\n[<name>]\r\n`; the writers
(`0x0064c010` to `0x0064c640`) write one line each: `f <name>=%f`, `b <name>=TRUE` or `FALSE`, `l`, `s`, `c`, `us` and
`uc` as decimals, `ul <name>=%d` (so values over 2^31 are written negative, and read back right),
`st <name>="<text>"`, and the arrays as `<type>[<count>] <name>=` with each value and a comma (the floats as
`%.2f`). `close` writes `FITend`.

**The floats are written as Visual C++ 6's `printf` writes them,** which the port copies (`crtFixed`): the number's
first 17 significant digits, then rounded half up on those digits, so 123456.7890625 is written `123456.789063`
(today's libraries round the exact value to even, `...062`) and 1e30 as `1000000015047466200000000000000.000000`. A
negative zero is written `0.000000`, with no sign. Infinity and NaN go through the same rounding as the digits
"1#INF", "1#IND" (the x87's indefinite, negative) and "1#QNAN": `1.#INF00`, `-1.#IND00`, `1.#QNAN0`
(`src/crt/fixed.h`, shared with ABL's `concat`).

The conversions under the writers: `floatToText` (`0x00649bc0`) writes `%f4`, the number followed by a `4`. `longToTextHex` and the other `...Hex` write `0x%x`.

## The port, and its checks

`src/Lib/Inifile.cpp` ports the class field for field. The C library calls the original makes are written out to
answer as Visual C++ 6's do (`atol` wrapping, `atof`'s forms, `strnicmp`, `%f`), so a value reads and writes the
same on every platform (FIX (A)).

- `test_fit_all.py`: all 775 FIT files through both sides, from disk and through the archives: open, every block's
  name and offset, `seekBlock` on each, and every value line read by its own reader and another type's, in its case
  and in capitals; arrays at their count, one less and 512; strings and their lengths into 256 and 4 bytes; a
  missing name of each type and a missing block; a child `FitIniFile`. 107,258 keys, about fifteen minutes.
- `test_fit_write.py`: a file written by every writer (edges, negatives, tiny and huge floats) the same bytes on
  both sides and read back; the text conversions over 34 texts; the `...ToText` functions at five buffer sizes;
  `getNextWord` and `copyString`.

## The FIT reader's functions and fields (`src/Lib/Inifile.*`, MC1-141)

Struct fields (the offset and what the header says the field holds):

### Block (`Inifile.h`)

| Field | Offset | Meaning |
|---|---|---|
| `currentBlockSize` | +0x5c | (to the next block's lines, so with its "[name]" line) |

Functions not named above:

- `FitIniFile::findNextBlockStart` (0x006490f0): Lines up to the next one starting '['; FIT_NO_MORE_BLOCKS when that leaves the file at its end, even when the last line was a block's.
- `FitIniFile::getNextWord` (0x006491a0): The next word of a value list (words part at ' ', '\t' and ','); FIT_END_OF_LINE at the line's end or a '/'.
- `FitIniFile::afterOpen` (0x00649250): A new file gets its "FITini" line. An existing one must have it in its first 11 bytes; then each "[name]" line is a block, its lines starting after it.
- `FitIniFile::booleanToLong` (0x00649af0): 1 for anything starting 'T' or 't' (after spaces), else the text as a number: "FALSE" is 0, and so is "yes".
- `FitIniFile::floatToText` (0x00649bc0): "%f4": the number with a '4' after it.
- `FitIniFile::open` (0x00649f10): Always read whole into memory (numChild -1), whatever the caller asks.
- `FitIniFile::create` (0x00649f40): File::create calls the virtual open, this class's, which writes the header.
- `FitIniFile::seekBlock` (0x00649f70): The block by its exact name (case counts), and the file at its first line.
- `FitIniFile::copyString` (0x0064a9d0): The text between the first two '"'; FIT_TOO_LONG when it fills bufLen.
- `FitIniFile::getIdStringLength` (0x0064ab50): The string's length plus 1 (room for its end).
- `FitIniFile::writeIdULong` (0x0064c1f0): As a signed number: past 0x7fffffff it is written negative.
