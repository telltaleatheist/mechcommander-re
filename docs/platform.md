# The platform inventory

Every call the game's own code makes to Windows, DirectX, MCI and Smacker, with the functions that make it, grouped
by what the SDL 3 layer (`src/frontend/sdl/`) must stand in for; and the code that only runs on an x86. The tables
are made by `python3 -I tools/analysis/platform.py` from the full disassembly and the Ghidra project (MC1-5), and
rewritten in place; the text around them is written by hand. Every site, with its address, is in
`analysis-output/platform-calls.tsv`.

## How the calls were found

- **Imported functions:** every call through the import table, through a register loaded from it, or through the
  import stubs (`_DirectDrawCreate@12` is a `jmp` to its import): 804 sites in the game's code, to 154 functions.
- **DirectX's COM methods** go through vtables, which the import table doesn't show. The tool follows each interface
  pointer from where it is made (`DirectDrawCreate`, `CreateSurface`, `QueryInterface`, `CoCreateInstance`,
  `DirectPlayLobbyCreateA`, `Connect`, ...) through the members, globals, locals and parameters that hold it, to
  the calls through it, and names each call from the DirectX headers' method order: 129 sites, to 56 methods.
  The tracking reads each function straight through and joins functions by name, which this code allows: it was
  checked by reading `aSystem::startupDirectDraw` (GetCaps, SetCooperativeLevel with `0x13`, SetDisplayMode,
  CreateSurface), and the indirect calls left untyped in the DirectX files (`Asystem`, `updisp`, `LinkUp`,
  `Sound Renderer`) were read: they are the game's own virtual methods (`aObject`, `aSystem`), or linked-list code.
- **The C runtime** (`libc.lib`) makes its own calls (at the end); those go with it, since the rebuild links a modern
  runtime.

## What the SDL layer stands in for

| What | The original | Where | Calls |
|---|---|---|--:|
| The screen | DirectDraw 2, full screen at 8 bits with a hardware palette, flipped; in a window, a GDI DIB section blitted with `BitBlt`; palette fades through the palette's entries | `aSystem::startupDirectDraw`, `resetDirectDraw`, `UpdateDisplay`, `blankScreen`, `LockScreen` (`gui/Asystem.cpp`, `gui/updisp.cpp`) | 95 |
| The window | One window, its class, its message loop (`PeekMessage`, `WaitMessage`), `WndProc` | `aSystem::start`, `aSystem::run`, `WndProc`, `InitWindowMode`, `InitFullScreen` | 79 |
| Keyboard and mouse | Polled: `GetAsyncKeyState` (28 sites), `GetKeyState`, `GetCursorPos`; in full screen the cursor is the game's own, drawn by `MouseTimer` on a timer thread | the event handlers, `CheckMouse`, `MouseTimer` | 57 |
| Sound | DirectSound: one primary and one buffer per channel, the streams refilled from `MouseTimer`'s thread | `Game OS/Sound Renderer` | 42 |
| Movies | Smacker (`smackw32.dll`), decoding into the game's buffers, its sound through DirectSound | `aSmackerWindow`, `aSystem::startSmackerMovie`, `Radio::playMessage` | 15 |
| Multiplayer | DirectPlay 3 and its lobby, through COM | `LinkUp/SessionManager.cpp` | 43 |
| Time | `QueryPerformanceCounter`, `GetTickCount`, `timeGetTime`, one multimedia timer | the main loop, effects, network | 80 |
| Threads | Critical sections around the timers, the cursor and the network queues | `aTimerManager`, `MouseTimer`, `SessionManager` | 84 |
| Files | Win32 file calls behind `File` and `FastFile`; `GetDriveType` for the CD | `Lib/File.cpp`, `Lib/ffile.cpp`, the menus | 113 |
| Settings | The registry: the install's paths and version, the player's name, the network setup | `_WinMain`, `ReadRegistry`, `ScanCards`, `SessionManager` | 100 |
| Memory | `VirtualAlloc` for the game's heaps | `HeapManager`, `aPort` | 21 |
| Rectangles | `PtInRect`, `IntersectRect`, `SetRect`: hit tests, plain arithmetic | the screens' `handleEvent` | 96 |
| The rest | The crash report (`imagehlp` stack walk, MAPI mail, its dialog), message boxes, starting Zone.com and Mplayer | `main.cpp`, `HonorB.cpp`, `logmain.cpp` | 108 |

## Display: DirectDraw and GDI

`aSystem::startupDirectDraw` creates DirectDraw, asks for `IDirectDraw2`, sets the mode and makes the surfaces and
the palette; `resetDirectDraw` switches between full screen and a window. In a window the game draws into a GDI DIB
section (`OffScreenBufferDC`) and blits it; in full screen it locks the back buffer, copies the frame and flips.
The palette is the game's: `fadeDownCurrentPalette`, `gammaCorrectCurrentPalette` and `tweakDDPalette` set its
entries through DirectDraw, GDI (`SetDIBColorTable`) or both. Every drawing call below these is the game's own (the
VFX library and `Engine`), into memory.

