# The exe: MCX.EXE 2.99.7.2601

What MechCommander Gold's program is built from, what it calls, how it protects itself and how it draws. The target
is the retail disc's `MCX.EXE` (see `docs/game-files.md`), sha256
`5bf1fece0044874c9ec79dedafda889bf7e9f776ce54be66ea9dd386527044bb`. Addresses below are virtual addresses in that exe.

Reproduce the evidence with `python3 -I tools/analysis/exeinfo.py summary` (header, compiler stamps, imports, debug
information). `exeinfo.py publics`, `modules` and `sources` list the symbols, object files and source files.

## It ships with its debug information

The most useful fact about this exe: **it carries its CodeView debug information** (format NB11, Visual C++ 6), 1.8 MB
appended after the last section and listed in the PE debug directory. The build was a release build with symbols:
the MISC debug entry names the output `.\RelNoDbg/MechCmdr.exe`. It holds:

- **12,614 public symbols with their addresses**: 5,951 in `.text` (functions, with C++ decorated names such as
  `?startupDirectDraw@aSystem@@QAEJJJJ@Z` at `0x0060db20`), 1,213 in `.rdata` (strings, vtables, GUIDs), 5,450 in
  `.data` (globals such as `?gFullScreen@@3HA`). Linear disassembly finds 5,719 function starts among them; static
  (file-local) functions have no public name.
- **612 modules** (object files): 182 of the game's own, the rest from libraries.
- **Line numbers for 179 of the game's modules**, from 252 distinct source files (`.cpp`, `.h`, two `.asm`), with
  their original paths (`L:\mcx\Object\mech.cpp` and so on). So every function can be placed in its source file.
- No full type information (`sstGlobalTypes` is 3.5 KB) and procedure records (with sizes and locals) only for a few
  functions of the VFX library.
- FPO records (31 KB): stack-frame data for functions built without frame pointers.

