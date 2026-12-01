# Fixes

Every place the rebuild differs from the original program, marked at the line with its kind:

- **FIX (A):** what stops it running on modern macOS, Windows or Linux (DirectX, Win32, x86-only tricks);
- **FIX (B):** what breaks on modern Windows without helpers;
- **FIX (bug):** bugs whose intent is clear (crashes, typos, misplaced data);
- **FIX (trap):** copy protection and anti-tamper, removed.

Fixes that change play sit behind the one bug-fix switch, off for the differential tests. Each has a line in
`CHANGES.md` in plain words.

| Kind | Where | Original address | What and why |
|---|---|---|---|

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
| FIX (A) | `Lib/File.cpp`, `Lib/ffile.cpp`, `fileExists`, the save and delete callbacks | Win32 file calls: the platform layer's files, with the original's search order (`docs/analysis.md`). |
| FIX (A) | `HeapManager::createHeap`, `commitHeap`, `aPort::init` | `VirtualAlloc` reserve and commit: plain allocation. |
| FIX (A) | `UpdateDisplay`, `blankScreen`, `memclear`, `memfill`, `DrawTransparent` | MMX loops beside plain ones, chosen by `Processor`: the plain path. |
| FIX (A) | `aSystem::start` `0x00612c10` | `cpuid` check for a Pentium: always passes. |
| FIX (A) | `vfx.lib` (`Vfxa.obj`, `Vfx3d.obj`, 65 functions) | x86 assembly drawing primitives (`vfxa.asm`, `vfx3d.asm`) whose source we don't have: C++ that draws the same pixels. |
| FIX (A) | `main.cpp` (`ProcessException`, `InitStackWalk`, `SendMail`, `ErrorDialogProc`) | The crash reporter's `imagehlp` stack walk, MAPI mail and dialog: a plain report. |
| FIX (A) | `DoExitToZone1`, `DoExitToMplayer` | `CreateProcess` to start the Zone.com and Mplayer clients: gone services. |