<!-- platform: display -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| AnimatePalette | gdi32 | 4 | aSystem::fadeDownCurrentPalette, aSystem::gammaCorrectCurrentPalette, aSystem::resetDirectDraw, aSystem::tweakDDPalette |
| BitBlt | gdi32 | 3 | UpdateDisplay ×2, blankScreen |
| CreateCompatibleDC | gdi32 | 1 | aSystem::startupDirectDraw |
| CreateDIBSection | gdi32 | 2 | aSystem::startupDirectDraw, createDIBSection |
| CreatePalette | gdi32 | 4 | CreatePaletteFromGIF, CreatePaletteFromRAM, CreateSmackPaletteFromRAM, aSystem::startupDirectDraw |
| DeleteDC | gdi32 | 1 | aSystem::shutdownDirectDraw |
| DeleteObject | gdi32 | 4 | aSystem::shutdownDirectDraw ×2, aSystem::stop ×2 |
| DirectDrawCreate | ddraw | 1 | aSystem::startupDirectDraw |
| GetStockObject | gdi32 | 1 | aSystem::start |
| GetSystemPaletteEntries | gdi32 | 1 | aSystem::startupDirectDraw |
| IDirectDraw2::CreateSurface | ddraw (COM) | 8 | aSystem::resetDirectDraw ×4, aSystem::startupDirectDraw ×4 |
| IDirectDraw2::SetCooperativeLevel | ddraw (COM) | 4 | aSystem::resetDirectDraw ×2, aSystem::shutdownDirectDraw, aSystem::startupDirectDraw |
| IDirectDraw2::SetDisplayMode | ddraw (COM) | 3 | aSystem::startupDirectDraw ×2, aSystem::resetDirectDraw |
| IDirectDraw2::CreatePalette | ddraw (COM) | 2 | aSystem::resetDirectDraw, aSystem::startupDirectDraw |
| IDirectDraw2::Release | ddraw (COM) | 2 | aSystem::shutdownDirectDraw ×2 |
| IDirectDraw2::GetCaps | ddraw (COM) | 1 | aSystem::startupDirectDraw |
| IDirectDraw2::QueryInterface | ddraw (COM) | 1 | aSystem::startupDirectDraw |
| IDirectDrawPalette::SetEntries | ddraw (COM) | 3 | aSystem::fadeDownCurrentPalette, aSystem::gammaCorrectCurrentPalette, aSystem::tweakDDPalette |
| IDirectDrawPalette::Release | ddraw (COM) | 1 | aSystem::resetDirectDraw |
| IDirectDrawSurface::Restore | ddraw (COM) | 11 | UpdateDisplay ×7, blankScreen ×2, LockScreen, aSystem::resetDirectDraw |
| IDirectDrawSurface::Flip | ddraw (COM) | 6 | UpdateDisplay ×4, blankScreen ×2 |
| IDirectDrawSurface::Lock | ddraw (COM) | 6 | UpdateDisplay ×3, LockScreen ×2, aLockScreen |
| IDirectDrawSurface::Unlock | ddraw (COM) | 4 | UnLockScreen, UpdateDisplay, aUnlockScreen, blankScreen |
| IDirectDrawSurface::SetPalette | ddraw (COM) | 2 | aSystem::resetDirectDraw ×2 |
| IDirectDrawSurface::BltFast | ddraw (COM) | 1 | UpdateDisplay |
| IDirectDrawSurface::GetAttachedSurface | ddraw (COM) | 1 | aSystem::resetDirectDraw |
| IDirectDrawSurface::Release | ddraw (COM) | 1 | aSystem::resetDirectDraw |
| RealizePalette | gdi32 | 4 | WndProc ×3, aSystem::startupDirectDraw |
| SelectObject | gdi32 | 2 | aSystem::shutdownDirectDraw, aSystem::startupDirectDraw |
| SelectPalette | gdi32 | 5 | WndProc ×4, aSystem::startupDirectDraw |
| SetDIBColorTable | gdi32 | 4 | aSystem::fadeDownCurrentPalette, aSystem::gammaCorrectCurrentPalette, aSystem::resetDirectDraw, aSystem::tweakDDPalette |
| SetStretchBltMode | gdi32 | 1 | aSystem::startupDirectDraw |
| **32 calls** | | **95** | |
<!-- /platform -->

## The window and its messages

<!-- platform: window -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| AdjustWindowRect | user32 | 2 | InitWindowMode, aSystem::start |
| BeginPaint | user32 | 1 | WndProc |
| ClientToScreen | user32 | 1 | ScrollTabHandler |
| CreateWindowExA | user32 | 2 | aSystem::start ×2 |
| DefWindowProcA | user32 | 1 | WndProc |
| DestroyWindow | user32 | 1 | ErrorDialogProc |
| DispatchMessageA | user32 | 2 | Debugger::debugMode, aSystem::run |
| EnableWindow | user32 | 5 | ErrorDialogProc ×4, EnableDlgButton |
| EndPaint | user32 | 1 | WndProc |
| FindWindowA | user32 | 1 | aSystem::start |
| GetDC | user32 | 2 | aSystem::startupDirectDraw, createDIBSection |
| GetMessagePos | user32 | 1 | GetMessageCursorLoc |
| GetSystemMetrics | user32 | 6 | InitWindowMode ×4, ErrorDialogProc, InterfaceObject::init |
| GetWindowPlacement | user32 | 2 | InitFullScreen, aSystem::start |
| InvalidateRect | user32 | 1 | aSystem::stop |
| LoadIconA | user32 | 1 | aSystem::start |
| LoadStringA | user32 | 1 | cLoadString |
| MapWindowPoints | user32 | 7 | GetMessageCursorLoc, InterfaceObject::UpdateMouseState, ScrollScreen, UpdateDisplay, aObject::destroy, blankScreen, lObject::destroy |
| PeekMessageA | user32 | 2 | Debugger::debugMode, aSystem::run |
| PostMessageA | user32 | 2 | GameOverMan, Mission::run |
| PostQuitMessage | user32 | 1 | WndProc |
| RegisterClassA | user32 | 1 | aSystem::start |
| RegisterWindowMessageA | user32 | 1 | systemInit |
| ReleaseDC | user32 | 1 | createDIBSection |
| SetFocus | user32 | 1 | aSystem::start |
| SetForegroundWindow | user32 | 1 | aSystem::start |
| SetWindowLongA | user32 | 2 | InitFullScreen, aSystem::resetDirectDraw |
| SetWindowPlacement | user32 | 1 | InitWindowMode |
| SetWindowPos | user32 | 1 | WndProc |
| SetWindowTextA | user32 | 4 | ErrorDialogProc, Logistics::init, Logistics::processCheatCode, Scenario::init |
| ShowWindow | user32 | 5 | aSystem::start ×2, InitWindowMode, aSystem::resetDirectDraw, aSystem::startupDirectDraw |
| SystemParametersInfoA | user32 | 15 | userInit ×6, FUN_0075e902 ×3, FatalShutDown ×3, userDestroy ×3 |
| TranslateMessage | user32 | 2 | Debugger::debugMode, aSystem::run |
| WaitMessage | user32 | 1 | aSystem::run |
| **34 calls** | | **79** | |
<!-- /platform -->