The internal name was **Honor Bound**: the game's main module is `honorb.cpp`, ABL script functions are named
`hbSetMode`, `hbPlayDigitalMusic`, ..., and `RealWinMain` defaults its paths to `c:\Program Files\Honor Bound\`.

### The original source tree

Folders as the line tables name them (case as most files have it), with their source file count:

| Folder | Files | What's in it |
|---|---|---|
| `Object` | 119 | the game objects: mechs (`mech`, `mechdyn`, `mechctrl`), vehicles (`gvehicl`...), elementals, buildings, turrets, weapons and effects, warriors (`warrior`), teams, collisions, AI control |
| `Lib` | 29 | files and fast files (`.fst`), packet files, INI files (`inifile`, the FIT format), heaps, LZ compression, math (`cvmath`) |
| `sprite` | 19 | actors (mech, vehicle, building... sprites) and the sprite manager |
| `gui` | 18 | the `a...` window system (`asystem`, `awindow`, `abutton`, ...) |
| `logistics` | 17 | the between-missions screens: briefing, purchase, mech lab, mission log |
| `Engine` | 14 | drawing elements, fonts, scaling, GIF writer (screenshots) |
| `abl` | 14 | ABL, the mission scripting language: scanner, parser, interpreter, debugger |
| `LinkUp` | 13 | DirectPlay sessions and messages (multiplayer) |
| `ai` | 9 | orders and movement (`tacordr`, `genordr`, `move`) |
| `Vfx` | 8 (+2 `.asm`) | the VFX graphics routines (shapes, tiles, polygons), plus `vfx3d.asm`, `vfxa.asm` from `libs\vfx.lib` |
| `iface` | 6 | the in-mission interface |
| `Terrain`, `Camera`, `Appear` | 5 each | terrain tiles and maps, the camera, appearances |
| `Game OS\Sound Renderer`, `sound` | 4, 2 | the sound mixer on DirectSound, the sound system and radio |
| `mission`, `color`, `network` | 2, 1, 1 | mission and scenario, palette colors, multiplayer |

## Compiler and runtime

- **Microsoft Visual C++ 6.0.** The linker version is 6.00, and the Rich header (the linker's record of which tools
  made each object) shows:
  - C++ compiler 12.00 build 8168: 191 objects.
  - C compiler 12.00 build 8168: 131 objects.
  - C++ compiler 12.00 build 8447: 13 objects.
  - MASM 6.13: 36 objects.
  - cvtres 5.00 for the resources.
  - Pre-VC6 import libraries, from the DirectX SDK (`J:\MSSDK\LIB`).
- **The C runtime is linked in statically:** `libc.lib`, the single-threaded runtime (175 objects), with `libcimt.lib`
  for iostreams. There is no `MSVCRT.DLL` import.
- **Entry:** `_WinMainCRTStartup` at `0x00762c24`, which calls `_WinMain@16` (`0x0075f760`), which calls
  `RealWinMain` (`0x00610be0`).
- **The FPU** is set only by the runtime's `__setdefaultprecision` (`0x00763da1`): 53-bit precision
  (`_controlfp(_PC_53, _MCW_PC)`), round to nearest. Direct3D, which could lower it, isn't used. No game function
  loads its own control word: the `fldcw` a linear disassembly shows in `InterfaceObject::handleEvent` and
  `ObjectBlockManager::setupObjectQueue` are switch jump tables read as code (`tools/analysis/fpu_sites.py`;
  docs/testing.md, The FPU).
- Image base `0x00600000`, not the usual `0x00400000`. There are no relocations, so the exe always loads there.

## Libraries and APIs

Every import, from `exeinfo.py summary`:

| DLL | What the game uses it for |
|---|---|
| `DDRAW.dll` | `DirectDrawCreate`, then `IDirectDraw2` (`aSystem::startupDirectDraw`, `0x0060db20`). Display, below. |
| `DSOUND.dll` | ordinal 1, `DirectSoundCreate` (named in the debug information's import thunks). It is called by `SoundRendererInstall` (`0x00758200`). All sound and music are mixed by the game's own sound renderer (`Game OS\Sound Renderer`). There is no Miles Sound System and no other sound library. |
| `DPLAYX.dll` | ordinal 4, `DirectPlayLobbyCreateA` (`SessionManager::CreateLobby`, `WasLaunchedFromLobby`). DirectPlay itself (`IDirectPlay3A`) and the lobby (`IDirectPlayLobby2A`) come from `CoCreateInstance` (`SessionManager::CreateDirectPlayInterface`, `SetupLobbyConnection`). Multiplayer only. |
| `smackw32.dll` | Smacker video, for the `.SMK` movies: `SmackOpen`, `SmackDoFrame`, `SmackToBuffer`, `SmackSoundUseDirectSound`, ... (`aSmackerWindow`). The DLL ships on the disc. |
| `WINMM.dll` | Timers: `timeGetTime`, `timeBeginPeriod`, and `timeSetEvent` callbacks, run on their own thread, in `MouseTimerInit` (`0x0061ed30`) and `SoundTimer::Create` (`0x00758ce0`), which nothing calls, so only the mouse timer runs (`docs/platform.md`). `waveOutGetNumDevs` checks for a sound card. `mciSendCommandA` is used only by `SoundSystem::playCDMusic`, which nothing calls (below). |
| `KERNEL32.dll` (97) | files, memory (`VirtualAlloc`, heaps), `QueryPerformanceCounter` (main loop timing in `aSystem::run`), critical sections, `GetDriveTypeA` (the CD check), `CreateProcessA` (to start the online services' programs) |
| `USER32.dll` (55) | the window and its messages, mouse capture and clipping, `GetAsyncKeyState`/`GetKeyState` for keys, dialogs and message boxes |
| `GDI32.dll` (14) | palettes, and a DIB section for the windowed mode |
| `ADVAPI32.dll` | the registry (`CheckRegistryVersionNumber`, `ScanCards`, the user name for multiplayer, turning dial-up's caller ID off and on for modem games) |
| `VERSION.dll` | `GetDLLInfo` (`0x0075d330`), called 13 times by `GetDLLVersions`: the versions of the system DLLs, for a report (likely the error report) |
| `comdlg32.dll` | `GetSaveFileNameA`, saving the error report (`ErrorDialogProc`) |
| `ole32.dll` | COM, for DirectPlay |

Not used, though linked: **DirectInput.** Its GUIDs come in with `dxguid.lib`, but no code refers to them and
`DINPUT.dll` isn't imported. Input is plain Win32: window messages, `GetAsyncKeyState`, `GetCursorPos`. There is no
joystick support. Also not used: Direct3D.

Loaded at run time: `IMAGEHLP.DLL` (`LoadImageHlp`, `InitImageHlp`: `SymInitialize`, for a stack trace in the error
report; the DLL ships on the disc), and MAPI through `SendMail` (`0x0075bac0`), to mail the error report.

## Copy protection

**A plain CD check, nothing more.** There is no encryption, packer or anti-tamper. The sections are the standard four;
`.text` has the entropy of ordinary code (6.6 bits per byte); the entry point is the runtime's; the PE checksum is 0;
and nothing calls `IsDebuggerPresent` or reads the exe back.

`checkForCDInDrive(long level, bool canCancel)` at `0x00758da0`:

- Level 0 returns true at once.
- Otherwise it tries drives `C:` to `Z:`. On each CD-ROM drive (`GetDriveTypeA` = 5) it needs `\hidden.txt` and,
  at level 1, also `\data\tiles\gtiles90.pak`. Only whether the files exist is checked. The text inside
  `HIDDEN.TXT` ("This precise sequence must be in this file: ...") is never read.
- When it finds them, it sets the drive letter in every path setting that starts with a drive (`X:`): save,
  terrain, art, sprites, sound, movies, the CD paths, and so on. That is how the game finds the CD's data.
- When it doesn't, it drops to a window and shows a Retry/Cancel box (strings 0x366, 0x367, 0x4e8 from the
  resources). Cancel calls `killTheGame` (`0x00758d50`), unless `canCancel` is set.

It is called:

- at startup, by `_systemInit` (`0x007590d0`), with level 1;
- in single-player games, when a mission starts and ends (`Mission::StartScenario`, `Mission::EndScenario`), with
  the current planet (`CurPlanet`) as the level.

`NewCampaign` and `NewMCXCampaign` look for the CD the same way (`gtiles90.pak`), and `Mission::run` looks for the
original game's CD (`\data\movies\opening.smk`), to point the paths at it.

In the rebuild this is a FIX (trap): removed, and the files are read from the player's own copy.

## Display

- **640×480 at 8 bits per pixel (256 colors, palettized), by default.** `RealWinMain` passes 640 and 480 to
  `aSystem::start` (`0x00612c10`); every call to `startupDirectDraw` and `resetDirectDraw` asks for 8 bits per pixel.
- **A hidden higher-resolution setting:** `_systemInit` reads a `Resolution` number from `prefs.cfg` (not written by
  the installer). 1 gives 800×600, 2 gives 1024×768, 3 gives 1280×1024 (`displayMode`, `displayWidth`,
  `displayHeight`). It is still 8-bit. `aSystem::start` uses it for the first DirectDraw mode, and `Mission::run`
  resets the mode around missions. Which screens use which size is for the decompile to settle.
- **Fullscreen or windowed:** the `DirectDraw` setting in `prefs.cfg` (TRUE by default and from the installer).
  - Fullscreen is DirectDraw exclusive mode: `SetCooperativeLevel` with `DDSCL_FULLSCREEN | DDSCL_EXCLUSIVE |
    DDSCL_ALLOWREBOOT`, `SetDisplayMode` (retried while the driver reports it is still drawing), then a primary
    surface with a palette attached.
  - Windowed draws into a GDI DIB section (`CreateDIBSection`) with a logical palette.
  - `InitWindowMode` and `InitFullScreen` switch between the two at run time. The CD check switches to windowed for
    its message box.
- **Palettes:** palette cycling (`PaletteCycle`), gamma (`Brightness`, `gammaCorrectCurrentPalette`), fades
  (`fadeDownCurrentPalette`), and palettes taken from GIF, TGA and Smacker frames.
- Two sprite sizes: 45-pixel and 90-pixel (zoomed in) art (`Use90Pixel`, `Force45Pixel`), chosen by memory size
  (`Force16Mb`, `Force32Mb`).

## Music

`SoundSystem::playCDMusic` (`0x0073acd0`) would play a CD-audio track through MCI. It opens `cdaudio`, sets the time
format to tracks, and plays track N to N+1. Nothing calls it, and no pointer to it exists, so it is left over. Music
is played by `playDigitalMusic` from the WAV files (`DATA/SOUND/MUSICnn.WAV`), from mission scripts
(`hbPlayDigitalMusic`) and the interface.

## What this means for the rebuild

- The debug information gives a real name and source file to almost every function. MC1-5 (the decompile) should
  import the names into Ghidra and write `docs/symbols.csv` and the function-to-file map from them, and `src/` should
  mirror the source tree above.
- Platform layer, one to one:
  - DirectDraw (8-bit, 640×480 and the hidden modes, window or fullscreen) and GDI palettes go to the SDL3 renderer.
  - DirectSound goes to SDL audio, under the game's own mixer.
  - Win32 messages and key state go to SDL input.
  - The two `timeSetEvent` timers (mouse and sound), which run on a separate thread in the original, need a
    deliberate decision: an SDL timer thread, or folding them into the main loop.
  - Smacker needs a native decoder.
  - DirectPlay (multiplayer) needs a replacement or stays out for now: an owner's decision for later.
- Removed: the CD check (FIX (trap)), the CD-audio code (dead), and ImageHlp/MAPI error reports (FIX (A)).
- `vfx3d.asm` and `vfxa.asm` are hand-written assembly: they get ported by behavior, as MW3's blit trick was.

## Open questions

- The 13 objects from C++ compiler build 8447 (a VC6 service pack) against 191 from build 8168: which they are, and
  whether it matters. It shouldn't for the port.
- Which screens run at which resolution when `Resolution` is set, and whether the logistics screens stay at 640×480.
- What `CurPlanet` values mean for the mission-start CD check (0 skips it).

## The vector math's comments (`src/Lib/cvmath.h`, MC1-141)

Functions not named above:

- `YAMAAVvector_3d::U` (0x00658270): The dot product, operator| (emitted in Collsn.obj). On the x87 at 53 bits (docs/testing.md, The FPU): each product is exact, each sum rounds to double, adding z first, then y, then x. The original returns the sum in ST(0) unrounded, though declared float, so the port returns the double: a caller that stores it to a float gets what fstp would store, and one that computes on with it gets the same 53-bit value.
- `vector_3d::normalize` (0x0066ea20): Each part over the length (x*x + y*y + z*z, its root kept at 53 bits), unless the length is 0.
- `vector_3d::magnitude` (0x00664a30): sqrt((x*x + y*y) + z*z), returned unrounded in ST(0) though declared float: the double here.
