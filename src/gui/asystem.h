#pragma once
// The application shell (the original's G:\mcx\gui\Asystem.cpp and updisp.cpp): the program's start and end, the
// window and its messages, the main loop, the screen and its palette. Windows and DirectDraw are replaced by the
// display layer (gui/display.h, FIX (A)), which the SDL front end fills. docs/shell.md.
#include <cstddef>
#include <cstdint>
#include <mutex>

#include "Vfx/vfx.h"
#include "gui/aobject.h"
#include "gui/display.h"

class Camera;
class aCallback;
class aSmackerWindow;
class aTimerManager;
class PacketFile;
class UserHeap;
struct VFX_RGB;
struct vector_2d;
namespace gdi {
struct BitmapInfo;
struct Bitmap;
struct Palette;
}  // namespace gdi

// The game's screen size, in one place (MC1-22 widens it): what RealWinMain hands aSystem::start.
constexpr int16_t GAME_SCREEN_WIDTH = 640;
constexpr int16_t GAME_SCREEN_HEIGHT = 480;

// The application (0xb0c bytes in the original): an aObject (its vtable aObject's with width and height its own),
// though it is never initialized as one. Only the fields the shell uses, with the original's offsets.
class aSystem : public aObject {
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
  aObject* grabbedObjectValue = nullptr;  // +0xaa0 the object that has the mouse (grab)
  aObject* textObjectValue = nullptr;     // +0xaa4 the text box that has the keys (setText)
  aObject* currentObjectValue = nullptr;  // +0xaa8 the object under the cursor
  aObject* modalObjectValue = nullptr;    // +0xaac
  int32_t cursorType = 0;            // +0xadc the cursor asked for (SetCurrentCursor)
  int32_t fieldae0 = 0;              // +0xae0 -1: the cursor hidden (showCursor), SetCurrentCursor does nothing
  aTimerManager* timerManager = nullptr;  // +0xae4
  uint32_t fieldae8 = 0;             // +0xae8
  aSmackerWindow* smackerWindow = nullptr;  // +0xaec the movie the screen shows alone (startSmackerMovie's last)
  aSmackerWindow* smackerMovie = nullptr;   // +0xaf0 never set in this exe; ended and cleared as +0xaec is
  aSmackerWindow* openingMovie = nullptr;   // +0xaf4 aOpeningSmackerWindow::init's (never called)
  int32_t scrollLeft = 0;            // +0xaf8 the screen's edges where the map scrolls (setScrollRect)
  int32_t scrollTop = 0;             // +0xafc
  int32_t scrollRight = 0;           // +0xb00
  int32_t scrollBottom = 0;          // +0xb04
  int32_t cursor = -1;               // +0xb08 the cursor shape shown (cursorShapes), -1 none

  // The program's heap, not aObject's guiHeap (WinMain makes it before the heaps, and frees it after).
  static void* operator new(size_t size) { return ::operator new(size); }
  static void operator delete(void* p) { ::operator delete(p); }
  // MCX.EXE 2.99.7.2601 @ 0x00610f50 ??_GaSystem@@UAEPAXI@Z (aSystem::`vector deleting destructor')
  ~aSystem() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x00614780 ?width@aSystem@@UAEJXZ (aSystem::width)
  int32_t width() override { return screenWidth; }
  // MCX.EXE 2.99.7.2601 @ 0x00614790 ?height@aSystem@@UAEJXZ (aSystem::height)
  int32_t height() override { return screenHeight; }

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

