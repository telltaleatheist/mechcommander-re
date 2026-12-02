# Fixes

Every place the rebuild differs from the original program, marked at the line with its kind:

- **FIX (A):** what stops it running on modern macOS, Windows or Linux (DirectX, Win32, x86-only tricks);
- **FIX (B):** what breaks on modern Windows without helpers;
- **FIX (bug):** bugs whose intent is clear (crashes, typos, misplaced data);
- **FIX (trap):** copy protection and anti-tamper, removed.

A quirk of the original is kept exactly when it stays inside memory the game owns. When it reads or writes outside
(past a buffer, through a pointer taken from data), it can't match the original anyway, since the memory there
differs, and can only crash: it is guarded as FIX (A), and its doc says so (decided 2026-12-02, MC1-31).

Fixes that change play sit behind the one bug-fix switch, off for the differential tests. Each has a line in
`CHANGES.md` in plain words.

| Kind | Where | Original address | What and why |
|---|---|---|---|
| FIX (A) | `src/Lib/win32file.cpp` | `CreateFileA`, `ReadFile`, `SetFilePointer`, `GetFileSize`, `CloseHandle`, `GetLastError` in `File` and `FastFile` | The Win32 file calls over the C library's files, with Windows' results; `\` or `/` in names (`docs/fastfile.md`). |
| FIX (A) | `src/Lib/File.cpp` `File::open` | `0x00645480` | A child list of no entries still gets a block: the CRT's `malloc(0)` gives one, the C library may give null. |
| FIX (bug) | `src/Lib/lzdecomp.cpp` `LZDecomp` | `0x0064cc80` | A damaged stream: a string longer than any 12-bit code can make (a loop in the table) ends the call instead of running down the stack, and codes past the table's 0x4000 bytes aren't defined instead of overwriting the globals after it. The disc's streams reach neither. |
| FIX (bug) | `src/Lib/File.cpp` `File::read` | `0x00646010` | Past the end of a file in memory, zeros instead of the heap's bytes. |
| FIX (bug) | `src/Lib/fastfile.cpp` `FastFileFini` | `0x00644c50` | An empty slot is skipped, not closed through a null pointer. |
| FIX (A) | `src/Lib/win32file.cpp` | `WriteFile`, `GetFileAttributesA`, `DeleteFileA`, `CopyFileA` in `File` (writing, `create`, `fileExists`) | The rest of the Win32 file calls, as above. |
| FIX (A) | `src/Lib/win32file.cpp` `diskPath` | every name the game opens | A name not on disk as written is matched part by part in any case, as Windows finds it (decision 29). |
| FIX (A) | `src/Lib/File.cpp` `File::open`, a child | `0x00645780` | As above: a child list of no entries still gets a block. |
| FIX (A) | `src/Lib/File.cpp` `fileOpenAlready` | `0x00645360` | The C library's files don't refuse a second open, so it answers whether the file is missing. |
| FIX (bug) | `src/Lib/File.cpp` `File::read` at a position, `readLine`, `readLineEx` | `0x00645cb0`, `0x006460e0`, `0x00646290` | Past the end of a file in memory, zeros instead of the heap's bytes. |
| FIX (bug) | `src/Lib/File.cpp` `readByte`, `readWord`, `readLong` | `0x00645da0`, `0x00645e50`, `0x00645f10` | The bytes they couldn't read (the file not open, or at its end) are 0, not what was on the stack. |
| FIX (bug) | `src/Lib/Packet.cpp` `PacketFile::readPacketOffset` | `0x0064d210` | A negative packet isn't read from before the table (`docs/packetfile.md`). |
| FIX (bug) | `src/Lib/Packet.cpp` `PacketFile::insertPacket` | `0x0064d7f0` | Past the last packet the table grows with the count (the original reads one entry past it); the file's name is copied with a bound; the work buffer is freed. Nothing in the game calls it. |
| FIX (A) | `src/Lib/Inifile.cpp` (`crtAtol`, `crtAtof`, `crtStrnicmp`, `crtFixed`) | the FIT readers and writers | The C library calls answer as Visual C++ 6's do (`atol` wraps, `atof`'s forms, `%f` to 17 digits rounded half up, no sign on a negative zero), so values read and write the same everywhere (`docs/fit.md`). |
| FIX (bug) | `src/Lib/Inifile.cpp` `FitIniFile::afterOpen` | `0x00649250` | A block name with no `]` stops at the end of the line buffer and of the block table, instead of writing past them. |
| FIX (bug) | `src/Lib/Inifile.cpp` `FitIniFile::copyString` | `0x0064a9d0` | A string looks for its quotes only up to the end of its line, not on through the stack (`desc.fit`'s `[Desc331]` and `[Desc480]`, `docs/fit.md`). |
| FIX (bug) | `src/Lib/Inifile.cpp` array readers and `getId...ArrayElements` | `0x0064ac70`–`0x0064b760`, `0x0064b930`–`0x0064bed0` | A line whose name comes before its `<type>[` gives a negative count length: an error, not a huge copy. |
| FIX (bug) | `src/Lib/aError.cpp` `Fatal` | `0x00644180` | The line starts empty, so a long message or a second message alone doesn't report the stack's bytes. |
| FIX (A) | `src/main.cpp` `loadStringResources`, `cLoadString` | `0x0075aa30` | The strings are read from the player's `MCX.EXE` (its `RT_STRING` table, Windows-1252) instead of `LoadStringA` (`docs/strings.md`). |
| FIX (A) | `src/main.cpp` `AssertTest` | `0x0075e800` | The symbols, stack walk, details, dialog, cursor, shutdown and exit go through hooks the frontend sets (`docs/errors.md`). |
| FIX (A) | `src/Lib/Heap.cpp` `HeapManager::createHeap`, `commitHeap`, `decommitHeap`, `destroy` | `0x006470b0`, `0x00647130`, `0x00647290`, `0x00646f50` | `VirtualAlloc`'s reservation is plain zeroed memory; commit and decommit only count, as the original's do (`docs/heaps.md`). |
| FIX (A) | `src/Lib/Heap.h` `HeapBlock`, `HeapManager::heapAddress` | `UserHeap` (`0x00647d40`–`0x00648830`) | The blocks' links stay 32-bit addresses, in an address range each heap is given, so a 64-bit build keeps the original's bookkeeping byte for byte. |
| FIX (A) | `src/Lib/Heap.cpp` `HeapManager::MemoryDump` | `0x00647b50` | Does nothing: the Windows memory map it writes to `memdump.txt` has no counterpart. |
| FIX (A) | `src/Lib/Heap.cpp` `UserHeap::walkHeap` | `0x006483c0` | Its listing goes to `heapDebugOutput`, not `OutputDebugStringA`. |
| FIX (bug) | `src/Lib/Heap.cpp` `UserHeap::totalCoreLeft` | `0x00647f70` | With no free block (a full heap) it is 0; the original reads address `0x0c` and crashes. |
| FIX (A) | `src/Lib/Routines.cpp` `memclear`, `memfill` | `0x0064d9e0`, `0x0064da60` | The plain path, not the MMX one beside it (the same result). |
| FIX (bug) | `src/Lib/Routines.cpp` `memclear`, `memfill` | `0x0064d9e0`, `0x0064da60` | A negative length writes nothing; the original writes on until it faults. |
| FIX (bug) | `src/Lib/Pqueue.cpp` `PriorityQueue::upHeap` | `0x006c5200` | A key at `keyMinimum` or below stops at the top; the original loops in the sentinel for ever. |
| FIX (A) | `src/Vfx/vfxa.cpp` | `vfx.lib` (`vfxa.asm`): the pixel, line, wipe, copy and shape routines, `0x0076cc4c` on | The assembly ported from its behavior as C++ that draws the same pixels and returns the same results (`docs/vfx.md`). |
| FIX (bug) | `src/Vfx/vfxa.cpp` `VFX_line_draw` | `0x0076cdfd` (the divides from `0x0076d05e`) | A cut whose 64-by-32-bit divide doesn't fit (only coordinates past 2^30 bring one) draws nothing; the original faults. |
| FIX (bug) | `src/Vfx/vfxa.cpp` `VFX_line_draw` | `0x0076cdfd` | The clip stops after 64 rounds and draws nothing; with coordinates that wrap, the original loops for ever. |
| FIX (bug) | `src/Vfx/vfxa.cpp` `VFX_line_draw` | `0x0076cdfd` | A straight line's result is 0; the original's is whatever was on its stack. Nothing reads it. |
| FIX (bug) | `src/Vfx/vfxa.cpp` `VFX_shape_palette`, `VFX_shape_colors`, `VFX_shape_list` | `0x00771f8e`, `0x00771fd9`, `0x0077207e` | A count of 0 does nothing (`_list` returns 1); the original runs on through 2^32 entries. |
| FIX (bug) | `src/Lib/Cident.cpp` `FullPathFileName::init` | `0x00644940` | A null extension is left off; the original measures it first and faults. |
| FIX (A) | `src/Color/Color.h` `activatePaletteHook` | `aSystem::activatePalette` `0x006151c0` (4 sites) | The palette put on screen through DirectDraw: a hook, set when the window is on SDL. |
| FIX (bug) | `src/Vfx/vfxa.cpp` `VFX_character_draw` | `0x007714bb` | A font of no rows, or a character of negative width, draws nothing; the original counts down from 0 through 2^32. No shipped font has either (`docs/fonts.md`). |
| FIX (A) | `src/Vfx/vfxa.cpp` `VFX_character_draw`, `VFX_character_width` | `0x007714bb`, `0x0077149b` | A character past its font's offset table (140 to 255 in the seven fonts of 140), or whose offset or pixels fall outside the font's data, is never drawn; its width is the one its offset finds inside the data, else 0. The original follows any offset into whatever memory is there (`docs/fonts.md`). |
| FIX (bug) | `src/Vfx/vfxa.cpp` `VFX_string_draw` | `0x0077164e` | An empty string draws character 0 and stops; the original reads on past the string's end and draws until a 0. |
| FIX (bug) | `src/Lib/aError.cpp` `Assert` | `0x00644250` | As `Fatal`'s: the line starts empty, so a long message, or a second message alone, doesn't report the stack's bytes or read through the null first message. |
| FIX (A) | `src/Vfx/canvas.h` `sprites::Canvas`, used by every routine of `docs/sprites.md` | `AG_shape_draw` `0x006b7f00` and the rest | A pixel written outside the window's buffer is dropped and one read from outside it is 0. The game's clip lets a shape reach a row or column past its window (its far edges are the window's width and height), and odd arguments reach further; the original writes into whatever memory is there. |
| FIX (A) | `src/Vfx/vfx_translatedraw.cpp` `AG_shape_translate_draw` | `0x006b83d0` | The cut path goes on after a skip token whatever the screen's address; the original goes on only when it is `0x8xxxxxxx` (where Windows 9x put DirectDraw surfaces) and otherwise stops the shape at its first transparent gap. |
| FIX (A) | `src/Vfx/vfx_translatedraw.cpp` `AG_shape_draw`, `AG_shape_translate_draw`; `vfx_transform.cpp` `AG_shape_fill`, `AG_shape_translate_fill` | `0x006b7f00`, `0x006b83d0`, `0x006b7930`, `0x006b7be0` | A shape of no rows draws nothing; the original's row count runs from 0 through 2^32. |
| FIX (A) | `src/Vfx/AlphaPalette.cpp` `InitAlphaLookup` | `0x006b51b0` | After an invalid index in `AlphaPal.ini` (fatal, but `Fatal` returns in a release build), the line is skipped; the original writes its entry outside the tables. |
| FIX (A) | `src/Vfx/vfx_map_polygon.cpp` `AG_StatusBar` | `0x006b6d00` | A color past AlphaTable's 280 rows fills nothing; the original reads whatever follows the table. The game passes 0x109 and 0x10a. |
| FIX (A) | `src/Vfx/vfx_map_polygon.cpp` `DrawTransparent` | `0x006b6f20` | A block of no width or height (a pane whose far edge is before its near one) draws nothing; the original's loops run through 2^32. A byte outside the source window's buffer is transparent. |
| FIX (A) | `src/Vfx/vfx_map_polygon.cpp` `DrawTransparent` | `0x006b6f20` | The MMX loop (when `Processor` is 2) and the 4-byte one: one plain loop, the same pixels. |
| FIX (A) | `src/Vfx/fastshp.cpp` `fastShapeDraw` | `0x006b5dd0` | A literal of no pixels draws nothing (the original's plain and alpha loops run through 2^32), and a row whose data runs past its end stops there (the original reads on until a token lands on it). |
| FIX (A) | `src/Vfx/vfxtile.cpp` `VFX_nTile_draw` | `0x006b89b0` | A pane whose bottom is above its top draws nothing, and so does a recolored row of no pixels; the original's loops run through 2^32. |
| FIX (A) | `src/Color/Color.cpp` `Palette::savePalette` (never called) | `0x006b34a0` | A palette of fewer than 256 colors saves zeros past them; the original reads on past its block. |
| FIX (A) | `src/Color/Color.cpp` the editor's saves (never called) | `0x006b34a0`, `0x006b3730`, `0x006b39d0`, `0x006b3cf0` | A buffer that never loaded writes nothing; the original hands `WriteFile` a null pointer. |
| FIX (A) | `src/Color/Color.cpp` `removeFadePalette`, `removeExtractPalette` (never called) | `0x006b3c50`, `0x006b3e00` | An entry outside the table changes nothing; the original copies past both blocks. |
| FIX (A) | `src/Lib/Heap.cpp` `getStringFromMap` (never called) | `0x00648b00` | Its line starts empty and the map's end ends the search (nothing found); the original reads an uninitialized line and, at the end of the file, searches forever (`dumpLog`'s map is never opened, `docs/heaps.md`). |
| FIX (A) | `src/Vfx/vfxa.cpp` `VFX_driver_name` (never called) | `0x0076cc04` | The name is cut at 68 letters; the original copies on over the scratch after its buffer. |
| FIX (A) | `src/Vfx/vfxa.cpp` `VFX_rectangle_hash`, `VFX_color_scan` (never called) | `0x0076d7ff`, `0x007725b9` | A pixel outside the window's buffer is not written (read as 0); the original goes past it. |
| FIX (A) | `src/Vfx/vfxa.cpp` `VFX_pixel_fade` (never called) | `0x007721be` | A pane of more than 768 rows draws nothing (the original's row tables run on), and a whole cycle of the register with nothing drawn ends the call (the original goes round forever). |
| FIX (A) | `src/Vfx/vfxa.cpp` `VFX_window_fade` (never called) | `0x00772435` | With no driver it calls nothing (the original calls through null pointers), and a window of no pixels fades nothing (the original's count runs through 2^32). |
| FIX (bug) | `src/Vfx/vfxa.cpp` `VFX_window_fade` (never called) | `0x00772435` | A rate past 32 bits keeps its low 32 bits; the original stops on a divide error. |
| FIX (bug) | `src/Vfx/vfxa.cpp` `VFX_shape_palette_list` (never called) | `0x007720e0` | As `VFX_shape_list`: an empty table returns 1; the original's count runs through 2^32. |
| FIX (A) | `src/Vfx/vfx3d.cpp` the seven polygon routines | `0x00772648`-`0x00774a88` | No vertices (a count of 0 or less), or every vertex below row 32,767, draws nothing; the original's scan runs on through memory, or uses its last call's top vertex. A pixel outside the window's buffer is not written; an illuminated pair half past it adds the first pixel only. |
| FIX (A) | `src/Vfx/vfx3d.cpp` `VFX_map_polygon` | `0x00774a88` | A texel outside the texture reads as 0 (the original reads the memory after it); a mode past 3 draws nothing (the original jumps through the bytes after its table). |
| FIX (bug) | `src/Vfx/vfx3d.cpp` the polygon routines | `0x00772648`-`0x00774a88` | An edge or span 65,536 or more rows or pixels long whose step no longer fits 32 bits stops the draw where it is; the original crashes on a divide error. |
| FIX (A) | `src/Vfx/vfx_ellipse.cpp` `VFX_ellipse_fill`, `AG_ellipse_fill`, `AG_ellipse_draw` | `0x007701d1`, `0x006b6970`, `0x006b6580` | A span of no pixels (an inside-out pane, a center at the 32-bit edge) draws nothing; the original's count runs through 2^32. A color past `SpecialColor` is a plain one; the original reads past the table. |
| FIX (A) | `src/Vfx/vfxa.cpp` `VFX_line_to_pane` | `0x00771685` | A count of 0 or less copies nothing; the original copies through 2^32. It returns 0 for a copy (the original, the row's address). |
| FIX (A) | `src/Vfx/vfx_math.cpp` `VFX_shape_transform` (never called) | `0x0076e42d` | A texel outside the buffer reads as 0; corners all below row 32,767 draw nothing (the original's top corner is unset); returns 0 for a draw (the original, what its registers held). |
| FIX (bug) | `src/Vfx/vfx_math.cpp` `VFX_shape_transform` (never called) | `0x0076e42d` | An edge or span step that overflows (a scale of thousands) stops the draw; the original stops on a divide error. |
| FIX (A) | `src/Vfx/vfx_pictures.cpp` `VFX_GIF_*`, `VFX_PCX_*`, `VFX_ILBM_*` | `0x00771794` to `0x00771eb3` | Each reader takes the file's size (a last argument): past the file's end it reads 0 and the draw ends at the first row or code that starts there; a chunk not found is not searched for past the end. The original reads on through memory (a truncated or broken file). A GIF code whose bytes would run past the decoder's 0x502e-byte buffer ends the draw; a byte past that buffer isn't written and reads 0. An IFF picture of width 0 draws nothing (the original's row copy runs through 2^32 bytes). |
| FIX (A) | `src/Vfx/vfx_pictures.cpp` the readers' row buffers and tables | `0x007a8645` | Kept as one block laid out as the exe's, so a long row overruns into the next buffer and the GIF tables as there; past the block (the pane pointer and the exe's other data) nothing is written, 0 is read, and a row copied into the pane takes at most the block's 4,883 bytes. |
| FIX (A) | `src/Engine/Writegif.cpp` `writeTGA8Bit`, `writeTGA` (never called) | `0x006b4fe0`, `0x006b50d0` | Screenshots go in the player's write folder (`Lib/writefolder.h`), never the game's. A palette of fewer than 256 colors reads 0 past them; the original reads what follows. |
| FIX (A) | `src/Vfx/encode_vfx.cpp` `VFX_shape_scan` (never called) | `0x006b5bdb` | A literal of negative length (the encoder's own fault, `docs/sprites.md`) copies nothing when writing a shape; the original copies about 4 GB and crashes. |
| FIX (A) | `src/Vfx/canvas.h` `sprites::TPtr`, `src/Vfx/shapetable.cpp`; every shape and tile reader (`vfxa.cpp`, `vfx_translatedraw.cpp`, `vfx_transform.cpp`, `fastshp.cpp`, `vfxtile.cpp`) | `VFX_shape_draw` `0x0076d938` (`DrawShapeUnclipped` `0x0076dd3c`, `XlatShapeUnclipped` `0x0076e2fa`), `VFX_shape_translate_draw` `0x0076de22`, the shape helpers `0x00771eeb`-`0x007720e0`, `VFX_shape_visible_rectangle` `0x0076efd9`, `VFX_shape_remap_colors` `0x0076f3d4`, `AG_shape_*` `0x006b7220`-`0x006b83d0`, `fastShapeDraw` `0x006b5dd0`, `VFX_nTile_draw` `0x006b89b0` | A shape table or tile is read only inside the block its loader registered (`Shape::init` holds its file block): 0 outside it, so a row whose data lies outside is empty, and a table nobody registered draws nothing. The original trusts a table's offsets and a shape's tokens, and a damaged shape (some of the game's tables hold them) reads on past the table (`docs/sprites.md`, "Damaged shapes"). |
| FIX (A) | `src/Vfx/vfxa.cpp` `VFX_shape_draw`, `VFX_shape_translate_draw` | `0x0076d938`, `0x0076de22` (`0x0076dd3c`, `0x0076e2fa`) | A pixel outside the window's buffer isn't written (as `sprites::Canvas` does for the game's own routines, above). The original's unclipped path trusts the shape's box, and a damaged shape's rows paint past it, past the window. |
| FIX (A) | `src/Vfx/vfxa.cpp` `VFX_shape_colors`, `VFX_shape_set_colors`, `VFX_shape_list`, `VFX_shape_palette_list`, `VFX_shape_remap_colors` | `0x00771fd9`, `0x00772021`, `0x0077207e`, `0x007720e0`, `0x0076f3d4` | Only the entries (or the shape's bytes) inside the table are copied, listed or recolored: a damaged count would run through the caller's array, and a damaged shape's recolor through the memory after the table. |
| FIX (A) | `src/Vfx/vfx_transform.cpp` `AG_shape_transform`, `AG_shape_translate_transform` | `0x006b7220`, `0x006b73f0` | A box whose area wraps in 32 bits (65,536 by 65,536 is 0) draws nothing; it passes the original's 360-by-360 test, and its buffer's window then reaches far past the buffer. |
| FIX (A) | `src/Vfx/vfxa.cpp` `VFX_pane_scroll` | `0x0076fc93` | The wipe path's register quirk isn't copied: the original pushes the color as 16 bits and pops 32, so it returns with the caller's `es`, `edi`, `esi` and `ebx` restored 2 bytes out. C++ can't spoil its caller's registers, and the game's one call never moves its pane that far (`docs/vfx.md`). |
| FIX (A) | `src/Engine/celement.cpp` `ElementPool::init`, `ElementPool::addElement` | `0x006b19c0`, `0x006b1960` | The port's elements are larger (8-byte pointers): the pool counts the original's sizes and offsets, holds twice the memory, and puts an element at twice its offset rounded down to 8 bytes (`docs/drawlist.md`). |
| FIX (A) | `src/Engine/ceglist.cpp` `ElementBuffer::init` | `0x006b1640` | A list given no groups has room for one: the original's block has none, so its group is written past the block's end and its order entry lands on the group's count. The port's block holds its own pointers and groups. |
| FIX (A) | `src/Engine/elements.cpp` `VFXElement::draw` | `0x006b1fd0` | The names copied for the crash report stop at the element's end and at `CurrentVFX`'s block's end; the original's `strcpy` reads on past an unterminated type. |

## Candidates

Fixes the inventories found, not yet in the code (`docs/platform.md`). Each moves to the table above, with the
place it is made, when the code it touches is ported.

| Kind | Original | What and why |
|---|---|---|
| FIX (A) | `aSystem::startupDirectDraw` `0x0060db20`, `resetDirectDraw`, `shutdownDirectDraw`, `UpdateDisplay`, `blankScreen`, `LockScreen`, `UnLockScreen` | DirectDraw 2 and the GDI DIB section: the SDL window, an 8-bit frame with its palette, presented each frame. |
| FIX (A) | `aSystem::fadeDownCurrentPalette`, `gammaCorrectCurrentPalette`, `tweakDDPalette` | Palette entries set through DirectDraw and GDI: set on the frame's palette instead. |
| FIX (A) | `aSystem::start` `0x00612c10`, `aSystem::run` `0x00614490`, `WndProc`, `InitWindowMode`, `InitFullScreen` | The window, its class and the message loop: SDL's window and events, translated into the messages `WndProc` handles. |
| FIX (A) | `GetAsyncKeyState` (28 sites), `GetKeyState`, `GetCursorPos`, `SetCursorPos`, `ClipCursor`, `ShowCursor`, `SetCapture` | Polled keyboard and mouse: SDL's keyboard state and mouse, behind the same calls. |
| FIX (A) | `MouseTimer` `0x0061ee80`, `MouseTimerInit`, `MouseTimerKill` | A multimedia timer thread (20 a second) that draws the full-screen cursor and refills the sound streams: an SDL timer or the main loop (MC1-12 decides). |
| FIX (A) | `Game OS/Sound Renderer` (`SoundRendererInstall` `0x00758200`, `SoundChannel`) | DirectSound buffers (volume, pan, frequency, streaming): SDL audio streams. |
| FIX (A) | `aSmackerWindow`, `aSystem::startSmackerMovie`, `Radio::playMessage`, `BriefingScreen::setUpOperation` | `smackw32.dll`: a Smacker decoder of our own or a library with a fitting license. |
| FIX (A) | `LinkUp/SessionManager.cpp` | DirectPlay 3 and its lobby, through COM: no SDL stand-in; to decide later. |
| FIX (A) | `_WinMain@16`, `ReadRegistry`, `CheckRegistryVersionNumber`, `ScanCards`, `MyGetUserName`, `SessionManager` | The registry: a settings file in the player's write folder. |
| FIX (A) | The save and delete callbacks | Win32 file calls: as `src/Lib/win32file.cpp` does for `File`. |
| FIX (A) | `aPort::init` | `VirtualAlloc` reserve and commit: plain allocation (as `HeapManager`, above). |
| FIX (A) | `UpdateDisplay`, `blankScreen` | MMX loops beside plain ones, chosen by `Processor`: the plain path (as `memclear`, `memfill` and `DrawTransparent`, above). |
| FIX (A) | `aSystem::start` `0x00612c10` | `cpuid` check for a Pentium: always passes. |
| FIX (A) | `vfx.lib` (`Vfxa.obj`, `Vfx3d.obj`, 65 functions) | x86 assembly drawing primitives (`vfxa.asm`, `vfx3d.asm`) whose source we don't have: C++ that draws the same pixels. The first 48 are done (above, MC1-27, MC1-29, MC1-32, MC1-33, MC1-34); the order for the rest is in `docs/vfx.md`. |
| FIX (A) | `main.cpp` (`ProcessException`, `InitStackWalk`, `SendMail`, `ErrorDialogProc`) | The crash reporter's `imagehlp` stack walk, MAPI mail and dialog: a plain report. |
| FIX (A) | `DoExitToZone1`, `DoExitToMplayer` | `CreateProcess` to start the Zone.com and Mplayer clients: gone services. |
