# MechCommander 2's source as a cross-check

Microsoft released MechCommander 2's source code in 2006. MC2 (2001) grew out of MechCommander's code, so many of
its systems are the same ones a few years on. This page says, file by file, how close MechCommander Gold's
`MCX.EXE` is to that source, so the port can use it as a reference. The exe stays the source of truth: MC2 shows
what the developers' code looked like later, not what MechCommander Gold does.

Reproduce the numbers with `tools/analysis/mc2_match.py` (it needs `.venv`, for capstone) and the structures with
`tools/analysis/cvtypes.py`:

```
.venv/bin/python -I tools/analysis/mc2_match.py <MC2's Source folder>                    # the table below
.venv/bin/python -I tools/analysis/mc2_match.py <MC2's Source folder> --detail mover.cpp  # one file, by function
python3 -I tools/analysis/cvtypes.py > docs/debug-types.h
```

The source compared is Microsoft's release as published on GitHub (`osgcc/mechcommander2`, with its `EULA.rtf`).

## Its license, and what that means here

MC2's source comes under the *Shared Source Limited Permissive License for use of MechCommander 2*:

- The code may be reproduced, changed and distributed (2A), keeping every copyright, patent, trademark and
  attribution notice (3D).
- **Source derived from it may only be distributed under that same license**, with a complete copy of it (3E).
  So nothing from MC2's source is copied into this project's code, which is MIT licensed. Where MC2 helps, the port
  is still written from the exe, and MC2 is named as the reference. If MC2's code ever needs to come in, it goes in
  a file of its own, under MC2's license, with its notices, and that is the owner's decision first.
- Its art may be used only non-commercially (3A). This project uses none of it.
- No rights to Microsoft's names or trademarks (3B).

This page and the tools hold only facts about MC2's source: file paths, function names, counts and layouts. No
code from it.

## How the files were matched

- **The exe's side.** `MCX.EXE` carries its debug information (docs/exe.md): 252 source files and 5,951 public
  functions. Each named function is placed in its own source file by the line-number tables: a function's first
  address is in its file's table, so a header's inline function compiled into another object still lands in the
  header. Static (file-local) functions have no public name and aren't counted, nor are compiler-made ones (vtables,
  deleting destructors) or templates.
- **MC2's side.** Function definitions are read from the file of the same name (any case), with comments and
  strings taken out, and a definition inside a class body is given its class's name, as the exe's names have it.
- **Same name:** MC2's file of the same name defines a function with the same qualified name (`Mover::update`).
- **Same calls:** for those, the named functions the exe's code calls directly (from the disassembly) are compared
  with what MC2's body calls. A function counts when it calls at least one named function and MC2's body calls 80%
  or more of them. Calls the compiler writes for the source aren't counted: float-to-int (`_ftol`), constructors,
  destructors and operators. Calls through vtables and function pointers aren't seen.
- **Strings:** of the MC2 file's string literals of 8 characters or more, how many are in the exe's bytes.

Name and calls together are a strong sign of the same code, not proof: a function can keep its name and calls and
still change inside. Use MC2 to read a function faster, then check it against the exe.

## The result in short

**116 of the exe's 252 source files have a file of the same name in MC2** (84 of them `.cpp`). Of the 2,923
named functions in them, **1,414 have the same qualified name in MC2's file**, and 41 more are in another MC2 file.
Of the 835 matched functions that call named functions, **454 call the same ones**. 925 of the 2,125 long string
literals in those MC2 files are in the exe.

**Close to MC2: read MC2 first, then check against the exe.**

- **ABL, the mission scripting language** (`abl*.cpp`, MC2's `MCLib/Abl*.cpp`): the scanner, parser, symbol
  tables, executor and debugger are nearly all there under the same names (`ablexec` 27 of 27, `ablscan` 23 of
  23, `ablsymt` 21 of 22, `abldbug` 41 of 55), and most call the same functions (`ablscan` 17 of 18, `ablstmt` 8
  of 9). `ablerr.cpp`'s error messages are the same: 73 of 84 strings.
- **The game-side script functions moved and lost their prefix.** MC1 has 147 `execHb...` functions in `ablxstd.cpp`,
  and 172 `hb...` and 12 `std...` entries in `ablstd.cpp`. MC2 has its game functions
  in `Code/ablmc2.cpp`: 102 of MC1's 147 are there as `exec...` without `Hb` (`execHbCallStrike` is
  `execCallStrike`). The engine's standard functions (`execStdSqrt`...) stay in `MCLib/Ablxstd.cpp`.