  // MCX.EXE 2.99.7.2601 @ 0x0060e400 ?setScrollRect@aSystem@@QAEXXZ (aSystem::setScrollRect)
  void setScrollRect();
  // MCX.EXE 2.99.7.2601 @ 0x00615690 ?SetCurrentCursor@aSystem@@QAEXW4CursorType@@@Z (aSystem::SetCurrentCursor)
  void SetCurrentCursor(int32_t type);
  // MCX.EXE 2.99.7.2601 @ 0x00615730 ?showCursor@aSystem@@QAEXH@Z (aSystem::showCursor)
  void showCursor(int32_t show);
  // MCX.EXE 2.99.7.2601 @ 0x006148d0 ?setModalObject@aSystem@@QAEXPAVaObject@@@Z (aSystem::setModalObject)
  void setModalObject(aObject* object);
  // MCX.EXE 2.99.7.2601 @ 0x006148f0 ?modalObject@aSystem@@QAEPAVaObject@@XZ (aSystem::modalObject)
  aObject* modalObject() { return modalObjectValue; }
  // MCX.EXE 2.99.7.2601 @ 0x00614900 ?clearModal@aSystem@@QAEXXZ (aSystem::clearModal)
  void clearModal() { modalObjectValue = nullptr; }
  // MCX.EXE 2.99.7.2601 @ 0x00614910 ?grab@aSystem@@QAEXPAVaObject@@@Z (aSystem::grab)
  void grab(aObject* object);
  // MCX.EXE 2.99.7.2601 @ 0x00614970 ?setText@aSystem@@QAEXPAVaObject@@@Z (aSystem::setText)
  void setText(aObject* object);
  // MCX.EXE 2.99.7.2601 @ 0x006149d0 ?setCurrentObject@aSystem@@QAEXPAVaObject@@@Z (aSystem::setCurrentObject)
  void setCurrentObject(aObject* object) { currentObjectValue = object; }
  // MCX.EXE 2.99.7.2601 @ 0x006149e0 ?release@aSystem@@QAEXXZ (aSystem::release)
  void release();
  // MCX.EXE 2.99.7.2601 @ 0x006149f0 ?releaseText@aSystem@@QAEXXZ (aSystem::releaseText)
  void releaseText();
  // MCX.EXE 2.99.7.2601 @ 0x00614a40 ?grabbedObject@aSystem@@QAEPAVaObject@@XZ (aSystem::grabbedObject)
  aObject* grabbedObject() { return grabbedObjectValue; }
  // MCX.EXE 2.99.7.2601 @ 0x00614a50 ?textObject@aSystem@@QAEPAVaObject@@XZ (aSystem::textObject)
  aObject* textObject() { return textObjectValue; }
  // MCX.EXE 2.99.7.2601 @ 0x00614a60 ?currentObject@aSystem@@QAEPAVaObject@@XZ (aSystem::currentObject)
  aObject* currentObject() { return currentObjectValue; }
  // MCX.EXE 2.99.7.2601 @ 0x006147c0 ?window@aSystem@@QAEPAUHWND__@@XZ (aSystem::window): the window's handle
  // (FIX (A): whether the display layer's window is there).
  bool window() { return windowMade; }

  // MCX.EXE 2.99.7.2601 @ 0x006147f0 ?addCallback@aSystem@@QAEJPAVaCallback@@@Z (aSystem::addCallback)
  int32_t addCallback(aCallback* callback);
  // MCX.EXE 2.99.7.2601 @ 0x00614840 ?removeCallback@aSystem@@QAEJPAVaCallback@@@Z (aSystem::removeCallback)
  int32_t removeCallback(aCallback* callback);

