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