- **Files, INI files and packets:** `inifile.cpp` (65 of 72, 61 of 63 calling the same), `file.cpp` (35 of 38,
  25 of 25), `packet.cpp` (22 of 23), `ffile.cpp`/`fastfile.cpp` (the packed `.fst` files), `heap.cpp`.
- **LZ decompression:** `LZDecomp` (`0x0064cc80`) is hand-written assembly in both, and MC2's `MCLib/lzdecomp.cpp`
  is the same instruction sequence as the exe's. The only differences are the compiler's own entry and exit code,
  and assembler spellings (`jz` for `je`). The same globals (`LZOldChain`, `LZSrcBufEnd`, `LZCodeMask`...) are in
  both. `LZCompress` is C with 25 inline-assembly pieces in MC2 and wasn't compared instruction by instruction.
- **Small libraries:** `bitflag`, `llist`, `pqueue`, `sortlist`, `routines`, and the VFX drawing helpers
  (`vfx_*.cpp`, `cepane`, `celine`, `cellip`).
- **The game objects, mostly:** `warrior.cpp` (119 of 136; 46 of 79 calling the same), `mover.cpp` (82 of 105),
  `mech.cpp` (67 of 80), `gvehicl.cpp` (45 of 56), `group.cpp` (28 of 31; 18 of 19), `tacordr.cpp` (21 of 24),
  `turret.cpp`, `gate.cpp`, `bldng.cpp`, `terrobj.cpp`, `light.cpp`, `objtype.cpp`, `artlry.cpp`. Names carry over
  but bodies changed more: in `mech.cpp` 25 of the 48 matched functions with calls call something MC2's doesn't
  (`BattleMech::fireWeapon` and `handleWeaponFire` create explosions and objects that MC2 does elsewhere). Their
  strings carry over well: `mover.cpp` 116 of 248, `mech.cpp` 76 of 120, `gvehicl.cpp` 60 of 95.
