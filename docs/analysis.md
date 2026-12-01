# The map of the exe

What `analysis-output/` holds, how it is made, and what the map already shows. The tools and the exact commands
are in `tools/analysis/README.md`. Everything here comes from the exe's own debug information
(`docs/exe.md`) and Ghidra 12.1.4's analysis of the disc's `MCX.EXE` 2.99.7.2601.

## What is in it

| File | What it is |
|---|---|
| `docs/symbols.csv` (in git) | Every function and data symbol the debug information names, and every function Ghidra found: address, kind, demangled name, signature, size, source file and line, decorated name. Start here to find anything. |
| `analysis-output/decomp/0x<addr>.c` | Ghidra's pseudocode of every function, one file per function, named by address. The first line is `// MCX.EXE 2.99.7.2601 @ 0x... Class::method`, the second the source file and line. |
| `analysis-output/functions.tsv` | Every function in the Ghidra project: name, signature, size, and how it was found. |
| `analysis-output/func2file.json` | Each function's original source file (`{"0x0060db20": "gui/Asystem.cpp", ...}`), or its library and object file. |
| `analysis-output/mcx.asm` | The full disassembly, named. |
| `analysis-output/debug-symbols.tsv` | The debug information as a flat table (the input to the rest). |
| `analysis-output/ghidra-project/` | The Ghidra project, with the names, the signatures from the demangler, and `Source: file:line (object)` in each function's plate comment. |
| `analysis-output/mcx.snapshot.json` | The REA snapshot (REA's Ghidra provider). |

## How the functions were found

- **Names and signatures:** Ghidra's PE loader reads the CodeView public symbols by itself, and its Microsoft
  demangler turns the decorated names into classes, methods and parameter types. Names the debug information holds
  that the loader skipped are added by `ApplyDebugInfo.java`, which demangles them the same way.
- **Functions:** a function at every code address the debug information knows: the 5,951 publics (5,790 distinct
  addresses, since the linker folded identical functions together), and 30 file-local functions that have no public
  name but start a line-table span. Ghidra's analysis finds the rest (CRT internals, compiler helpers).
- **Functions reached only through tables:** `DumpAll.java` scans `.rdata` and `.data` for pointers into `.text`
  that no function holds, keeping only targets where a function can start (VC6 aligns functions to 16 bytes or puts
  them right after padding). In this exe the debug information already covers every vtable's targets. The scan
  finds 42 more (`data-pointer-functions.txt`): 25 entries of the C++ static-initializer table `__xc_a` (small
  thunks that jump to each source file's constructors for its globals), 16 `__except` blocks named in the CRT's
  exception scope tables, and one entry of the CRT's floating-point jump table.
- **No game types.** The debug information's type records hold only 13 structs of the VFX graphics library
  (`WINDOW`, `PANE`, `SHAPEHEADER`, `FONT`, ...) and 28 procedure types: the game's classes were not compiled with
  type information. Class names, method signatures, and which vtable belongs to which class
  (`??_7Mech@@6B@` = `Mech::vftable`) come from the decorated names, so each class's layout must still be read
  from its methods.
- **The structures are in the project.** `ApplyTypes.java` builds them at their offsets from two generated
  headers: the 13 of the debug information (`docs/debug-types.h`, category `/debug-types.h`) and the game
  classes' layouts (`docs/game-types.h`, MC1-23: `BaseObject`, `GameObject`, `BigGameObject`, `Mover`,
  `BattleMech`, `GroundVehicle`, `Elemental`, `MechWarrior`). Each takes the place of the demangler's empty
  placeholder of the same name (`_pane`, `_window` and the eight classes). In the decompilations, 29 signatures
  name `PANE` or `WINDOW` and 51 functions read their fields by name (`pane->win`, `win->buffer`); 878 signatures
  name one of the eight classes and 670 functions read the classes' fields (`this->tonnage`).
- **Two functions don't decompile** (`HBDate::operator=`, the CRT's `_pow`); their disassembly is in `mcx.asm`.

## How the game opens files

Nearly all game data goes through one place, **`File::open`** (`0x00645480`, `Lib/File.cpp`), 57 callers:

1. It tries the path on disk first (`CreateFileA`).
2. If no such file exists, it looks the name up in the **FastFiles**, the packed `.fst` archives (`FastFileFind`,
   `0x00644cc0`, `Lib/fastfile.cpp`). At startup `systemInit` (`0x007590d0`) registers every `*.fst` in the current
   folder with `FastFileInit`.

So a loose file beside the game is read in place of the packed copy with the same name, as the original wrote it.
`File` can also log every open with its size and source (`FNF`, `FASTF`, `CFHandle` lines: file not found, from a
FastFile, from disk) when `File::logFileTraffic` is set.

The exceptions, which open files themselves and see only the disk:

- **Sounds:** `SoundResource::LoadFile` (`0x007586f0`) opens WAVs with `CreateFileA` directly.
- **Movies:** Smacker's `SmackOpen`, from `aSystem::startSmackerMovie`, `BriefingScreen::setUpOperation` and
  `Radio::playMessage` (the pilots' radio videos).
- Multiplayer file transfer (`FileTransferInfo`, `fopen`), the crash dialog, and a few system checks
  (`FindDLL`, `GetExeTime`).

## How art is found

The sprites (mechs, vehicles, buildings, effects) are **found by number, not by name**. `SpriteManager::init`
(`0x006427e0`, `sprite/sprtmgr.cpp`) opens the packet files (`.pak`) by name, first in `spritePath`, then in
`CDspritePath` (on the CD), through `File::open`, so the disk-then-FastFile rule applies to the `.pak` files
themselves. Each appearance type then asks for a shape by number: `SpriteManager::getShapeData` (`0x006437d0`)
seeks to that packet in the `.pak` (`PacketFile::seekPacket`), reads it into the shape cache (an LRU that drops old
shapes when full) and builds a `Shape` from it.

## Open questions

- How the other art (terrain tiles, the interface's `.pcx`/`.gif`, fonts) is found: to read with the systems that
  use it.
- What the `.fst` and `.pak` formats hold (MCG-NG documents both; to check against the exe).
