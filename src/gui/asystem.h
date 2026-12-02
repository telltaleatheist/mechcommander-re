#pragma once
// The application shell (the original's G:\mcx\gui\Asystem.cpp and updisp.cpp): the program's start and end, the
// window and its messages, the main loop, the screen and its palette. Windows and DirectDraw are replaced by the
// display layer (gui/display.h, FIX (A)), which the SDL front end fills. docs/shell.md.
#include <cstdint>
#include <mutex>

#include "Vfx/vfx.h"
#include "gui/display.h"

class aCallback;
class PacketFile;
class UserHeap;
struct VFX_RGB;

// The game's screen size, in one place (MC1-22 widens it): what RealWinMain hands aSystem::start.
constexpr int16_t GAME_SCREEN_WIDTH = 640;
constexpr int16_t GAME_SCREEN_HEIGHT = 480;

// The application (0xb0c bytes in the original, an aObject: that base comes with MC1-40). Only the fields the shell
// uses, with the original's offsets.
class aSystem {
 public:
  bool directDraw = false;           // +0x4ac/+0x4b0 DirectDraw made (FIX (A): the display layer's window)
  bool primarySurface = false;       // +0x4b4 the full-screen surface (FIX (A): no surfaces)
  bool flipToGDIFlag = false;        // +0x4cc setFlipToGDI's -1
  int32_t field4c8 = -1;             // +0x4c8
  uint8_t palette[256 * 3] = {};     // +0x4d0 the colors as last set, before gamma
  int32_t gamma = 0;                 // +0x7d0 0 to 3: GammaColorTranslation applied that many times
  int32_t screenWidth = 0;           // +0x8fc
  int32_t screenHeight = 0;          // +0x900
  int32_t screenOffsetXValue = 0;    // +0x904 the window's place (WM_MOVE)
  int32_t screenOffsetYValue = 0;    // +0x908
  bool windowMade = false;           // +0x90c the window (FIX (A): the display layer's)
  int32_t numCallbacks = 0;          // +0x910
  aCallback* callbacks[99] = {};     // +0x914 run each frame
  int32_t fieldae0 = 0;              // +0xae0
  void* timerManager = nullptr;      // +0xae4 aTimerManager (MC1-40)
  uint32_t fieldae8 = 0;             // +0xae8
  void* smackerWindow = nullptr;     // +0xaec a movie in a window (MC1-17)
  void* smackerMovie = nullptr;      // +0xaf0 a movie on the whole screen (MC1-17)
  int32_t cursor = -1;               // +0xb08 the cursor shape shown, -1 none (MC1-39)

  virtual ~aSystem() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00614780 ?width@aSystem@@UAEJXZ (aSystem::width)
  virtual int32_t width() { return screenWidth; }
  // MCX.EXE 2.99.7.2601 @ 0x00614790 ?height@aSystem@@UAEJXZ (aSystem::height)
  virtual int32_t height() { return screenHeight; }

  // MCX.EXE 2.99.7.2601 @ 0x00612c10 ?start@aSystem@@QAEHPAX0PADHFF@Z (aSystem::start)
  int32_t start(void* instance, void* unused, char* commandLine, int32_t show, int16_t width, int16_t height);
  // MCX.EXE 2.99.7.2601 @ 0x00614490 ?run@aSystem@@QAEXXZ (aSystem::run)
  void run();
  // MCX.EXE 2.99.7.2601 @ 0x00613b70 ?stop@aSystem@@QAEXXZ (aSystem::stop)
  void stop();