- **Moved in MC2:** `MovePathManager` (MC1's `move.cpp`) is in MC2's `Code/movemgr.cpp`; `MoveChunk` is in
  `Code/mover.cpp`; `mapCellToWorldPos` is in `MCLib/Camera.cpp`.

**Rewritten or different: the exe alone.**

- **The between-missions screens and the front end:** `logistics.cpp` (1 of 157) and `logmain.cpp` (0 of 87).
  MC2 replaced them.
- **The window system on DirectDraw:** `asystem.cpp` (20 of 169) and the GUI controls (`abutton`, `aanim`,
  `alistbox`). MC2 runs on its GameOS layer.
- **Multiplayer:** `multplyr.cpp` (32 of 110, none calling the same).
- **Camera and terrain drawing:** `camera.cpp` (7 of 33), `terrain.cpp` (15 of 44), `terrtxm.cpp` (0 of 5). MC2
  draws in 3D.
- **The mission:** `mission.cpp` (2 of 30), though half its strings (60 of 115) are the same.
- **Different files with the same name:** `color.cpp` (MC1's palettes against MC2's color tables and
  `Stuff::Color`), `tree.cpp` (MC1's terrain trees against MC2's `Stuff::Tree` data structure).

## The exe's own structures

The exe's type information is small (90 records). Its only structures are the VFX graphics library's, written in
assembly, plus `_GUID`. `docs/debug-types.h` has all 13 with their offsets and sizes as the exe gives them, for
Ghidra. It is generated from the exe's debug information, not from MC2.

The VFX library is in MC2 too (`MCLib/Vfx.h` and the `vfx_*.cpp` files):

| Structure | Size | In MC2 |
|---|---|---|
| `FONT` | 16 | `MCLib/Vfx.h`: the same fields in the same order |
| `SHAPEHEADER` | 24 | `MCLib/vfx_transform.cpp` and `vfx_translatedraw.cpp`: the same fields in the same order |
| `SCRNVERTEX` | 24 | `MCLib/Vfx.h`: the same layout, first three renamed (`vx`, `vy`, `vc` are `x`, `y`, `c`) |
| `WINDOW` | 20 | `MCLib/Vfx.h`: the same layout, `wnd_x1`/`wnd_y1` named `x_max`/`y_max` |
| `PANE` | 20 | `MCLib/Vfx.h`: the same layout, `win` named `window` |
| `POINT` | 8 | `MCLib/Vfx.h` as `VFX_POINT`: the same fields (renamed, apparently by find and replace: its comments say "fixed-VFX_POINT type") |
| `SHAPETABLE`, `VERTEX2D`, `GIF`, `LGIF`, `GIFDATA`, `PCX` | | not in MC2 |

MC2's names for the renamed fields say what they hold: a window's `wnd_x1` and `wnd_y1` are its largest x and y.

**Signed, and fixed point.** The exe's records give every 4-byte field as `unsigned long`: the assembler's
records say only how wide a field is (a `DWORD`), not whether it is signed. MC2's C declarations say what the
values are: coordinates are signed `LONG`, and `SCRNVERTEX`'s `c`, `u` and `v` are 16.16 fixed point and `w` is
2.30 fixed point (`FIXED16`, `FIXED30`, both signed). A port that kept them unsigned would compare and shift
negative coordinates wrongly. How the exe's code uses each field (signed compares and shifts or not) settles it.
`PCX`'s `palette` (48 bytes) and `filler` (58 bytes) are arrays: the assembler's records give only their element
type, and the offsets give their length.

The game's own classes (`GameObject`, `Mover`, `BattleMech`, `MechWarrior`...) have no type information in the
exe. MC2's headers declare them, but three years of changes lie between. Their layouts need checking against the
offsets the exe's code uses before they go into Ghidra (below).

## What this means for porting

- **Order:** the systems MC2 explains best are ABL, the file layer (`File`, `FitIniFile`, `PacketFile`, the
  `.fst` fast files, LZ), the small libraries, and then the game objects. The front end, logistics, the window
  system and multiplayer get no help from MC2. That is a starting point for the porting order.
- **Types:** the VFX structures' fields are signed, and some fixed point, though the exe's records say
  `unsigned long` (above). Check each against the exe's code when its functions are ported.
- **Names:** the exe's own debug names come first. MC2's are a hint for what the exe leaves unnamed (static
  functions, fields).
- **Behavior:** a function with the same name and calls is the place to start reading, never a stand-in for the
  exe. A port is checked against the exe (docs/testing.md, Differential tests), never against MC2.
- **Code:** none comes in from MC2 (its license, above).

## Open questions

- MC2's class layouts against the exe: the field offsets the exe's code uses for `GameObject`, `Mover`,
  `BattleMech`, `MechWarrior` and the ABL types, compared with MC2's headers, before giving them to Ghidra.
  Proposed as its own story.
- `LZCompress` against MC2's, instruction by instruction, when it is ported.
- The 1,468 named functions with no namesake anywhere in MC2's source: how many are MC1-only systems (logistics, the front end,
  multiplayer), and how many are MC2's under a new name.

## The table

Every source file of the exe with a namesake in MC2's source. "Same calls" counts, of the functions with the same
name that call at least one named function, those whose MC2 body calls 80% or more of them. Generated by
`tools/analysis/mc2_match.py`.