## Keyboard and mouse

The keyboard is read by polling `GetAsyncKeyState`, mostly in `handleEvent` (`gui/Asystem.cpp`) and `CheckMouse`,
alongside the window's messages (`translateMessage`). In full screen (8 bits, with back buffers) the mouse cursor is
not Windows': `MouseTimer` (`0x0061ee80`), a multimedia timer at `MOUSE_REFRESH_RATE` (20 a second), reads
`GetCursorPos` and erases and redraws the cursor into the screen, under `MouseCritSec`, which `UpdateDisplay` takes
too. Ported in MC1-39: `input.md`. `SetCursorPos` (the scroll tab, MC1-64) moves the game's cursor and the window's
(the display's `warpCursor`); the resize corner's `SetCapture` and `ReleaseCapture` are the application's grab and
release (`gui.md`).

<!-- platform: input -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| ClipCursor | user32 | 1 | aSystem::stop |
| GetAsyncKeyState | user32 | 28 | handleEvent ×14, CheckMouse ×5, BriefingScreen::handleEvent ×2, PurchaseScreen::handleEvent ×2, RepairScreen::handleEvent ×2, MechBriefBlock::handleEvent, SendAndReceiveTestMessages, StartMultiplayerGame |
| GetCaretBlinkTime | user32 | 4 | WaitForCall, aChatInput::handleEvent, lChatInput::handleEvent, lTextObject::handleEvent |
| GetCursorPos | user32 | 8 | InterfaceObject::UpdateMouseState, MouseTimer, ScrollScreen, UpdateDisplay, aObject::destroy, blankScreen, lObject::destroy, lToolButton::draw |
| GetKeyState | user32 | 3 | translateMessage ×3 |
| ReleaseCapture | user32 | 1 | handleResizeButtonEvent |
| SetCapture | user32 | 2 | aSystem::grab, handleResizeButtonEvent |
| SetCursorPos | user32 | 1 | ScrollTabHandler |
| ShowCursor | user32 | 9 | checkForCDInDrive ×3, systemInit ×2, FUN_0075e902, ProcessException, aSystem::start, aSystem::stop |
| **9 calls** | | **57** | |
<!-- /platform -->

## Dialogs and message boxes

The crash dialog (`ErrorDialogProc`), the modem dialog (`ConnectWndProc`), and message boxes for errors.

<!-- platform: dialogs -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| DialogBoxParamA | user32 | 2 | ConnectUsingDialog, FUN_0075e902 |
| EndDialog | user32 | 5 | ConnectWndProc ×4, ErrorDialogProc |
| GetDlgItem | user32 | 5 | ErrorDialogProc ×4, EnableDlgButton |
| GetDlgItemTextA | user32 | 1 | GetBugNotes |
| GetSaveFileNameA | comdlg32 | 1 | ErrorDialogProc |
| MessageBeep | user32 | 2 | Cheat, WndProc |
| MessageBoxA | user32 | 19 | ConnectWndProc ×3, DoExitToZone1 ×3, ErrorDialogProc ×3, InitImageHlp ×3, systemInit ×2, AssertTest, SessionManager::AddConnection, SessionManager::AddSession, and 2 more |
| SendDlgItemMessageA | user32 | 12 | ErrorDialogProc ×9, ConnectWndProc ×3 |
| SetDlgItemTextA | user32 | 1 | ErrorDialogProc |
| **9 calls** | | **48** | |
<!-- /platform -->

## Rectangle helpers

`PtInRect`, `IntersectRect` and `SetRect` are plain arithmetic the screens use for hit tests: ported as code.

<!-- platform: rects -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| IntersectRect | user32 | 6 | SessionScreen::handleEvent ×6 |
| PtInRect | user32 | 88 | RepairScreen::handleEvent ×15, BriefingScreen::handleEvent ×14, PurchaseScreen::handleEvent ×14, TacticalMap::handleEvent ×14, MechRepairBlock::handleEvent ×11, MissionResultsScreen::handleEvent ×5, MechPurchaseBlock::handleEvent ×4, MechBriefBlock::handleEvent ×2, and 7 more |
| SetRect | user32 | 2 | InitWindowMode, aSystem::start |
| **3 calls** | | **96** | |
<!-- /platform -->

## Sound: DirectSound, MCI, wave out

All mixing is DirectSound's: the game's sound renderer (`Game OS/Sound Renderer`) makes one buffer per channel and
sets its volume, pan and frequency there. The streaming buffers (music, speech) are refilled by
`SoundChannel::ServiceBuffer`, which `MouseTimer` calls on its thread every 11th tick (about every 0.55 seconds),
under `SoundCritSec`. `SoundTimer`, a timer of the sound renderer's own, is never created: nothing calls
`SoundTimer::Create`. The MCI calls play CD audio in
`SoundSystem::playCDMusic`, which nothing calls (`docs/exe.md`).

<!-- platform: sound -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| DirectSoundCreate | dsound | 1 | SoundRendererInstall |
| IDirectSound::CreateSoundBuffer | dsound (COM) | 3 | SoundChannel::CreateBuffer, SoundChannel::CreateStreamBuffer, SoundRendererInstall |
| IDirectSound::Release | dsound (COM) | 1 | SoundRendererUninstall |
| IDirectSound::SetCooperativeLevel | dsound (COM) | 1 | SoundRendererInstall |
| IDirectSoundBuffer::Stop | dsound (COM) | 4 | SoundChannel::Pause, SoundChannel::Play, SoundChannel::Stop, SoundChannel::StopStream |
| IDirectSoundBuffer::Lock | dsound (COM) | 3 | SoundChannel::CreateAndLoadBuffer, SoundChannel::WriteSilence, SoundChannel::WriteWaveData |
| IDirectSoundBuffer::Play | dsound (COM) | 3 | SoundChannel::Play, SoundChannel::PlayStream, SoundRendererInstall |
| IDirectSoundBuffer::Release | dsound (COM) | 3 | SoundChannel::CreateAndLoadBuffer, SoundChannel::CreateStreamBuffer, SoundChannel::~SoundChannel |
| IDirectSoundBuffer::SetCurrentPosition | dsound (COM) | 3 | SoundChannel::Cue, SoundChannel::Play, SoundChannel::Stop |
| IDirectSoundBuffer::Unlock | dsound (COM) | 3 | SoundChannel::CreateAndLoadBuffer, SoundChannel::WriteSilence, SoundChannel::WriteWaveData |
| IDirectSoundBuffer::GetFrequency | dsound (COM) | 2 | SoundChannel::CreateAndLoadBuffer, SoundChannel::CreateStreamBuffer |
| IDirectSoundBuffer::GetStatus | dsound (COM) | 2 | SoundChannel::Play, SoundChannel::Stop |
| IDirectSoundBuffer::SetFrequency | dsound (COM) | 2 | SoundChannel::CreateAndLoadBuffer, SoundChannel::CreateStreamBuffer |
| IDirectSoundBuffer::SetPan | dsound (COM) | 2 | SoundChannel::CreateAndLoadBuffer, SoundChannel::CreateStreamBuffer |
| IDirectSoundBuffer::SetVolume | dsound (COM) | 2 | SoundChannel::CreateAndLoadBuffer, SoundChannel::CreateStreamBuffer |
| IDirectSoundBuffer::GetCurrentPosition | dsound (COM) | 1 | SoundChannel::GetMaxWriteSize |
| IDirectSoundBuffer::SetFormat | dsound (COM) | 1 | SoundRendererInstall |
| mciSendCommandA | winmm | 4 | SoundSystem::playCDMusic ×3, SoundSystem::stopCDMusic |
| waveOutGetNumDevs | winmm | 1 | SoundSystem::init |
| **19 calls** | | **42** | |
<!-- /platform -->

## Movies: Smacker

<!-- platform: movies -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| SmackClose | smackw32 | 3 | aOpeningSmackerWindow::endSmackerMovie, aSmackerWindow::destroy, aSmackerWindow::endSmackerMovie |
| SmackColorRemap | smackw32 | 2 | aSmackerWindow::checkSmackerPalette, aSmackerWindow::startSmackerMovie |
| SmackDDSurfaceType | smackw32 | 1 | aSmackerWindow::startSmackerMovie |
| SmackDoFrame | smackw32 | 1 | aSmackerWindow::doAdvance |
| SmackNextFrame | smackw32 | 1 | aSmackerWindow::doAdvance |
| SmackOpen | smackw32 | 3 | BriefingScreen::setUpOperation, Radio::playMessage, aSystem::startSmackerMovie |
| SmackSoundUseDirectSound | smackw32 | 1 | SoundSystem::init |
| SmackToBuffer | smackw32 | 1 | aSmackerWindow::display |
| SmackToBufferRect | smackw32 | 1 | aSmackerWindow::doAdvance |
| SmackWait | smackw32 | 1 | aSmackerWindow::display |
| **10 calls** | | **15** | |
<!-- /platform -->

## Network: DirectPlay and its lobby

`SessionManager` is the whole of it: it makes DirectPlay 3 through COM, or takes a connection from a lobby
(`WasLaunchedFromLobby`, `SetupLobbyConnection`), and hosts, finds and joins sessions over the connections
DirectPlay offers (IPX, TCP/IP, modem). Every message goes out through one `Send` and comes in through one
`Receive`.

<!-- platform: network -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| CoCreateInstance | ole32 | 3 | SessionManager::SetupLobbyConnection ×2, SessionManager::CreateDirectPlayInterface |
| CoInitialize | ole32 | 1 | SessionManager::SessionManager |
| CoUninitialize | ole32 | 1 | SessionManager::destroy |
| DirectPlayLobbyCreateA | dplayx | 2 | SessionManager::CreateLobby, SessionManager::WasLaunchedFromLobby |
| IDirectPlay3::EnumPlayers | dplayx (COM) | 3 | SessionManager::EnumeratePlayers ×2, SessionManager::GetGroups |
| IDirectPlay3::Release | dplayx (COM) | 3 | SessionManager::SetupLobbyConnection ×2, SessionManager::DestroyDirectPlayInterface |
| IDirectPlay3::Close | dplayx (COM) | 2 | SessionManager::LeaveSession, SessionManager::SetupLobbyConnection |
| IDirectPlay3::EnumSessions | dplayx (COM) | 2 | SessionManager::Dial, SessionManager::GetSessions |
| IDirectPlay3::GetPlayerAddress | dplayx (COM) | 2 | SessionManager::FindModems ×2 |
| IDirectPlay3::InitializeConnection | dplayx (COM) | 2 | SessionManager::InitializeConnection, SessionManager::SetCurrentConnection |
| IDirectPlay3::Open | dplayx (COM) | 2 | SessionManager::HostSession, SessionManager::JoinSession |
| IDirectPlay3::AddPlayerToGroup | dplayx (COM) | 1 | SessionManager::AddPlayerToGroup |
| IDirectPlay3::CreateGroup | dplayx (COM) | 1 | SessionManager::CreateGroup |
| IDirectPlay3::CreatePlayer | dplayx (COM) | 1 | SessionManager::CreatePlayer |
| IDirectPlay3::DeletePlayerFromGroup | dplayx (COM) | 1 | SessionManager::RemovePlayerFromGroup |
| IDirectPlay3::EnumConnections | dplayx (COM) | 1 | SessionManager::EnumerateConnections |
| IDirectPlay3::EnumGroups | dplayx (COM) | 1 | SessionManager::GetGroups |
| IDirectPlay3::QueryInterface | dplayx (COM) | 1 | SessionManager::SetupLobbyConnection |
| IDirectPlay3::Receive | dplayx (COM) | 1 | FIDPMessage::ReceiveMessage |
| IDirectPlay3::Send | dplayx (COM) | 1 | SessionManager::SendMessageA |
| IDirectPlay3::SetGroupData | dplayx (COM) | 1 | SessionManager::SetGroupData |
| IDirectPlay3::SetSessionDesc | dplayx (COM) | 1 | SessionManager::LockSession |
| IDirectPlayLobby2::GetConnectionSettings | dplayx (COM) | 3 | SessionManager::SetupLobbyConnection ×2, SessionManager::WasLaunchedFromLobby |
| IDirectPlayLobby2::Release | dplayx (COM) | 3 | SessionManager::CreateLobby, SessionManager::SetupLobbyConnection, SessionManager::WasLaunchedFromLobby |
| IDirectPlayLobby2::Connect | dplayx (COM) | 1 | SessionManager::SetupLobbyConnection |
| IDirectPlayLobby2::QueryInterface | dplayx (COM) | 1 | SessionManager::CreateLobby |
| IDirectPlayLobby2::SetConnectionSettings | dplayx (COM) | 1 | SessionManager::SetupLobbyConnection |
| **27 calls** | | **43** | |
<!-- /platform -->

## Time and timers

One multimedia timer runs on its own thread: `MouseTimer` (`MouseTimerInit`, periodic, 50 ms), which draws the
cursor and refills the sound streams (above). `SoundTimer` would be a second, but it is never created.
`aTimerManager`'s timers are the game's own callbacks (`TimerCallback`), not Windows timers. `aSystem::run` reads
`QueryPerformanceCounter` for its frame time.

<!-- platform: time -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| FileTimeToLocalFileTime | kernel32 | 1 | GetExeTime |
| FileTimeToSystemTime | kernel32 | 2 | GetExeTime, Mission::StartScenario |
| GetLocalTime | kernel32 | 1 | GetTime |
| GetSystemTime | kernel32 | 5 | Mission::EndScenario ×3, Mission::StartScenario, Mission::init |
| GetTickCount | kernel32 | 22 | TacticalMap::display ×4, cycleColors ×4, InfoWindow::display ×2, ScrollScreen ×2, Smoke::update ×2, aMechIcon::display ×2, InfoWindow::init, Smoke::stopSmoking, and 4 more |
| QueryPerformanceCounter | kernel32 | 16 | Logistics::transition ×4, aSystem::fadeDownCurrentPalette ×3, Debugger::debugMode ×2, aSystem::run ×2, FIDPPlayer::AddToVerifyList, FIDPPlayer::RemoveFromVerifyList, SessionManager::ProcessMessages, SessionManager::SessionManager, and 1 more |
| QueryPerformanceFrequency | kernel32 | 3 | Logistics::transition, SessionManager::SessionManager, aSystem::start |
| Sleep | kernel32 | 5 | MouseTimerKill ×2, StartMultiplayerGame, UpdateDisplay, aSystem::run |
| SystemTimeToFileTime | kernel32 | 2 | Mission::StartScenario ×2 |
| timeBeginPeriod | winmm | 1 | MouseTimerInit |
| timeEndPeriod | winmm | 1 | MouseTimerKill |
| timeGetDevCaps | winmm | 1 | MouseTimerInit |
| timeGetSystemTime | winmm | 1 | GetSyetemTime |
| timeGetTime | winmm | 15 | SendAndReceiveTestMessages ×5, execDeclaredRoutineCall ×2, Scenario::update, SessionManager::SendMessageToPlayerGuaranteed, SessionManager::SessionManager, SessionScreen::activate, SessionScreen::handleEvent, SoundChannel::PlayStream, and 2 more |
| timeKillEvent | winmm | 2 | MouseTimerKill, SoundTimer::~SoundTimer |
| timeSetEvent | winmm | 2 | MouseTimerInit, SoundTimer::Create |
| **16 calls** | | **80** | |
<!-- /platform -->

## Threads and locks

<!-- platform: threads -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| CreateEventA | kernel32 | 2 | SessionManager::CreatePlayer ×2 |
| DeleteCriticalSection | kernel32 | 5 | MouseTimerKill ×2, SessionManager::destroy ×2, FIDPPlayer::~FIDPPlayer |
| EnterCriticalSection | kernel32 | 33 | aTimerManager::UnlockTimers ×3, MouseTimer ×2, SessionManager::SendMessageToGroupGuaranteed ×2, SessionManager::SendMessageToPlayerGuaranteed ×2, FIDPPlayer::AddToVerifyList, FIDPPlayer::AverageLatency, FIDPPlayer::RemoveFromVerifyList, FIDPPlayer::VerifyCountDifference, and 20 more |
| InitializeCriticalSection | kernel32 | 6 | FIDPPlayer::FIDPPlayer ×2, MouseTimerInit ×2, SessionManager::SessionManager ×2 |
| InterlockedExchange | kernel32 | 2 | SoundChannel::ServiceBuffer ×2 |
| LeaveCriticalSection | kernel32 | 36 | FIDPPlayer::VerifyCountDifference ×3, FIDPPlayer::RemoveFromVerifyList ×2, MouseTimer ×2, SessionManager::ProcessMessages ×2, SessionManager::SendMessageToGroupGuaranteed ×2, SessionManager::SendMessageToPlayerGuaranteed ×2, FIDPPlayer::AddToVerifyList, FIDPPlayer::AverageLatency, and 21 more |
| **6 calls** | | **84** | |
<!-- /platform -->

## Files, folders and drives

The game's data goes through `File` and `FastFile` (`docs/analysis.md`). `GetDriveTypeA` is the CD check before
the menus' screens (copy protection, `docs/exe.md`).

<!-- platform: files -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| CloseHandle | kernel32 | 20 | ErrorDialogProc ×5, FindDLL ×4, SessionManager::CreatePlayer ×2, SessionManager::LeaveSession ×2, FastFile::close, File::close, GetExeTime, GetLineFromFile, and 3 more |
| CopyFileA | kernel32 | 4 | PacketFile::insertPacket, Palette::saveBWPalette, Palette::saveExtractPalette, Palette::savePalette |
| CreateFileA | kernel32 | 16 | ErrorDialogProc ×5, FindDLL ×4, File::open ×2, FastFile::open, GetExeTime, GetLineFromFile, SoundResource::LoadFile, fileOpenAlready |
| CreateFileMappingA | kernel32 | 1 | aSystem::start |
| DeleteFileA | kernel32 | 15 | MissionLogisticsBridge::missionResultsStartingFitWriter ×5, MissionLogisticsBridge::logisticsSaveGame ×3, MissionLogisticsBridge::logisticsStartingFitWriter ×3, ClearForSaveGameCallback, DeleteCallbackTrue, PacketFile::insertPacket, destroyAllFITFiles |
| GetCurrentDirectoryA | kernel32 | 1 | FindDLL |
| GetDriveTypeA | kernel32 | 10 | ConnectScreen, LoadScreen, Mission::run, NewCampaign, NewMCXCampaign, ReplayCinema, SaveScreen, ShowPreferences, and 2 more |
| GetFileAttributesA | kernel32 | 1 | fileExists |
| GetFileSize | kernel32 | 4 | FastFile::open, File::getLength, GetLineFromFile, SoundResource::LoadFile |
| GetFileTime | kernel32 | 1 | GetExeTime |
| GetModuleFileNameA | kernel32 | 1 | HeapManager::ConstructRgnInfoLine |
| GetSystemDirectoryA | kernel32 | 1 | FindDLL |
| GetTempPathA | kernel32 | 2 | ErrorDialogProc ×2 |
| GetWindowsDirectoryA | kernel32 | 1 | FindDLL |
| ReadFile | kernel32 | 14 | FastFile::open ×2, FastFile::readFast ×2, File::read ×2, File::open, File::readByte, File::readLine, File::readLineEx, File::readLong, and 3 more |
| SetFileAttributesA | kernel32 | 2 | ClearForSaveGameCallback, DeleteCallbackTrue |
| SetFilePointer | kernel32 | 8 | File::seek ×5, FastFile::open, FastFile::readFast, FastFile::seekFast |
| WriteFile | kernel32 | 11 | ErrorDialogProc ×5, File::write ×2, File::writeByte, File::writeFloat, File::writeLong, File::writeWord |
| **18 calls** | | **113** | |
<!-- /platform -->

## The registry

<!-- platform: registry -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| GetUserNameA | advapi32 | 1 | MyGetUserName |
| RegCloseKey | advapi32 | 30 | ScanCards ×8, DoExitToZone1 ×3, MyGetUserName ×3, SaveUserName ×3, SessionManager::isIPXAvailable ×3, SessionManager::isTCPAvailable ×3, CheckRegistryVersionNumber, FatalShutDown, and 5 more |
| RegEnumKeyExA | advapi32 | 2 | ScanCards ×2 |
| RegEnumValueA | advapi32 | 3 | DoExitToZone1 ×3 |
| RegFlushKey | advapi32 | 2 | FatalShutDown, _WinMain@16 |
| RegOpenKeyA | advapi32 | 11 | ScanCards ×8, DisableCallerID, ReEnableCallerID, ReadRegistry |
| RegOpenKeyExA | advapi32 | 22 | SessionManager::isIPXAvailable ×4, SessionManager::isTCPAvailable ×4, MyGetUserName ×3, SaveUserName ×3, DoExitToZone1 ×2, CheckRegistryVersionNumber, FatalShutDown, SessionManager::DisableDialupNetworking, and 3 more |
| RegQueryValueExA | advapi32 | 20 | ScanCards ×14, CheckRegistryVersionNumber, DisableCallerID, MyGetUserName, ReadRegistry, SessionManager::DisableDialupNetworking, _WinMain@16 |
| RegSetValueExA | advapi32 | 9 | WriteRegistryVersionNumber ×2, DisableCallerID, FatalShutDown, ReEnableCallerID, SaveUserName, SessionManager::DisableDialupNetworking, SessionManager::EnableDialupNetworking, _WinMain@16 |
| **9 calls** | | **100** | |
<!-- /platform -->

## Memory

<!-- platform: memory -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| GetProcessHeap | kernel32 | 1 | HeapManager::ConstructRgnInfoLine |
| GlobalMemoryStatus | kernel32 | 4 | ConnectScreen, GetMachineDetails, RealWinMain, SessionManager::SendSystemInformation |
| IsBadReadPtr | kernel32 | 6 | InterfaceObject::UpdateMouseState ×2, ReadMemory, ReusableDialog::deactivate, aObject::removeChild, aPostMessage |
| VirtualAlloc | kernel32 | 4 | aPort::init ×2, HeapManager::commitHeap, HeapManager::createHeap |
| VirtualFree | kernel32 | 5 | HeapManager::destroy ×2, aPort::init ×2, HeapManager::decommitHeap |
| VirtualQuery | kernel32 | 1 | NTBug_VirtualQuery |
| **6 calls** | | **21** | |
<!-- /platform -->

## The system, the crash report and the rest

`main.cpp` is a crash reporter: it walks the stack with `imagehlp.dll` (loaded by name), collects the machine's
details, the DLLs' versions and the log, and can mail the report through MAPI. `DoExitToZone1` and
`DoExitToMplayer` start the Zone.com and Mplayer clients, services long gone.

<!-- platform: system -->
| Call | From | Sites | Called from |
|---|---|--:|---|
| CreateProcessA | kernel32 | 4 | DoExitToZone1 ×3, DoExitToMplayer |
| FormatMessageA | kernel32 | 1 | SessionManager::ReportError |
| FreeLibrary | kernel32 | 2 | DestroyImageHlp, SendMail |
| GetFileVersionInfoA | version | 1 | GetDLLInfo |
| GetFileVersionInfoSizeA | version | 1 | GetDLLInfo |
| GetLastError | kernel32 | 26 | aPort::init ×4, DoExitToZone1 ×3, FastFile::readFast ×2, File::open ×2, File::read ×2, File::write ×2, HeapManager::destroy ×2, FastFile::open, and 8 more |
| GetProcAddress | kernel32 | 2 | LoadImageHlp, SendMail |
| GetSystemInfo | kernel32 | 2 | HeapManager::VMQuery, HeapManager::createHeap |
| LoadLibraryA | kernel32 | 2 | LoadImageHlp, SendMail |
| OutputDebugStringA | kernel32 | 1 | UserHeap::walkHeap |
| VerQueryValueA | version | 2 | GetDLLInfo ×2 |
| wsprintfA | user32 | 16 | GetDLLInfo ×3, ErrorDialogProc ×2, DecNumber, GetExceptionMessage, GetExeTime, GetLocationFromAddress, GetMapiError, GetSyetemTime, and 5 more |
| **12 calls** | | **60** | |
<!-- /platform -->

## The C runtime

<!-- platform: library -->
The C runtime and the VFX library make 151 more calls to 70 functions: CloseHandle, CompareStringA, CompareStringW, CreateDirectoryA, CreateFileA, DeleteCriticalSection, DeleteFileA, EnterCriticalSection, ExitProcess, FileTimeToLocalFileTime, FileTimeToSystemTime, FindClose, FindFirstFileA, FindNextFileA, FlushFileBuffers, FreeEnvironmentStringsA, FreeEnvironmentStringsW, GetCPInfo, GetCommandLineA, GetCurrentDirectoryA, GetCurrentProcess, GetDriveTypeA, GetEnvironmentStrings, GetFileType, GetFullPathNameA, GetLastError, GetLocalTime, GetModuleFileNameA, GetModuleHandleA, GetProcAddress, GetStartupInfoA, GetStdHandle, GetStringTypeA, GetStringTypeW, GetSystemTime, GetSystemTimeAsFileTime, GetTimeZoneInformation, GetVersion, HeapAlloc, HeapCreate, HeapDestroy, HeapFree, HeapReAlloc, HeapSize, InitializeCriticalSection, IsBadCodePtr, IsBadReadPtr, IsBadWritePtr, LCMapStringA, LCMapStringW, LeaveCriticalSection, LoadLibraryA, MoveFileA, MultiByteToWideChar, RaiseException, ReadFile, RtlUnwind, SetConsoleCtrlHandler, SetEndOfFile, SetEnvironmentVariableA, SetFilePointer, SetHandleCount, SetStdHandle, SetUnhandledExceptionFilter, TerminateProcess, UnhandledExceptionFilter, VirtualAlloc, VirtualFree, WideCharToMultiByte, WriteFile.
<!-- /platform -->

## Code that only runs on an x86

Found by Ghidra, so the data inside `.text` (switch tables) doesn't count (`tools/ghidra/FindInstructions.java`):

- **MMX.** `UpdateDisplay` and `blankScreen` (copying and clearing the screen), `memclear` and `memfill`
  (`Lib/Routines.cpp`) and `DrawTransparent` (`Vfx/vfx_map_polygon.cpp`) have MMX loops. Each reads `Processor`,
  which `aSystem::start` sets with `cpuid`, and has a plain path beside the MMX one, with the same result: the port
  takes the plain path.
- **CPU detection.** `aSystem::start` (`0x00612c10`) checks for a Pentium with `pushfd`/`cpuid` and stops with
  "Pentium or better CPU required" without one; `GetProcessor` (`main.cpp`) names the CPU for the crash report.
- **The VFX library** (`vfx.lib`, 65 functions, 35 KB): the drawing primitives (shapes, lines, polygons, text, PCX,
  GIF), assembled from `vfxa.asm` and `vfx3d.asm`, whose source we don't have. The rebuild needs them in C++, from their
  behavior; the game's C++ around them (`Vfx/`, `Engine/`) ports as it is.
- **Port I/O.** `DebugColor` (`0x0074d510`, `LinkUp/SessionManager.cpp`) writes the VGA palette's port `0x3c8`. It
  would fault under Windows NT, but nothing calls it.
- **Breakpoints.** `int3` in `Fatal`, `Assert` and the "User Break" key in `handleEvent`, each after the player
  chooses to debug (`AssertTest`), and one in `ObjectQueueNode::render` (`0x0068ebc2`), reached when an object's
  name holds "TBlk" anywhere but at its start: a developer's check that would end the game without a debugger.
- **None of:** self-modifying code (no instruction writes into `.text`), `rdtsc`, FPU control-word changes in the
  game's code (the C runtime's conversions have them, and go with it), or timing loops that spin on the clock: the
  waits use `Sleep` and `WaitMessage`.

