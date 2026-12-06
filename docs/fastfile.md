# The packed data files (FastFiles)

Almost all of the game's data, the art, missions, sprites and terrain, ships in five `.fst` archives the code calls
**FastFiles**. A file the game asks for by name (`data\missions\...`) is read from disk when it is there and from an
archive when it is not. This is how the original does it (`MCX.EXE` 2.99.7.2601) and how the port does it
(`src/Lib/`, MC1-24).

## The archives on the disc

| Archive | Entries | Packed | Stored | Size in the archive | Unpacked |
|---|--:|--:|--:|--:|--:|
| `ART.FST` | 1,651 | 1,651 | 0 | 2,870,343 | 13,064,025 |
| `MISC.FST` | 64 | 62 | 2 | 247,692 | 847,410 |
| `MISSION.FST` | 2,144 | 2,142 | 2 | 4,099,908 | 13,371,880 |
| `SHAPES.FST` | 123 | 74 | 49 | 1,912,768 | 2,690,023 |
| `TERRAIN.FST` | 766 | 765 | 1 | 16,254,464 | 64,265,072 |
| **5** | **4,748** | **4,694** | **54** | | **94,238,410** |

The installer copies them from the disc unchanged (`docs/game-files.md`). No name appears in two archives or twice
in one, and the install has no loose file with an entry's name, so every data file the game opens comes from an
archive.

## The format

An archive is a count, a table and the files' bytes. All numbers are little-endian 32-bit.

| Offset | Size | What |
|---|---|---|
| 0 | 4 | the number of entries |
| 4 | 262 × count | the table: one entry per file, below |
| after the table | | the files, each where its entry says |

| Entry offset | Size | What |
|---|---|---|
| +0x00 | 4 | where the file starts, from the archive's start |
| +0x04 | 4 | its size in the archive |
| +0x08 | 4 | its size unpacked |
| +0x0c | 250 | its name, zero-terminated: the path the game asks for, `data\art\ACCESS00.tga` |

An entry is **packed** when its two sizes differ (`FastFile::readFast` `0x006450f0`), and stored as it is when they
are equal. None on the disc is larger packed than unpacked, and none is empty.

### The compression: LZW

`LZDecomp` (`0x0064cc80`, `lib\lzdecomp.cpp`, written in assembly) is LZW with variable-width codes:

- **Codes are read least significant bit first:** a little-endian dword at the current byte, shifted right by the
  bit offset (0 to 7), masked to the current width. The byte pointer then moves on by whole bytes and the offset
  keeps the rest.
- **Widths run from 9 bits to 12.** Codes 0 to 255 are bytes; **256 clears** the table, **257 ends** the stream;
  the first code defined is 258. Each code read (but the one after a clear) defines the next free code as the
  previous string plus the first byte of this one. When the next free code reaches 512, 1024 or 2048, the width
  grows by a bit; at 12 bits it stays.
- **After a clear** the next code is a byte, written as it is, defining nothing. Every stream on the disc starts
  with a clear.
- **A code not yet defined** (the one being defined now) is the previous string plus its own first byte, LZW's
  usual special case. The disc's streams use it 368,568 times.
- **The table holds 3 bytes per code:** the code before (16 bits) and the last byte. A string is built backwards by
  following codes down to a byte, on the machine stack in the original. The table is never cleared between calls,
  only overwritten.
- **The stream ends at code 257, or 3 bytes before the input's end**, whichever comes first: a code is only read
  while the current byte is at most the input's length less 3. 4,006 of the 4,694 streams on the disc end that
  way, their end code unread in those last bytes. Nothing is lost: their last real code always starts before that
  point. The other 688 end on code 257.
- **The last code's dword ends one byte past the input.** That byte never reaches a code: 7 bits of shift and 12
  of code use 3 bytes at most.
- **It returns the number of bytes written,** with no limit on the output. (The port takes the output's room and
  stops there: FIX (A), below.)

The game's packer cleared the table every time it filled: no stream defines a code past 4,095.

## How the game opens a file

1. **At startup** `systemInit` (`0x007590d0`) counts the `*.fst` files in the current folder, allocates that many
   slots and registers each with `FastFileInit` (`0x00644bd0`), in the order the folder lists them. An archive that
   fails to open stays in its slot uncounted, and the next one overwrites it.
2. **`File::open`** (`0x00645480`) first opens the name on disk. Only when that fails does it ask `FastFileFind`
   (`0x00644cc0`), which tries each registered archive in turn: the first holding the name, case ignored, wins. The
   whole entry is then read into memory (unpacked if packed), the archive's entry is let go, and the `File` reads
   from memory from then on. A file opened from an archive costs its whole size in memory at once.
3. A name on disk that is a folder doesn't open as a file, so the archives are searched as if it weren't there.
4. Opening with `CREATE` makes the file on disk and returns at once, without the rest of the setup (`File::create`
   is the usual way to make one).

