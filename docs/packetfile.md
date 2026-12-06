# Packet files (.pak)

A packet file is a numbered set of byte blocks ("packets") behind a table of offsets. The game keeps its sprites,
tiles, voices and a few other sets of data this way, and the save code can write them. This is how the original
does it (`L:\mcx\Lib\Packet.cpp`, `MCX.EXE` 2.99.7.2601) and how the port does it (`src/Lib/Packet.cpp`, MC1-25).
`PacketFile` is a `File` (`docs/fastfile.md` has how a file is opened), so a packet file can come from disk or from
a FastFile archive, and a child `File` can be opened on one packet.

## In the install

61 files, 412 MB, all loose on disk (none in the archives): 39 in `data/sound` (the pilots' and the crews' voices,
Betty), 16 in `data/sprites`, 4 in `data/tiles`, `data/art/ART.PAK` and `data/objects/OBJECT2.PAK`. They hold
34,672 packets: 5,113 stored as they are (type 0), 16,355 packed (type 2) and 13,204 empty (type 7). None is of
type 1, and none of the files has a checksum. Unpacked they come to 479 MB, the largest packet 6,134,245 bytes.

## The format

Numbers are little-endian 32-bit.

| Offset | Size | What |
|---|---|---|
| 0 | 4 | `0xfeedface`, or the file's checksum in its place (below) |
| 4 | 4 × count | the table: one entry per packet; the first entry's offset is also the table's end, so count = offset / 4 − 2 |
| after the table | | the packets, each where its entry says, to where the next one starts (the last, to the file's end) |

An entry is the packet's offset in its low 29 bits and its type in the top 3:

| Type | Name in the code | What the packet is |
|---|---|---|
| 0 | `STORAGE_RAW` | the bytes as they are |
| 1 | `STORAGE_FWF` | `readPacket` would read it as stored, but `seekPacket` refuses it first (`0xbadf000b`); nothing has one |
| 2 | `STORAGE_LZD` | its unpacked size (4 bytes), then the bytes packed with the archives' LZW (`docs/fastfile.md`) |
| 3 | `STORAGE_HF` | refused (a Huffman form never finished) |
| 7 | `STORAGE_NULL` | empty: a slot never written, its offset where the next packet starts |

**The checksum.** A file written with `reserve(count, 1)` has, in place of the magic, the sum of its bytes from
offset 4 (as unsigned bytes into a 32-bit sum). `afterOpen` (`0x0064d050`) checks it whenever the first long isn't
the magic, and a mismatch is `0xbadf0004`. `checkSumFile` (`0x0064cfb0`) reads the file's whole length starting at
offset 4, so its buffer's last 4 bytes are what the read left there; it sums only the first length − 4, so they
don't count.

## Reading

- `seekPacket(n)` (`0x0064d430`) makes packet `n` current: its offset (`packetBase`), its size in the file
  (`packetSize`, the 4 size bytes included for type 2), its type, and its unpacked size (read from the packet for
  type 2, 0 for type 7). It returns 0, `0xbadf0004` for a negative packet or one at offset 0, or `0xbadf000b`.
  Past the last packet it reads the entry as `0xffffffff` (type 7 at `0x1fffffff`); the type stays the last
  packet's, and for a packed one it reads the "unpacked size" at the file's end, which `readLong` there leaves
  unset in the original (the port gives 0).
- `readPacket(n, buffer)` (`0x0064d250`): the packet into the buffer, unpacked; it returns the bytes. `n` = −1 reads
  the current packet again. Packed packets are read into one shared buffer (`LZPacketBuffer` `0x007d8f98`, its size
  at `0x0078dfb0`), grown to the largest packet so far and never freed. A packet that unpacks to another size than
  its header says gives 0.
- `readPackedPacket(n, buffer)` (`0x0064d3a0`): the bytes as stored. For a packed packet it reads from after the
  size (`packetSize` bytes from there, so 4 past the packet's end) and returns 0.
- `readPacketOffset(n, &type)` (`0x0064d210`): the entry's offset and type. Without a table in memory (a file being
  written) every entry reads as `0xffffffff`.
- `++` and `--` (`0x0064d4e0`, `0x0064d500`) step to the next or the previous packet, held at the last and the first.
- A child `File` opened on a packet file with no size (`File::open(File*, size, -1)`) reads its current packet,
  unpacked, into memory (`docs/fastfile.md`).

## Writing

- `create` then `reserve(count, checksum)` (`0x0064d570`) write the header: the magic, then every entry marked
  empty at the table's end. A second `reserve` does nothing.
- `writePacket(n, buffer, size, type)` (`0x0064d620`) adds the packet at the file's end. Type 2 is packed; type 7
  means "pack it if that is smaller", else it is stored as type 0. Packing is checked by unpacking it again into the
  caller's buffer (the same bytes), and a mismatch stops the game (`Fatal(-1, " Holy Dogshit, Private Pyle ")`).
  The entries after `n` are marked empty at the new end: written to the file one by one when the table isn't in
  memory; in memory, all but the last, which `close` mends. It returns the bytes written, 0 for a packet out of
  range.
- `writePacket(n, buffer)` (`0x0064d980`) writes over packet `n` in place, at its size. A packed packet is refused
  (`0xbadf0005`). It writes at the position `seekPacket` left, and the whole size from the buffer.
- `close` (`0x0064d1f0`, `atClose` `0x0064ce80`) mends the empty entries (each points at the next written packet, or
  the end), writes the table, and the checksum when there is one.
- `insertPacket(n, buffer, size, type)` (`0x0064d7f0`) rewrites the whole file through `AF3456AF.788` in the current
  folder with the new packet in place of `n` (or added after the last), every other packet read and written again
  with its type, then copies it over the file. Nothing in the game calls it. Writing an empty packet again as
  type 7 packs it to one byte, which unpacks to another size: the check stops the game, so it works only on a file
  with no empty packet. Past the last packet the original reads one entry past its table for the last packet's size;
  the port grows the table with the count (FIX (bug)). The original copies the file's name into 252 bytes without a
  bound, and never frees its 64 KB work buffer; the port does both (FIX (bug)).

## The port, and its checks

`src/Lib/Packet.cpp` ports every function above, field for field (the layout in `docs/class-layouts.md`), with
`LZCompress` (`0x0064c920`, `src/Lib/lzcomp.cpp`) for writing. The packing needs room for up to 3 bytes past its
output (it writes 3 bytes at a time). An empty input packs to one byte, code 1 (this is the original's own output).

- `test_packetfile_all.py`: every packet of every `.pak` in the install, through both sides: open, then per
  packet `seekPacket`, `readPacket` and `readPackedPacket` (every byte), with the fields after each; every 50th also
  through `readPacket(-1)` and a child `File`; then the edges (−1, past the end, `++` and `--` at both ends), close,
  and the shared buffer's size. About ten minutes.
- `test_packetfile_write.py`: four files written on both sides (with and without a checksum, sparse, full), every
  type, empty and one-byte packets, out-of-range packets; the same bytes; read back; written in place;
  `insertPacket` over a packet; and (the port alone) `insertPacket` past the end.
- `test_lzcomp.py`: `LZCompress` against the original on 55 inputs (text, runs, random, the sizes around each code
  width), and each packed form unpacked again.
- `test_mcgpak_all.py` (MC1-86): every `.pak` (and `.fst`) unpacked and packed again by `tools/mcgpak`, which writes
  through `create`, `reserve`, `writePacket` and `close` above: the same bytes. Then packed with every packet's
  storage flipped (stored packed, packed stored), a checksum added to each file under 4 MB, and every packet read
  through the original's `seekPacket` and `readPacket` in the emulator and the port's, fields compared, both giving
  the unpacked file.

## Writing them: mcgpak

`tools/mcgpak` (its README is for modders) unpacks a packet file to numbered files and an index (each packet's
storage, `empty` for an empty slot, and whether the file has a checksum), and packs them back with the writers
above: `reserve(count, checksum)`, then `writePacket` with type 0, 2, or 7 for `auto`, skipping empty slots, which
`close` mends. The shipped files are reproduced byte for byte. With every packet `auto`, 44 of the 61 differ: the
original tools stored some packets that would have packed smaller (many sounds, 1,123 in `OBJECT2.PAK`), never the
other way. The game doesn't care which: every packet it reads goes through `readPacket` or a child `File`, both of
which unpack, and nothing calls `readPackedPacket`. None of the shipped files has a checksum; the saved games do
(`MissionLogisticsBridge::logisticsSaveGame` and `missionResultsStartingFitWriter` ask for one; `logisticsStartingFitWriter`
when its caller does, `logistics\misslog.cpp`).

Before reading, the tool checks the file: the magic or a correct checksum, a table end that is a multiple of 4
within the file, each packet's type 0, 2 or 7, its start after the table and its end (the next one's start) neither
before it nor past the file, a packed packet's 4-byte size there and at most 256 MB.

## The packet file's functions and the LZ codec (`src/Lib/Packet*`, `lz*`, MC1-141)

Struct fields (the offset and what the header says the field holds):

### PacketFile (`Packet.h`)

| Field | Offset | Meaning |
|---|---|---|
| `packetSize` | +0x54 | its bytes in the file (packed, with the 4-byte size, for type 2) |
| `packetBase` | +0x58 | its offset |
| `seekTable` | +0x64 | the table, in memory |

Functions not named above:

- `PacketFile::atClose` (0x0064ce80): A file open for writing: each entry still marked unwritten (top bits 111) gets the offset of the next written packet after it (or the end), so its size reads as 0; then the table goes back to the file, and the checksum.
- `PacketFile::checkSumFile` (0x0064cfb0): The sum of the bytes after the first 4 (it reads the whole length from 4, so the last 4 read past the end).
- `PacketFile::afterOpen` (0x0064d050): The magic (or a checksum in its place), the table's size, and the table into memory when the file is read.
- `PacketFile::create` (0x0064d1d0): File::create calls the virtual open, this class's, which runs afterOpen; then afterOpen runs again.
- `PacketFile::readPacketOffset` (0x0064d210): With no table in memory every entry reads as 0xffffffff: type 7 at 0x1fffffff. Past the end, 0xffffffff and no type.
- `PacketFile::readPacket` (0x0064d250): The packet's bytes, unpacked; the count, or 0 (also for type 7, and for a packed packet that unpacks to another size). -1 reads the current one.
- `PacketFile::readPackedPacket` (0x0064d3a0): A packed packet's bytes as stored (it reads packetSize bytes from after the 4-byte size, 4 past its end); returns 0 for those, the count for the others.
- `PacketFile::seekPacket` (0x0064d430): Makes the packet current: its offset, its size (to the next entry's offset, or the end of the file), its type, and its unpacked size. Type 1 is refused here, though readPacket would read it. 0, or an error.
- `PacketFile::reserve` (0x0064d570): A new file's header: the magic, the table's end, and every entry marked unwritten at that end.
- `PacketFile::writePacket` (0x0064d620): Appends the packet at the end of the file. Type 2 is packed; type 7 is packed when that is smaller, else stored as type 0; the packing is checked by unpacking it again, into the caller's buffer. The entries after it are marked unwritten at the new end, all but the last when the table is in memory (atClose mends them).
- `PacketFile::writePacket` (0x0064d980): Over an existing packet, at its size; 0, or an error. It writes at the file's position, which seekPacket left after the packet's start (and after the size of a packed one, which it refuses).
- `PacketFile::insertPacket` (0x0064d7f0): The whole file rewritten through "AF3456AF.788" in the current folder with the packet in place (or added at the end), then copied over it and reopened. Nothing in the game calls it.
- `LZDecomp` (0x0064cc80): Codes start at 9 bits and widen to 12; 0x100 clears the table and is followed by a literal, 0x101 ends the stream. The original builds each string backwards on the machine stack; here, in a buffer.