Each of these, and each group above, is a candidate in `docs/fixes.md`.

## Open questions

- **The timer thread.** Only `MouseTimer` runs (`SoundTimer` is never created). It shares the screen (the cursor,
  under `MouseCritSec`) and the sound channels (`SoundCritSec`) with the main thread. Whether the port keeps it as a
  thread is the porting-order question for MC1-12.
- **Multiplayer:** DirectPlay has no stand-in in SDL. What replaces it is a decision for later; `SessionManager`'s
  calls above are its whole interface.

## The C runtime's source comments (`src/crt`)

### `strnicmp.h`

- The C runtime's _strnicmp (MCX.EXE 0x00778650) in the "C" locale: compared as lower case, the difference of the first pair that differs.

### `strcmpi.h`

- The C runtime's _strcmpi (MCX.EXE 0x00778520) in the "C" locale: compared as lower case, the difference of the first pair that differs.
- The C runtime's tolower (MCX.EXE 0x00760519) in the "C" locale: 'A'..'Z' lowered, anything else (negative too) as it is.

### `fixed.h`

- "%.<precision>f" as VC6's printf writes it (_cftof): the number's first 17 significant digits, rounded half up on those digits (not on its exact value, as the C library here does), and a negative zero with no sign (docs/fit.md). Infinity and NaN are the digits "1#INF", "1#IND" (the x87's indefinite, negative) or "1#QNAN", rounded as digits are: "%.4f" of a quiet NaN is "1.#QNB", "%.2f" of infinity "1.#J" (docs/discoveries.md).
- d.dddddddddddddddde[+-]xx
- the digits kept

### `acos.h`

- The C runtime's acos with the game's own _matherr (docs/discoveries.md, "Sounds straight behind you"): what the original's acos gives for every input, out-of-range ones included. The platform's acos gives NaN past 1 and -1; the original's gives 0 or 3.14159265359, which a dot product of two unit vectors a hair past -1 reaches.
- MCX.EXE 2.99.7.2601 @ 0x0075a9a0 __matherr (main.cpp): the game's math error handler. For acos's domain error (its argument past 1 or -1, or NaN): 0 at 1 and above, 3.14159265359 (pi to the twelve places its source has, 0x400921fb54442eea) at -1 and below; 1, the value taken. Every other error: 0, the runtime's own answer kept (only acos's reaches it here). Its x87 compares count NaN as below both, so NaN gives 3.14159265359.
- MCX.EXE 2.99.7.2601 @ 0x007611e0 _acos (the runtime's x87 acos): inside -1..1, atan2 of sqrt((1+x)(1-x)) and x, each step at double precision as the x87 runs at 53 bits; exactly 1 or -1, 0 or pi; past them (infinities and NaN too), a domain error the game's _matherr answers.

### `ftol.h`

- The C runtime's _ftol (MCX.EXE 0x00760258), which the compiler calls for every float-to-int cast: truncated to a 64-bit integer (fistp qword) and the low 32 bits kept. So a value past 32 bits wraps (-3e9 gives 1294967296) and one past 64 bits or NaN gives 0 (the x87's 0x8000000000000000). docs/discoveries.md.

