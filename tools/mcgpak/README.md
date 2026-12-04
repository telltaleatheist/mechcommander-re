# mcgpak

A small command-line tool for MechCommander Gold's data archives: the five FastFiles in the game's folder
(`ART.FST`, `MISC.FST`, `MISSION.FST`, `SHAPES.FST`, `TERRAIN.FST`) and the packet files under `data\` (`.pak`:
sounds, sprites, objects, art). It lists them, unpacks them to ordinary files, and packs files back into archives
the game reads. It reads and writes them with the rebuild's own code for the game's readers, so what it packs is
what the game expects.

It works on your own copy of the game. No game data comes with it.

## Building

It builds with the rest of the rebuild (`cmake --build build --target mcgpak`), on Windows, macOS and Linux.

## Using it

```
mcgpak list <archive>
mcgpak unpack <archive> <folder>
mcgpak pack <folder> <archive>
```

- **`list`** shows each entry: its size, its size in the archive, whether it is stored as it is or packed, and its
  name (a packet file's entries are numbered).
- **`unpack`** writes every entry to a file in the folder, which must be new or empty. A FastFile's entries keep
  their paths (`data\missions\Achilles.ABL` becomes `data/missions/Achilles.ABL` under the folder); a packet file's
  are numbered (`00000.bin`, `00001.bin`, ...). It also writes `mcgpak-index.txt`, which lists the entries in their
  order and how each was stored.
- **`pack`** turns the folder back into an archive. It checks what it wrote by reading it back the way the game
  does, and only then puts the archive in place; if anything goes wrong there is no archive, and the message says
  why.

Unpacking an archive and packing the folder again, unchanged, gives the same archive byte for byte. That holds for
every archive in the game.

## Changing the game's files: you may not need an archive

**The game reads a loose file before an archive's copy.** When it asks for `data\missions\Achilles.ABL`, it looks in
its folder first, and only when there is no such file does it look in the FastFiles. So a mod can ship just the
files it changes, at their paths under the game's folder, and leave the archives alone. Unpack an archive to find a
file's path, copy the file out, change it, and put it at that path.

Packet files have no such override: to change a sound or a sprite, unpack the `.pak`, change the `.bin` files, and
pack it again.

## The index

`mcgpak-index.txt` is plain text. Lines starting with `#` are comments.

A FastFile's index:

```
mcgpak fastfile
packed data\missions\Achilles.ABL
packed data\art\ACCESS00.tga
```

One line per entry, in the archive's order: how to store it, then its name as the game asks for it (with `\`).
`packed` packs it, `stored` keeps it as it is, and `auto` packs it only when that makes it smaller (the original
archives were all made that way). A file in the folder that the index doesn't name is added after the listed ones,
as `auto`, its name being its path under the folder. To add a file, just put it in the folder.

A packet file's index:

```
mcgpak packetfile
checksum no
packed 00000.bin
stored 00001.bin
empty
```

One line per packet, in order, as above, or `empty` alone for a slot with nothing in it. The game asks for packets
by their number, so keep the lines in order: a new packet goes at the end. `checksum yes` puts a checksum in place
of the file's usual first four bytes (the game's saved games have one; none of the shipped `.pak` files do).

The original tools stored some packets that would have packed smaller (many sounds). The game unpacks whatever it
reads, so either works; the index keeps the original's choice so that an unchanged packet stays the same.

Without an index, `pack` takes every file in the folder in name order: as a FastFile (with every file under the
folder), or as a packet file when the archive's name ends in `.pak` (only the folder's own files, not its
subfolders').

## Limits and checks

- A FastFile entry's name holds 249 characters at most.
- Two entries whose names differ only in case can't be in one FastFile (the game would only ever find the first).
- An archive that is damaged (cut short, a table that points outside the file, an entry that unpacks to another
  size than it says, a name that would land outside the folder) is refused with what is wrong, before anything is
  written.

The formats are described in the rebuild's `docs/fastfile.md` and `docs/packetfile.md`.

## License

MIT, as the rest of the rebuild.