| File | MC2 | MC1 functions | Same name, same file | Same calls | Elsewhere in MC2 | Only in MC2 | MC2 strings in the exe |
|---|---|---|---|---|---|---|---|
| `aanim.cpp` | `GUI/AANIM.CPP` | 16 | 4 | 0 of 2 | 0 | 20 | 1 of 9 |
| `abldbug.cpp` | `MCLib/Abldbug.cpp` | 55 | 41 | 17 of 23 | 0 | 6 | 22 of 30 |
| `abldecl.cpp` | `MCLib/Abldecl.cpp` | 15 | 13 | 11 of 13 | 0 | 0 | 5 of 12 |
| `ablenv.cpp` | `MCLib/Ablenv.cpp` | 23 | 21 | 7 of 18 | 0 | 30 | 10 of 28 |
| `ablerr.cpp` | `MCLib/Ablerr.cpp` | 2 | 2 | 1 of 2 | 0 | 2 | 73 of 84 |
| `ablexec.cpp` | `MCLib/Ablexec.cpp` | 27 | 27 | 8 of 18 | 0 | 3 | 2 of 10 |
| `ablexpr.cpp` | `MCLib/Ablexpr.cpp` | 9 | 8 | 7 of 8 | 0 | 3 | 1 of 8 |
| `ablrtn.cpp` | `MCLib/Ablrtn.cpp` | 19 | 19 | 8 of 14 | 0 | 17 | 11 of 28 |
| `ablscan.cpp` | `MCLib/Ablscan.cpp` | 23 | 23 | 17 of 18 | 0 | 17 | 22 of 36 |
| `ablstd.cpp` | `MCLib/Ablstd.cpp` | 188 | 4 | 3 of 4 | 0 | 1 | 0 of 5 |
| `ablstmt.cpp` | `MCLib/Ablstmt.cpp` | 9 | 9 | 8 of 9 | 0 | 2 | 1 of 7 |
| `ablsymt.cpp` | `MCLib/Ablsymt.cpp` | 22 | 21 | 9 of 16 | 0 | 6 | 8 of 18 |
| `ablxexpr.cpp` | `MCLib/Ablxexpr.cpp` | 8 | 7 | 4 of 7 | 0 | 1 | 0 of 8 |
| `ablxstd.cpp` | `MCLib/Ablxstd.cpp` | 164 | 13 | 3 of 13 | 0 | 39 | 9 of 21 |
| `ablxstmt.cpp` | `MCLib/Ablxstmt.cpp` | 11 | 11 | 9 of 10 | 0 | 2 | 1 of 8 |
| `abutton.cpp` | `GUI/ABUTTON.CPP` | 15 | 2 | 1 of 2 | 0 | 23 | 4 of 32 |
| `abutton.h` | `GUI/ABUTTON.H` | 5 | 0 | 0 of 0 | 0 | 9 | 1 of 1 |
| `actor.cpp` | `Code/Actor.cpp` | 13 | 10 | 4 of 7 | 0 | 5 | 7 of 11 |
| `actor.h` | `Code/Actor.h` | 2 | 2 | 0 of 0 | 0 | 8 | 2 of 3 |
| `afont.cpp` | `GUI/AFONT.CPP` | 11 | 7 | 1 of 5 | 0 | 5 | 0 of 2 |
| `alistbox.cpp` | `GUI/ALISTBOX.CPP` | 20 | 9 | 1 of 6 | 1 | 50 | 2 of 10 |
| `alphapalette.cpp` | `MCLib/AlphaPalette.cpp` | 2 | 2 | 0 of 1 | 0 | 0 | 2 of 2 |
| `appear.cpp` | `MCLib/Appear.cpp` | 6 | 3 | 0 of 2 | 1 | 6 | 3 of 5 |
| `appear.h` | `MCLib/Appear.h` | 11 | 11 | 0 of 0 | 0 | 91 | 0 of 3 |
| `apprtype.cpp` | `MCLib/Apprtype.cpp` | 10 | 5 | 1 of 3 | 0 | 5 | 8 of 16 |
| `apprtype.h` | `MCLib/Apprtype.h` | 2 | 1 | 0 of 0 | 0 | 7 | 0 of 2 |
| `artlry.cpp` | `Code/artlry.cpp` | 35 | 19 | 3 of 14 | 0 | 14 | 30 of 48 |
| `artlry.h` | `Code/artlry.h` | 6 | 1 | 0 of 0 | 0 | 17 | 2 of 4 |
| `ascroll.cpp` | `GUI/ASCROLL.CPP` | 15 | 6 | 4 of 4 | 0 | 10 | 2 of 8 |
| `ascroll.h` | `GUI/ASCROLL.H` | 2 | 0 | 0 of 0 | 0 | 4 | 2 of 2 |
| `asystem.cpp` | `GUI/ASYSTEM.CPP` | 169 | 20 | 1 of 3 | 2 | 26 | 6 of 16 |
| `asystem.h` | `GUI/ASYSTEM.H` | 25 | 4 | 0 of 0 | 0 | 15 | 0 of 2 |
| `bitflag.cpp` | `MCLib/Bitflag.cpp` | 13 | 13 | 10 of 11 | 0 | 2 | 0 of 2 |
| `bldng.cpp` | `Code/bldng.cpp` | 20 | 17 | 4 of 12 | 0 | 19 | 20 of 40 |
| `bldng.h` | `Code/bldng.h` | 9 | 4 | 0 of 0 | 1 | 22 | 3 of 5 |
| `camera.cpp` | `MCLib/Camera.cpp` | 33 | 7 | 0 of 6 | 0 | 62 | 8 of 53 |
| `camera.h` | `MCLib/Camera.h` | 4 | 3 | 0 of 0 | 0 | 61 | 1 of 4 |
| `celement.cpp` | `MCLib/Celement.cpp` | 6 | 1 | 0 of 1 | 0 | 0 | 0 of 1 |
| `celine.cpp` | `MCLib/celine.cpp` | 2 | 2 | 0 of 1 | 0 | 0 | 0 of 1 |
| `cellip.cpp` | `MCLib/cellip.cpp` | 2 | 2 | 0 of 1 | 0 | 3 | 0 of 2 |
| `cepane.cpp` | `MCLib/cepane.cpp` | 4 | 4 | 2 of 2 | 0 | 0 | 0 of 1 |
| `cepoly.h` | `MCLib/cepoly.h` | 1 | 1 | 0 of 0 | 0 | 2 | 0 of 1 |
| `cevfx.cpp` | `MCLib/cevfx.cpp` | 2 | 2 | 1 of 2 | 0 | 15 | 1 of 2 |
| `cident.cpp` | `MCLib/Cident.cpp` | 3 | 3 | 0 of 2 | 0 | 1 | 1 of 2 |
| `cident.h` | `MCLib/Cident.h` | 2 | 2 | 1 of 1 | 0 | 7 | 0 of 1 |
| `cmponent.cpp` | `MCLib/cmponent.cpp` | 9 | 4 | 0 of 1 | 0 | 6 | 9 of 24 |
| `collsn.cpp` | `Code/Collsn.cpp` | 27 | 17 | 4 of 13 | 0 | 4 | 2 of 4 |
| `color.cpp` | `MCLib/color.cpp, MCLib/Stuff/Color.cpp` | 44 | 0 | 0 of 0 | 0 | 7 | 2 of 4 |
| `comndr.cpp` | `Code/comndr.cpp` | 11 | 5 | 2 of 3 | 0 | 5 | 3 of 6 |
| `comndr.h` | `Code/comndr.h` | 5 | 5 | 0 of 0 | 0 | 4 | 2 of 5 |
| `contact.cpp` | `Code/Contact.cpp` | 35 | 12 | 2 of 9 | 0 | 55 | 4 of 22 |
| `crater.cpp` | `MCLib/crater.cpp` | 6 | 5 | 0 of 3 | 0 | 0 | 2 of 5 |
| `fastfile.cpp` | `MCLib/fastfile.cpp` | 3 | 3 | 3 of 3 | 0 | 1 | 0 of 1 |
| `fastshp.cpp` | `Code/fastshp.cpp` | 1 | 1 | 0 of 0 | 0 | 0 | 0 of 0 |
| `ffile.cpp` | `MCLib/ffile.cpp` | 13 | 11 | 4 of 4 | 0 | 3 | 0 of 2 |
| `file.cpp` | `MCLib/File.cpp` | 38 | 35 | 25 of 25 | 0 | 10 | 5 of 7 |
| `file.h` | `MCLib/file.h` | 1 | 1 | 0 of 0 | 0 | 5 | 0 of 1 |
| `gameobj.cpp` | `Code/gameobj.cpp` | 54 | 28 | 10 of 16 | 0 | 27 | 24 of 56 |
| `gameobj.h` | `Code/gameobj.h` | 138 | 63 | 1 of 1 | 5 | 104 | 0 of 8 |
| `gate.cpp` | `Code/gate.cpp` | 18 | 15 | 4 of 12 | 0 | 10 | 14 of 23 |
| `gate.h` | `Code/gate.h` | 8 | 5 | 0 of 0 | 0 | 11 | 2 of 3 |
| `group.cpp` | `Code/group.cpp` | 31 | 28 | 18 of 19 | 0 | 9 | 13 of 23 |
| `group.h` | `Code/group.h` | 7 | 5 | 0 of 0 | 2 | 6 | 2 of 5 |
| `gvactor.cpp` | `MCLib/Gvactor.cpp` | 12 | 7 | 1 of 6 | 0 | 29 | 5 of 37 |
| `gvactor.h` | `MCLib/Gvactor.h` | 2 | 1 | 0 of 0 | 0 | 20 | 2 of 3 |
| `gvehicl.cpp` | `Code/gvehicl.cpp` | 56 | 45 | 19 of 36 | 0 | 17 | 60 of 95 |
| `gvehicl.h` | `Code/gvehicl.h` | 9 | 6 | 0 of 0 | 1 | 21 | 3 of 7 |
| `heap.cpp` | `MCLib/Heap.cpp` | 36 | 26 | 10 of 13 | 0 | 10 | 12 of 35 |
| `heap.h` | `MCLib/Heap.h` | 4 | 4 | 0 of 0 | 0 | 11 | 0 of 0 |
| `inifile.cpp` | `MCLib/Inifile.cpp` | 72 | 65 | 61 of 63 | 0 | 3 | 1 of 8 |
| `inifile.h` | `MCLib/Inifile.h` | 1 | 1 | 0 of 0 | 0 | 0 | 0 of 1 |
| `light.cpp` | `Code/light.cpp` | 10 | 9 | 3 of 3 | 0 | 0 | 4 of 4 |
| `light.h` | `Code/light.h` | 4 | 1 | 0 of 0 | 1 | 5 | 2 of 4 |
| `linkedlist.hpp` | `GameOS/include/LinkedList.hpp` | 0 | 0 | 0 of 0 | 0 | 16 | 0 of 0 |
| `llist.cpp` | `MCLib/LList.cpp` | 8 | 8 | 1 of 1 | 0 | 1 | 0 of 0 |
| `logistics.cpp` | `Code/logistics.cpp` | 157 | 1 | 0 of 1 | 1 | 9 | 1 of 20 |
| `logmain.cpp` | `Code/logmain.cpp` | 87 | 0 | 0 of 0 | 0 | 8 | 32 of 50 |
| `lzcomp.cpp` | `MCLib/lzcomp.cpp` | 1 | 1 | 0 of 1 | 0 | 0 | 0 of 0 |
| `lzdecomp.cpp` | `MCLib/lzdecomp.cpp` | 1 | 1 | 0 of 0 | 0 | 0 | 0 of 0 |
| `mech.cpp` | `Code/mech.cpp` | 80 | 67 | 23 of 48 | 0 | 19 | 76 of 120 |
| `mech.h` | `Code/mech.h` | 7 | 6 | 0 of 0 | 0 | 26 | 3 of 6 |
| `mission.cpp` | `Code/mission.cpp` | 30 | 2 | 0 of 2 | 0 | 27 | 60 of 115 |
| `move.cpp` | `MCLib/Move.cpp` | 134 | 56 | 5 of 32 | 15 | 54 | 2 of 93 |
| `move.h` | `MCLib/Move.h` | 12 | 2 | 0 of 0 | 1 | 128 | 0 of 5 |
| `mover.cpp` | `Code/mover.cpp` | 105 | 82 | 17 of 39 | 2 | 79 | 116 of 248 |
| `mover.h` | `Code/mover.h` | 57 | 51 | 1 of 1 | 1 | 86 | 4 of 10 |
| `multplyr.cpp` | `Code/multplyr.cpp` | 110 | 32 | 0 of 30 | 0 | 115 | 5 of 21 |
| `objtype.cpp` | `Code/objtype.cpp` | 16 | 11 | 3 of 7 | 0 | 3 | 15 of 39 |
| `objtype.h` | `Code/Objtype.h` | 1 | 1 | 0 of 0 | 0 | 28 | 0 of 2 |
| `packet.cpp` | `MCLib/Packet.cpp` | 23 | 22 | 14 of 17 | 1 | 2 | 2 of 5 |
| `packet.h` | `MCLib/packet.h` | 1 | 1 | 0 of 0 | 0 | 2 | 0 of 1 |
| `pqueue.cpp` | `MCLib/Pqueue.cpp` | 8 | 8 | 3 of 5 | 0 | 0 | 0 of 1 |
| `radio.cpp` | `Code/radio.cpp` | 3 | 3 | 1 of 3 | 0 | 2 | 2 of 3 |
| `routines.cpp` | `MCLib/Routines.cpp` | 2 | 2 | 0 of 0 | 0 | 2 | 0 of 0 |
| `scale.cpp` | `MCLib/scale.cpp` | 1 | 1 | 0 of 1 | 0 | 0 | 1 of 1 |
| `sortlist.cpp` | `MCLib/sortlist.cpp` | 6 | 6 | 1 of 3 | 0 | 0 | 1 of 2 |
| `soundsys.cpp` | `MCLib/Soundsys.cpp` | 39 | 16 | 2 of 12 | 2 | 16 | 13 of 16 |
| `tacordr.cpp` | `Code/tacordr.cpp` | 24 | 21 | 3 of 7 | 0 | 5 | 10 of 40 |
| `tacordr.h` | `Code/tacordr.h` | 1 | 1 | 0 of 1 | 0 | 6 | 1 of 5 |
| `team.cpp` | `Code/team.cpp` | 33 | 20 | 0 of 16 | 0 | 13 | 5 of 12 |
| `team.h` | `Code/Team.h` | 1 | 1 | 0 of 0 | 0 | 9 | 0 of 3 |
| `terrain.cpp` | `MCLib/Terrain.cpp` | 44 | 15 | 7 of 10 | 0 | 39 | 5 of 29 |
| `terrobj.cpp` | `Code/terrobj.cpp` | 14 | 13 | 4 of 9 | 0 | 21 | 12 of 28 |
| `terrobj.h` | `Code/terrobj.h` | 7 | 3 | 0 of 0 | 2 | 16 | 2 of 4 |
| `terrtxm.cpp` | `MCLib/TerrTxm.cpp` | 5 | 0 | 0 of 0 | 0 | 24 | 3 of 39 |
| `tree.cpp` | `MCLib/Stuff/Tree.cpp` | 14 | 0 | 0 of 0 | 0 | 29 | 0 of 4 |
| `turret.cpp` | `Code/turret.cpp` | 31 | 25 | 5 of 13 | 0 | 21 | 25 of 64 |
| `turret.h` | `Code/turret.h` | 8 | 4 | 0 of 0 | 1 | 12 | 1 of 3 |
| `vfx_ellipse.cpp` | `MCLib/vfx_ellipse.cpp` | 2 | 2 | 2 of 2 | 0 | 4 | 0 of 0 |
| `vfx_map_polygon.cpp` | `MCLib/vfx_map_polygon.cpp` | 3 | 3 | 0 of 0 | 0 | 0 | 0 of 0 |
| `vfx_transform.cpp` | `MCLib/vfx_transform.cpp` | 5 | 5 | 1 of 2 | 0 | 0 | 0 of 0 |
| `vfx_translatedraw.cpp` | `MCLib/vfx_translatedraw.cpp` | 3 | 3 | 0 of 0 | 0 | 0 | 0 of 1 |
| `vfxshape.cpp` | `Code/vfxshape.cpp` | 2 | 2 | 2 of 2 | 0 | 0 | 1 of 3 |
| `vfxtile.cpp` | `MCLib/vfxtile.cpp` | 1 | 1 | 0 of 0 | 0 | 8 | 0 of 0 |
| `warrior.cpp` | `Code/warrior.cpp` | 136 | 119 | 46 of 79 | 0 | 79 | 81 of 132 |
| `warrior.h` | `Code/warrior.h` | 4 | 2 | 0 of 0 | 1 | 172 | 2 of 13 |
| **116 files** | | 2923 | 1414 | 454 of 835 | 41 | 2102 | 925 of 2125 |
