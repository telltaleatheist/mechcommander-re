# MechCommander Gold Rebuild

A rebuild of MechCommander Gold (MechCommander, 1998, with the Desperate Measures campaign, 1999) that runs natively on
modern Windows, macOS and Linux, from your own copy of the game.

**Status: research.** Nothing playable yet.

The method is the same as the [MechWarrior 3 rebuild](https://github.com/telltaleatheist/mech3-re): the original
program is decompiled and ported function by function into C++, each function checked against the original running
in an emulator, with a thin SDL3 layer standing in for DirectX and Windows. The game plays as the original did; fixes
for modern systems and clear bugs are listed, and anything new is optional and off by default.

No game files are included or ever will be: the rebuild reads them from your own copy.

## License

The code is MIT licensed (see `LICENSE`). MechCommander is a trademark of its owners; this project is not affiliated
with them.
