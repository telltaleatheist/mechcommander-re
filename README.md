# MechCommander Gold Rebuild

**Website:** [reverse-engineered.com](https://reverse-engineered.com/), with the other BattleTech games (and this one's downloads, once it's playable).

A rebuild of MechCommander Gold (MechCommander, 1998, with the Desperate Measures campaign, 1999) that runs natively on
modern Windows, macOS and Linux, from your own copy of the game.

**Status: research.** Nothing playable yet: the program starts as the original does, opens its window and can show
one of the game's pictures with its colors (`mcg --game <your copy> --show-gif 'data\palette\palettex.gif'`), and
play its sounds and music (`mcg --game <your copy> --sound --play-sample 3 --play-music 21`) and its movies
(`mcg --game <your copy> --sound --play-movie 'data\movies\opvid1.smk'`).

The method is the same as the [MechWarrior 3 rebuild](https://github.com/telltaleatheist/mech3-re): the original
program is decompiled and ported function by function into C++, each function checked against the original running
in an emulator, with a thin SDL3 layer standing in for DirectX and Windows. The game plays as the original did; fixes
for modern systems and clear bugs are listed, and anything new is optional and off by default.

No game files are included or ever will be: the rebuild reads them from your own copy.

## Building

See [docs/building.md](docs/building.md). In short, with CMake, a C++20 compiler and SDL 3:

```
git clone --recurse-submodules https://github.com/telltaleatheist/mechcommander-re.git
cmake -S mechcommander-re -B build -G Ninja
cmake --build build
ctest --test-dir build
```

## License

The code is MIT licensed (see `LICENSE`). MechCommander is a trademark of its owners; this project is not affiliated
with them.