  // MCX.EXE 2.99.7.2601 @ 0x0060db20 ?startupDirectDraw@aSystem@@QAEJJJJ@Z (aSystem::startupDirectDraw)
  int32_t startupDirectDraw(int32_t width, int32_t height, int32_t depth);
  // MCX.EXE 2.99.7.2601 @ 0x0060df40 ?resetDirectDraw@aSystem@@QAEJJJJ@Z (aSystem::resetDirectDraw)
  int32_t resetDirectDraw(int32_t width, int32_t height, int32_t depth);
  // MCX.EXE 2.99.7.2601 @ 0x0060e330 ?shutdownDirectDraw@aSystem@@QAEJXZ (aSystem::shutdownDirectDraw)
  int32_t shutdownDirectDraw();
  // MCX.EXE 2.99.7.2601 @ 0x0060e3d0 ?setFlipToGDI@aSystem@@QAEXXZ (aSystem::setFlipToGDI)
  void setFlipToGDI() { flipToGDIFlag = true; }
  // MCX.EXE 2.99.7.2601 @ 0x0060e3e0 ?clearFlipToGDI@aSystem@@QAEXXZ (aSystem::clearFlipToGDI)
  void clearFlipToGDI() { flipToGDIFlag = false; }
  // MCX.EXE 2.99.7.2601 @ 0x0060e3f0 ?flipToGDI@aSystem@@QAEXXZ (aSystem::flipToGDI): empty in the exe
  void flipToGDI() {}

  // MCX.EXE 2.99.7.2601 @ 0x006147a0 ?screenOffsetX@aSystem@@QAEJXZ (aSystem::screenOffsetX)
  int32_t screenOffsetX() { return screenOffsetXValue; }
  // MCX.EXE 2.99.7.2601 @ 0x006147b0 ?screenOffsetY@aSystem@@QAEJXZ (aSystem::screenOffsetY)
  int32_t screenOffsetY() { return screenOffsetYValue; }
  // MCX.EXE 2.99.7.2601 @ 0x006147d0 ?setScreenOffsetX@aSystem@@QAEXJ@Z (aSystem::setScreenOffsetX)
  void setScreenOffsetX(int32_t x) { screenOffsetXValue = x; }
  // MCX.EXE 2.99.7.2601 @ 0x006147e0 ?setScreenOffsetY@aSystem@@QAEXJ@Z (aSystem::setScreenOffsetY)
  void setScreenOffsetY(int32_t y) { screenOffsetYValue = y; }

  // MCX.EXE 2.99.7.2601 @ 0x006147f0 ?addCallback@aSystem@@QAEJPAVaCallback@@@Z (aSystem::addCallback)
  int32_t addCallback(aCallback* callback);
  // MCX.EXE 2.99.7.2601 @ 0x00614840 ?removeCallback@aSystem@@QAEJPAVaCallback@@@Z (aSystem::removeCallback)
  int32_t removeCallback(aCallback* callback);