  // The timer manager's, under the mouse's lock while its thread runs (gui/atimer.h).
  // MCX.EXE 2.99.7.2601 @ 0x00615530 ?AddTimer@aSystem@@QAEJPAVaObject@@FJJJH@Z (aSystem::AddTimer)
  int32_t AddTimer(aObject* object, int16_t id, int32_t interval, int32_t eventType, int32_t param,
                   int32_t scenarioTimed);
  // MCX.EXE 2.99.7.2601 @ 0x00615590 ?AddUniqueTimer@aSystem@@QAEJPAVaObject@@FJJJH@Z (aSystem::AddUniqueTimer)
  int32_t AddUniqueTimer(aObject* object, int16_t id, int32_t interval, int32_t eventType, int32_t param,
                         int32_t scenarioTimed);
  // MCX.EXE 2.99.7.2601 @ 0x006155f0 ?RemoveTimer@aSystem@@QAEXPAVaObject@@F@Z (aSystem::RemoveTimer)
  void RemoveTimer(aObject* object, int16_t id);
  // MCX.EXE 2.99.7.2601 @ 0x00615640 ?RemoveTimers@aSystem@@QAEXPAVaObject@@@Z (aSystem::RemoveTimers)
  void RemoveTimers(aObject* object);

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
  // MCX.EXE 2.99.7.2601 @ 0x00615240 ?activatePaletteFromTGA@aSystem@@QAEXPAD@Z (aSystem::activatePaletteFromTGA)
  void activatePaletteFromTGA(const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x00614390 ?startSmackerMovie@aSystem@@QAEJPADKPAVaObject@@H@Z (aSystem::startSmackerMovie)
  int32_t startSmackerMovie(const char* name, uint32_t flags, aObject* window, int32_t fullScreen);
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
  // FIX (A): the primary surface full screen (what the display shows; each frame copied onto it as the flip did, and
  // the cursor redrawn on it between frames by MouseTimer). None in a window.
  uint8_t* primaryPointer = nullptr;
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
  uint32_t scrollWait = 0;           // 0x007ab12c GetTickCount when the cursor reached the screen's edge (ScrollScreen)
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
// 0x007aae88 the pilots' profiles (system.cfg's profilePath): systemInit's default here until it reads it.
extern char profilePath[80];
extern char CDspritePath[80];   // 0x007aa878 the CD's sprites, the cursors' second place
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
  // Whether the logistics screen is up (globalLogPtr 0x00808634): UpdateDisplay wipes the screen first.
  bool (*logisticsUp)() = nullptr;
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

// The shell's palette helpers (never called; preserved): docs/gui.md, "The shell's palette helpers". GDI's handles
// are the port's stand-ins (gui/gdi.h, FIX (A)).
// MCX.EXE 2.99.7.2601 @ 0x00610070 ?createDIBSection@@YAJJJAAPAUtagBITMAPINFO@@AAPAUHBITMAP__@@AAPAE@Z (createDIBSection)
int32_t createDIBSection(int32_t width, int32_t height, gdi::BitmapInfo*& info, gdi::Bitmap*& bitmap, uint8_t*& bits);
// MCX.EXE 2.99.7.2601 @ 0x00610140 ?CreatePaletteFromGIF@@YAPAUHPALETTE__@@PAD@Z (CreatePaletteFromGIF)
gdi::Palette* CreatePaletteFromGIF(const char* name);
// MCX.EXE 2.99.7.2601 @ 0x006102f0 ?CreatePaletteFromRAM@@YAPAUHPALETTE__@@PAX@Z (CreatePaletteFromRAM)
gdi::Palette* CreatePaletteFromRAM(const void* colors);
// MCX.EXE 2.99.7.2601 @ 0x00610380 ?CreateSmackPaletteFromRAM@@YAPAUHPALETTE__@@PAX@Z (CreateSmackPaletteFromRAM)
gdi::Palette* CreateSmackPaletteFromRAM(const void* colors);
// MCX.EXE 2.99.7.2601 @ 0x00612a60 ?GetPaletteFromArt@@YAPAUVFX_RGB@@PAD@Z (GetPaletteFromArt)
VFX_RGB* GetPaletteFromArt(const char* name);
// MCX.EXE 2.99.7.2601 @ 0x00610b30 ?parseCommandLine@@YAJPADJ0J@Z (parseCommandLine)
int32_t parseCommandLine(const char* line, int32_t index, char* word, int32_t size);

// What ScrollScreen reads of the interface (theInterface, InterfaceObject: step 5).
struct InterfaceScroll {
  int32_t viewDirection = -1;  // +0x10 the view scrolled by the keys: 0 up, on clockwise to 7 up-left; else the mouse
  int32_t mapDirection = -1;   // +0x14 the tactical map's, the same; -1 none
  int16_t viewSpeed = 0;       // +0xaa the view's step at 15 frames a second
  int16_t mapStep = 0;         // +0xac the tactical map's step
  int16_t edgeWait = 0;        // +0xae milliseconds the cursor stays at an edge before the view moves on
};
// ScrollScreen's reach into what step 5 ports: hooks until then.
struct ScrollHooks {
  InterfaceScroll (*interfaceScroll)() = nullptr;
  // mainHolder's camera (its vtable +0x154, the camera's window, then that window's +0x100); nullptr for none.
  Camera* (*mainCamera)() = nullptr;
  // The camera's view window's (+0xdc) point at +0x4c0, which the scroll keeps on the same place of the map.
  vector_2d* (*viewPoint)(Camera* camera) = nullptr;
  // TacticalMap::scrollMap(Terrain::terrainTacticalMap, dx, dy).
  void (*scrollTacticalMap)(int32_t dx, int32_t dy) = nullptr;
};
extern ScrollHooks scrollHooks;
// MCX.EXE 2.99.7.2601 @ 0x00611cd0 ?ScrollScreen@@YAXXZ (ScrollScreen)
void ScrollScreen();

// MouseCritSec (0x007bbb88): the mouse thread's lock (MouseTimer), with UpdateDisplay and the mode switches.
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

// The screen's pane: screenPort's frame (aPort::frame(screenPort) in the original), its pixels the screen buffer
// once aLockScreen has run. Before start makes screenPort, a pane of the port's own on the buffer (FIX (A)).
PANE* screenFrame();

class aButton;

// One or two panes held side by side (or one above the other) when tiled, else the active one alone, each sized to
// share the holder (the original's aSystem.h, Asystem.cpp). No vtable or constructor of its own: aEmptyTitleWindow
// (the camera's window) is the one made. 0x4c0 bytes.
class aHolderObject : public aObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00616180 ?init@aHolderObject@@UAEJJJJJPAD@Z (aHolderObject::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006162c0 ?destroy@aHolderObject@@UAEXXZ (aHolderObject::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006162e0 ?display@aHolderObject@@UAEXXZ (aHolderObject::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x00616330 ?resize@aHolderObject@@UAEXJJ@Z (aHolderObject::resize)
  void resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x0061d6d0 ?removeChild@aHolderObject@@UAEXPAVaObject@@@Z (aHolderObject::removeChild)
  void removeChild(aObject* child) override;
  // MCX.EXE 2.99.7.2601 @ 0x0061d6b0 ?drawFramed@aHolderObject@@UAEXHH@Z (aHolderObject::drawFramed)
  void drawFramed(int32_t, int32_t) override {}
  using aObject::drawBox;
  // MCX.EXE 2.99.7.2601 @ 0x0061d6c0 ?drawBox@aHolderObject@@UAEXEJJJJ@Z (aHolderObject::drawBox)
  void drawBox(uint8_t, int32_t, int32_t, int32_t, int32_t) override {}

  // Its own slots, after aObject's 77 (+0x134 on).
  // MCX.EXE 2.99.7.2601 @ 0x006165f0 ?SetTiled@aHolderObject@@UAEXH@Z (aHolderObject::SetTiled)
  virtual void SetTiled(int32_t on);
  // MCX.EXE 2.99.7.2601 @ 0x0061d710 ?GetTiled@aHolderObject@@UAEHXZ (aHolderObject::GetTiled)
  virtual int32_t GetTiled() { return tiled; }
  // MCX.EXE 2.99.7.2601 @ 0x006163c0 ?Retile@aHolderObject@@UAEXXZ (aHolderObject::Retile)
  virtual void Retile();
  // MCX.EXE 2.99.7.2601 @ 0x0061d720 ?SetVertical@aHolderObject@@UAEXH@Z (aHolderObject::SetVertical)
  virtual void SetVertical(int32_t on) {
    vertical = on;
    Retile();
  }
  // MCX.EXE 2.99.7.2601 @ 0x0061d740 ?GetVertical@aHolderObject@@UAEHXZ (aHolderObject::GetVertical)
  virtual int32_t GetVertical() { return vertical; }
  // MCX.EXE 2.99.7.2601 @ 0x006164e0 ?AddPane@aHolderObject@@UAEXPAVaObject@@@Z (aHolderObject::AddPane)
  virtual void AddPane(aObject* pane);
  // MCX.EXE 2.99.7.2601 @ 0x00616550 ?RemovePane@aHolderObject@@UAEXPAVaObject@@@Z (aHolderObject::RemovePane)
  virtual void RemovePane(aObject* pane);
  // MCX.EXE 2.99.7.2601 @ 0x0061d750 ?GetPane@aHolderObject@@UAEPAVaObject@@D@Z (aHolderObject::GetPane)
  virtual aObject* GetPane(int8_t which) { return which >= 0 && which < 2 ? panes[which] : nullptr; }
  // MCX.EXE 2.99.7.2601 @ 0x0061d780 ?GetActivePane@aHolderObject@@UAEPAVaObject@@XZ (aHolderObject::GetActivePane)
  virtual aObject* GetActivePane();
  // MCX.EXE 2.99.7.2601 @ 0x0061d7a0 ?GetInactivePane@aHolderObject@@UAEPAVaObject@@XZ
  // (aHolderObject::GetInactivePane)
  virtual aObject* GetInactivePane();
  // MCX.EXE 2.99.7.2601 @ 0x0061d7c0 ?GetActivePaneNumber@aHolderObject@@UAEDXZ (aHolderObject::GetActivePaneNumber)
  virtual int8_t GetActivePaneNumber() { return activePane; }
  // MCX.EXE 2.99.7.2601 @ 0x006165c0 ?SetActivePane@aHolderObject@@UAEXPAVaObject@@@Z (aHolderObject::SetActivePane)
  virtual void SetActivePane(aObject* pane) { activePane = pane == panes[1] ? 1 : 0; }
  // MCX.EXE 2.99.7.2601 @ 0x0061d7d0 ?SetActivePaneNumber@aHolderObject@@UAEXD@Z
  // (aHolderObject::SetActivePaneNumber)
  virtual void SetActivePaneNumber(int8_t which);

  aObject* panes[2] = {};   // +0x4ac
  int32_t tiled = 0;        // +0x4b4 both panes shown
  int8_t activePane = 0;    // +0x4b8 -1: none (init)
  int32_t vertical = 0;     // +0x4bc tiled side by side, else one above the other
};

// The version box (Ctrl+Alt+V with cheats on): a line of text in whiteFont above a button that closes it
// (DestroyVersion), in the middle of the screen. Vtable 0x0077b03c, 0x4b0 bytes.
class aMessageBox : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4b0); }
  aMessageBox() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00611790 ??_EaMessageBox@@UAEPAXI@Z (aMessageBox::`vector_deleting_destructor')
  ~aMessageBox() override = default;
  using aObject::init;
  // MCX.EXE 2.99.7.2601 @ 0x00616660 ?init@aMessageBox@@QAEJPAD@Z (aMessageBox::init)
  int32_t init(const char* text);
  // MCX.EXE 2.99.7.2601 @ 0x00616820 ?destroy@aMessageBox@@UAEXXZ (aMessageBox::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0061ded0 ?handleEvent@aMessageBox@@UAEXPAVaEvent@@@Z (aMessageBox::handleEvent)
  void handleEvent(aEvent* event) override;

  aButton* button = nullptr;  // +0x4ac
};