### `rand.h`

- The C runtime's rand and srand (MCX.EXE 0x00760417 _rand, 0x0076040d _srand): one seed for the whole game, the same numbers on every system (the platform's rand differs).
- the runtime's holdrand before any srand
- namespace crt

### `qsort.cpp`

- The C library's qsort, step for step as the exe's copy (docs/heaps.md, Sorting).
- 0x00761c1d: byte by byte, nothing when the two are the same.
- 0x00761bcf: for 8 items or fewer, the largest swapped to the end, again and again; of equal largest, the first.
- Quicksort on the middle item, swapped to the front; the smaller side next and the larger kept on a stack of 30; 8 items or fewer by shortsort.
- namespace
- Signed, as the original compares them (a jl).

### `qsort.h`

- The C library's qsort as Visual C++ 6 shipped it (libc.lib qsort.obj, linked into MCX.EXE). Equal items end up in the order its steps leave them, so the game's sorts give the original's order on ties (docs/heaps.md, Sorting).

### `assert.h`

- The C runtime's _assert (MCX.EXE 0x00761671): the original shows the failed test in a Windows message box (abort, retry, ignore). FIX (A): the port writes the same line to stderr and carries on, as "ignore".

### `clock.h`

- VC6's clock(): milliseconds since the program started (CLOCKS_PER_SEC 1000), from the display layer's GetTickCount (FIX (A): GetSystemTimeAsFileTime's in the original), so a test's clock moves it too.

### `x87.h`

- The NaN an x87 operation gives (docs/abl.md, "The interpreter"). An invalid operation (infinity minus infinity, zero times infinity) makes the "real indefinite", 0xffc00000 (a negative quiet NaN); ARM's default NaN is 0x7fc00000. With a NaN operand the x87 gives it back quieted, the one of larger significand when both are (ARM gives the first), the same on every machine this builds for.

### `x87cmp.h`

- The x87's float compares (fcom/fcomp, then the status word's C0 and C3), for the ports of the original's branches. A NaN on either side sets C0, C2 and C3 together: it is "below" and "equal" at once.
- `test ah, 0x01` after the compare: a is below b, or either is not a number.
- `test ah, 0x40`: a equals b, or either is not a number.