  // MCX.EXE 2.99.7.2601 @ 0x00614a70 ?tweakDDPalette@aSystem@@QAEHHHPAUVFX_RGB@@H@Z (aSystem::tweakDDPalette)
  int32_t tweakDDPalette(int32_t first, int32_t count, const uint8_t* rgb, int32_t sixBit);
  // MCX.EXE 2.99.7.2601 @ 0x00614d60 ?gammaCorrectCurrentPalette@aSystem@@QAEXXZ (aSystem::gammaCorrectCurrentPalette)
  void gammaCorrectCurrentPalette();
  // MCX.EXE 2.99.7.2601 @ 0x00614da0 ?gammaCorrectCurrentPalette@aSystem@@QAEXJ@Z (aSystem::gammaCorrectCurrentPalette)
  void gammaCorrectCurrentPalette(int32_t level);
  // MCX.EXE 2.99.7.2601 @ 0x00614f90 ?fadeDownCurrentPalette@aSystem@@QAEXXZ (aSystem::fadeDownCurrentPalette)
  void fadeDownCurrentPalette();
  // MCX.EXE 2.99.7.2601 @ 0x006151c0 ?activatePalette@aSystem@@QAEXPAEHH@Z (aSystem::activatePalette)
  void activatePalette(const uint8_t* rgb, int32_t first, int32_t count);
  // MCX.EXE 2.99.7.2601 @ 0x00615400 ?activatePaletteFromGIF@aSystem@@QAEXPAD@Z (aSystem::activatePaletteFromGIF)
  void activatePaletteFromGIF(const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x00615510 ?activateSmackerPalette@aSystem@@QAEXPAE@Z (aSystem::activateSmackerPalette)
  void activateSmackerPalette(const uint8_t* rgb) { tweakDDPalette(0, 0x100, rgb, 0); }
};

// MCX.EXE 2.99.7.2601 @ 0x007aae80 ?application@@3PAVaSystem@@A
extern aSystem* application;

// The screen and the window (Asystem.cpp, updisp.cpp), at their original addresses.
struct ShellState {
  int32_t displayWidth = 0;          // 0x007a9e70
  int32_t displayHeight = 0;         // 0x007aa920
  int32_t gFullScreen = 0;           // 0x007ab0e4
  int32_t gOutputReady = 0;          // 0x007ab108
  int32_t gWidth = 0x280;            // 0x00789f70
  int32_t gHeight = 0x1e0;           // 0x00789f74
  int32_t gBitDepth = 8;             // 0x00789f78
  int32_t gBackbuffers = 0;          // 0x007ab0d4
  int32_t gWinWidth = 0;             // 0x007aaee8 the window's client size (WM_SIZE)
  int32_t gWinHeight = 0;            // 0x007a9f04
  int32_t applicationActive = -1;    // 0x00789f7c
  int32_t allowMagicWindowSwitching = -1;  // 0x0078a08c Alt+Enter switches window and full screen
  int32_t savedPosition = 0;         // 0x007ab110
  uint8_t* offScreenPointer = nullptr;  // 0x007ab104 the screen: gWidth by gHeight bytes, top row first
  // The palette as the screen shows it: LogicalPalette's entries (0x007aa3c4, R G B flags) and the DIB section's
  // color table (0x007a9fb8, B G R 0). Full screen shows the first, a window the second.
  uint8_t paletteEntries[256 * 4] = {};
  uint8_t dibColors[256 * 4] = {};
  int32_t lockActive = 0;            // 0x007ab11c
  int32_t agLocked = 0;              // 0x007bbbb8
  int32_t inMouseCritSec = 0;        // 0x007bbbb0
  int32_t takeScreenShot = 0;        // 0x007ab124
  int32_t shotNum = 0;               // 0x007bbbc4
  char gifName[80] = {};             // 0x007bbaac
  int32_t keepScreenBlack = 0;       // 0x007bbbcc
  int32_t andyFramerate = 0;         // 0x007bbba4
  float frameRateArray[0x200] = {};  // 0x007ab2a8
  uint32_t frPointer = 0;            // 0x007bbba8
  float frameRate = 0;               // 0x007a9f08
  float frameLength = 0.05f;         // 0x00794730
  int32_t lockFrameRate = 0;         // 0x007ab118
  uint64_t countsPerSecond = 0;      // 0x007aa7c8
  uint64_t startTime = 0;            // 0x007aaee0
  uint64_t stopTime = 0;             // 0x007a9e68
  uint64_t prevStart = 0;            // 0x007ab0d8
  int32_t movieOver = 0;             // 0x007ab294
  int32_t escapedSmackerMovie = 0;   // 0x007ab204
  int32_t globalGameSegment = 0;     // 0x007ab15c -mission's number
  char* startupPakFile = nullptr;    // 0x007ab210 -load's file
  int32_t processor = 0;             // 0x007ab10c 1 a Pentium, 2 with MMX (FIX (A): always 1)
  // The palette activatePalette holds until the next frame (0x007ab1ec, 0x007ab1f0, 0x007ab1f4).
  uint8_t* paletteRgb = nullptr;
  int32_t globalEntries = 0;
  int32_t globalFirst = 0;
};
extern ShellState shell;

// MCX.EXE 2.99.7.2601 @ 0x00789f8c ?GammaColorTranslation@@3PAEA
extern const uint8_t GammaColorTranslation[256];

// The paths RealWinMain sets (the rest of the game's paths come from systemInit).
extern char savePath[80];       // 0x007aa828
extern char directXPath[80];    // 0x007aaf90
extern char terrainPath[80];    // 0x007aa8d0
extern char artPath[80];        // 0x007ab080
extern char fontPath[80];
extern char soundPath[80];
extern char spritePath[80];     // 0x007aada0
extern char interfacePath[80];
extern char paletteName[80];
extern char appName[80];        // 0x007aa9a0
extern char WindowTitle[80];    // 0x007f050c
extern UserHeap* guiHeap;       // 0x007aae78
extern uint32_t systemHeapSize; // 0x00789f84
extern uint32_t guiHeapSize;    // 0x00789f88
extern PacketFile* artFile;     // 0x007ab20c

// The game's three entry points, which the shell hands over to (HonorB.cpp: step 6 of the porting order). Hooks
// until then; a debug start fills them (docs/shell.md). systemInit reads the game's settings and opens its
// FastFiles; userInit builds its first screen (non-zero: start fails); userDestroy undoes it.
struct GameHooks {
  void (*systemInit)() = nullptr;
  int32_t (*userInit)() = nullptr;
  void (*userDestroy)() = nullptr;
  // StartMultiplayerGame 0x006106a0 (-network): MC1 multiplayer, later.
  int32_t (*startMultiplayerGame)(char* address) = nullptr;
  // screenWindow's children drawing themselves each frame (vtable 200, MC1-40): until then, this.
  void (*drawScreen)() = nullptr;
  // The callbacks run each frame (aCallback's exec, MC1-40): until then, each is called through this.
  void (*runCallback)(aCallback* callback) = nullptr;
};
extern GameHooks gameHooks;

// MCX.EXE 2.99.7.2601 @ 0x0075f760 _WinMain@16 (WinMain)
// FIX (A): the command line as Windows gives it (the program's name left out); the registry and imagehlp setup go.
int WinMain(char* commandLine);
// MCX.EXE 2.99.7.2601 @ 0x00610be0 ?RealWinMain@@YAHPAUHINSTANCE__@@0PADH@Z (RealWinMain)
int RealWinMain(void* instance, void* previous, char* commandLine, int show);
// MCX.EXE 2.99.7.2601 @ 0x00610940 ?ParseCommandLine@@YAXPAD@Z (ParseCommandLine)
void ParseCommandLine(char* commandLine);
// MCX.EXE 2.99.7.2601 @ 0x00612080 ?WndProc@@YGJPAUHWND__@@IIJ@Z (WndProc)
intptr_t WndProc(uint32_t message, uintptr_t wParam, intptr_t lParam);
// MCX.EXE 2.99.7.2601 @ 0x006125d0 ?InitWindowMode@@YAXXZ (InitWindowMode)
void InitWindowMode();
// MCX.EXE 2.99.7.2601 @ 0x00612710 ?InitFullScreen@@YAXXZ (InitFullScreen)
void InitFullScreen();
// MCX.EXE 2.99.7.2601 @ 0x00610450 ?aLockScreen@@YAJXZ (aLockScreen)
int32_t aLockScreen();
// MCX.EXE 2.99.7.2601 @ 0x00610530 ?aUnlockScreen@@YAJXZ (aUnlockScreen)
int32_t aUnlockScreen();
// MCX.EXE 2.99.7.2601 @ 0x0061e2e0 ?UpdateDisplay@@YAJHHJHJ@Z (UpdateDisplay)
int32_t UpdateDisplay(int32_t screenShot, int32_t noise, int32_t noiseOdds, int32_t connecting, int32_t connectTime);
// MCX.EXE 2.99.7.2601 @ 0x0061e080 ?blankScreen@@YAXXZ (blankScreen)
void blankScreen();
// MCX.EXE 2.99.7.2601 @ 0x0061f2f0 ?LockScreen@@YAHXZ (LockScreen)
int32_t LockScreen();
// MCX.EXE 2.99.7.2601 @ 0x0061f3f0 ?UnLockScreen@@YAXXZ (UnLockScreen)
void UnLockScreen();

// MouseCritSec (0x007bbb90): the mouse thread's lock, with UpdateDisplay and the mode switches. The thread comes
// with MC1-39.
std::recursive_mutex& mouseCritSec();

// MCX.EXE 2.99.7.2601 @ 0x00644b80 ?RollDice@@YAHJ@Z (RollDice)
int32_t RollDice(int32_t percent);
// MCX.EXE 2.99.7.2601 @ 0x006440b0 ?GeneralMsg@@YAXPAD@Z (GeneralMsg)
void GeneralMsg(const char* message);
// MCX.EXE 2.99.7.2601 @ 0x006440d0 ?FatalMsg@@YAXPAD@Z (FatalMsg)
void FatalMsg(const char* message);
extern uint8_t* connectShape;  // 0x0080943c
class Font;
extern Font* lineFont;         // 0x007aa824

// The screen's pane: aPort::frame(screenPort) until aPort comes (MC1-40); the whole screen buffer.
PANE* screenFrame();
