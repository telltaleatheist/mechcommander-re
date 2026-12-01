# Discoveries

Quirks, bugs and hidden mechanics of the original MechCommander Gold, in plain words for players.

## A hidden resolution setting

The game reads a `Resolution` line from `prefs.cfg` that the installer never writes and the menus never show.
`l Resolution = 1` asks for 800×600, `2` for 1024×768 and `3` for 1280×1024; without it the game runs at 640×480.
It stays at 256 colors. Found in the code (`docs/exe.md`, "Display"), not yet tried in play.

## Its working title was "Honor Bound"

The program's main source file is `honorb.cpp`, the mission-script commands start with `hb` (`hbPlayDigitalMusic`,
`hbSetMode`), and the default install folder in the code is `c:\Program Files\Honor Bound\`.

## Leftover CD-music code

The game has a routine to play music from CD-audio tracks, but nothing ever calls it. The music is the 40 WAV files
on the disc, so every copy has its full soundtrack.

## Loose files replace the packed ones

Nearly all of the game's data is packed into five `.fst` archives. Before looking in them, the game looks for the
file on disk, at the same path (`data\missions\...`): a file put there is read instead of the packed one. The
installed game has none, so it all comes from the archives, but it is a simple way to change a mission or a
setting without unpacking anything (`docs/fastfile.md`).

## A seek that loses its place

When the game reads a data file from an archive, it holds the whole file in memory. Asked to skip forward from where
it is, such a file skips from the last place any file was moved to, not from where it is. Code that reads a few
bytes and then skips on lands in the wrong place. Kept as it is, since what the game reads depends on it
(`docs/fastfile.md`).