So a loose file in the game's folder, at the path an archive entry has, replaces that entry: the way to change the
game's data without touching the archives.

## The original's quirks, kept

- **`FastFile::open` doesn't check that the archive opened.** It seeks and reads on the bad handle, and returns the
  read's error (6, an invalid handle), with the position left at 3.
- **The count is read into place:** an archive shorter than 4 bytes leaves part of the count at 0, and a short
  table reads as zeros.
- **`seekFast` bounds the position by the entry's size in the archive, not its unpacked size.** A `from` other than
  0, 1 or 2 seeks to 0.
- **`readFast` never moves the entry's position;** only `seekFast` does.
- **A packed entry is read whole** whatever size is asked, and from the entry's position too, so it makes sense
  only from 0. It returns its unpacked size, or 0 when the stream gives another.
- **The packet buffer** starts at 512,000 bytes and grows for a packed entry larger than that. On the disc none is: the largest is 224,281 bytes.
- **A file in memory seeking from its current place** (`File::seek` with 1) adds to the global `newPosition`, the
  last position any `File::seek` gave, not to its own. After a read, that's not where the file is.
- **A file opened writable reads its length from disk every time,** even one that came from an archive and has no
  handle: its length is then `0xffffffff`, so no seek on it is ever past its end.
- **`File::read` of a file in memory doesn't check its end.**
- **`FastFileFini` closes every slot,** an empty one through a null pointer.

## The port

| File | What |
|---|---|
| `src/Lib/lzdecomp.*` | `LZDecomp`, with its globals in `lzState` |
| `src/Lib/ffile.*` | `FastFile`: `open`, `close`, `openFast`, `closeFast`, `seekFast`, `readFast`, `tellFast`, `sizeFast`, `lzSizeFast`; the packet buffer |
| `src/Lib/fastfile.cpp` | `FastFileInit`, `FastFileFini`, `FastFileFind` and the list of archives |
| `src/Lib/File.*` | `File`: `open` by name, `close`, `read`, `seek`, `getLength`, `fileSize`, `isOpen`, `eof` |
| `src/Lib/win32file.*` | FIX (A): the Win32 file calls over the C library's files, with Windows' results |

Its differences from the original (`docs/fixes.md`):

- **FIX (A):** the Win32 file calls run on the C library's files, giving the results Windows gives (a folder
  doesn't open, a seek before the start fails with error 131, a short read is not an error). Names take `\` or
  `/`. A child list of no entries still gets a block, as the CRT's `malloc(0)` gives one.
- **FIX (A):** `LZDecomp` takes the room its output has and writes no further, returning the room + 1 when the
  stream gives more, so a caller checking the size it expects sees another, as it would in the original (which
  writes on past the buffer). `readFast` gives it the entry's unpacked size, `PacketFile::readPacket` the packet's;
  a damaged archive whose stream unpacks to more than its table says can't write past the buffer.
- **FIX (bug), never reached by the disc's data:** `LZDecomp` stops at a damaged stream's loop instead of running
  down the stack, and doesn't define codes past the table's end; `File::read` reads zeros past a file in memory's
  end instead of the heap's bytes; `FastFileFini` skips an empty slot.

Not ported yet: the startup's registration (`systemInit`, with the rest of startup) and the file traffic log
(`File::logFileTraffic`). The files' memory comes from `systemHeap`, as the original's (`docs/heaps.md`, "The files'
memory"). **Open:** the disc's names and Windows' folders ignore case; on Linux a loose file must
match an entry's case exactly to replace it (archive names are matched with case ignored, as in the original).

## Writing them: mcgpak

The original has no FastFile writer (the archives were made by a tool that didn't ship). `tools/mcgpak` (MC1-86,
its own README for modders) writes them: the count, the table and the files' bytes in the table's order, each
packed with the game's own `LZCompress` (`docs/packetfile.md`) when its index says so, or when that is smaller
(`auto`). An entry whose packed form comes out exactly its own size is stored instead: the reader would take it as
stored. Names are written zero-padded to their 250 bytes, so 249 characters at most.

**The original archives are reproduced byte for byte.** Unpacked and packed again with each entry's storage kept,
all five come out the same, and with every entry `auto` as well: the original tool packed exactly the entries that
came out smaller, with the same packer the game uses for its saved games, in the table's order.

Before handing an archive to the port's readers, the tool checks it: the count's table fits in the file, every
entry's bytes lie after the table and within the file, its name ends within its 250 bytes, and its unpacked size
is at most 256 MB. The readers themselves trust all of these (the original's do too); a damaged archive is refused
with what is wrong instead.

## The tests

Each checks the port against the original running in the emulator (`docs/testing.md`), the original reading the same
files through stand-ins for the Win32 calls and the heaps (`tests/differential/winfiles.py`).

| Test | What |
|---|---|
| `diff_lzdecomp` | 257 streams: every 20th packed entry of each archive, the largest of each, and made streams (no clear first, shorter than 3 bytes, cut short, no end code, a full table cleared, a literal of 256 or more). The output, the bytes after it, and the globals with the whole code table after every call. |
| `diff_fastfile` | `MISC.FST` and `SHAPES.FST` opened and their tables compared, then 6,000 random calls with good and bad indexes, names in any case, seeks in and out of range; and 5 archives that fail (missing, a folder, empty, a cut table, half a count). |
| `diff_file_open` | Archives registered as at startup (one missing, one too many); `File::open` on a loose file shadowing an entry, an entry only in an archive, a name in neither, a folder, writable and `CREATE` opens; reads and seeks with `newPosition` after each; `FastFileFini`. |
| `diff_fastfile_all` | Every file in every archive, 4,748 files and 94 MB, read whole on both sides and compared byte for byte (about 3 minutes). |
| `diff_mcgpak_all` | Every archive in the install (and every `.pak`, `docs/packetfile.md`) unpacked and packed again by mcgpak, the same bytes; then packed with every entry's storage flipped, and each entry read through the original's `FastFile` in the emulator and the port's, both giving the unpacked file. |
| `mcgpak_*`, `lzdecomp_bounded_output` (`tests/test_mcgpak.cpp`, also under ASan) | Round trips, the index's order and storage, and damaged archives (cut short at every few bytes, random bytes, counts, offsets and sizes out of the file, unterminated or unsafe names, streams unpacking to another size), each refused with its reason and nothing read or written past a buffer; `LZDecomp` writing no further than its room. |

## The file layer's functions and structs (`src/Lib/` file code, MC1-141)

Struct fields (the offset and what the header says the field holds):

### File (`File.h`)

| Field | Offset | Meaning |
|---|---|---|
| `fileName` | +0x04 | a child shares its parent's |
| `handle` | +0x0c | a child shares its parent's |
| `fastFile` | +0x10 | set only while open reads the entry into fileImage |
| `fastFileHandle` | +0x14 | the entry's index in fastFile |
| `unknown20` | +0x20 | cleared by the constructor |
| `childTable` | +0x24 | the children, in systemHeap: each one's block there, 0 for none (heaps.md) |
| `parent` | +0x30 | a child file reads a part of its parent |
| `parentOffset` | +0x34 | where that part starts in the parent |
| `physicalLength` | +0x38 | the part's length |
| `inRAM` | +0x44 | the whole file is in fileImage |

### FastFileEntry (`ffile.h`)

| Field | Offset | Meaning |
|---|---|---|
| `offset` | +0x00 | where its bytes start in the archive |
| `size` | +0x04 | its size in the archive (packed, when it differs from realSize) |
| `realSize` | +0x08 | its size once unpacked |
| `name` | +0x0c | its path, as File::open is asked for it ("data\missions\...") |

### FastFile (`ffile.h`)

| Field | Offset | Meaning |
|---|---|---|
| `numFiles` | +0x00 | the archive's count, read into place |
| `handle` | +0x0c | (INVALID_HANDLE_VALUE in the original's constructor) |
| `length` | +0x10 | the archive's size |
| `logicalPosition` | +0x14 | where the archive's file pointer was left |

Functions not named above:

- `File::deleteFile` (0x00645ae0): Despite the name it only closes the file (the virtual close), and not a child; nothing is deleted from disk.
- `File::readString` (0x00645fc0): Bytes up to and with a zero; the count without it.
- `File::readLine` (0x006460e0): Up to the next '\r' (at most maxLength bytes), which becomes the string's end; the position moves past it, and past a '\n' after it. Returns the bytes taken with the '\r'. With no '\r' within maxLength, it still steps one byte more.
- `File::readLineEx` (0x00646290): Up to and with the next '\n' (at most maxLength bytes), kept in the string. Returns its length plus 1.
- `File::write` (0x00646410): Its position isn't moved on by what it writes.
- `File::writeString` (0x006466b0): Byte by byte, without its zero; the count, or -1.
- `File::writeLine` (0x00646720): As writeString, then "\r\n", which the count leaves out.
- `File::getLength` (0x00646860): A writable mode asks the disk each time, even for a file in RAM, whose handle is closed: 0xffffffff then.
- `fileOpenAlready` (0x00645360): Whether the file can't be opened: missing, or (on Windows) open elsewhere without sharing. FIX (A): the C library's files don't refuse a second open, so here it is whether it is missing.
- `FastFile::openFast` (0x00644f40): The first entry whose name matches, case ignored; it is marked in use at position 0. -1 when none does.
- `FastFile::seekFast` (0x00644fe0): The bounds are the entry's size in the archive, not its unpacked size. Any `from` other than 0, 1 or 2 seeks to 0.
- `FullPathFileName::init` (0x00644940): The three joined. A null extension is left off; the original measures it first, and faults (FIX (bug)).
- `8IDString` (0x00660050): Equal up to the first 0 both share, or on all 8 bytes (the 8th compared with no 0 after it).
