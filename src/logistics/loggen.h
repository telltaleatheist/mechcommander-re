#pragma once
#include <cstddef>
#include <cstdint>

#include "gui/events.h"
#include "gui/scrlpane.h"
#include "logistics/lport.h"

class FitIniFile;
class GenericScreen;

// Stand-ins for functions of other stories; docs/logistics.md, L2.
// The real calls the hooks below default to. FIX (A): docs/fixes.md (LogGenHooks).
int32_t logPlaySample(uint32_t bite);  // SoundSystem::playDigitalSample 0x0073a6f0 (bite, 1, 0, 0, 0)
int32_t logUpdateDisplay();            // UpdateDisplay 0x0061e2e0 (0, 0, 0, 0, 0)
void logActivatePalette(const uint8_t* rgb, int32_t first, int32_t count);  // aSystem::activatePalette 0x006151c0
void logActivateGamePalette(int32_t a, int32_t b);                          // Palette::activate 0x006b2ac0 on gamePalette

// The fields of *globalLogPtr (Logistics, L13) the generic screens read. FIX (A): docs/fixes.md (LogisticsFields).
struct LogisticsFields {
  int32_t missionNumber = -1;        // +0x0c
  aObject* currentScreen = nullptr;  // +0x4b4
  aObject* mainScreen = nullptr;     // +0x4cc
  aObject* fileScreenA = nullptr;    // +0x4d4
  aObject* fileScreenB = nullptr;    // +0x4d8
  aObject* fileScreenC = nullptr;    // +0x4dc
};
extern LogisticsFields logFields;

// The routines GenericScreen::init takes for its buttons' "Callback" 0 to 11 (the cases of 0x006e3a10).
// FIX (A): docs/fixes.md (GenericScreenCallbacks).
struct GenericScreenCallbacks {
  void (*newCampaign)() = nullptr;     // 0 NewMCXCampaign
  void (*saveScreen)() = nullptr;      // 1 SaveScreen
  void (*loadScreen)() = nullptr;      // 2 LoadScreen
  void (*showPreferences)() = nullptr; // 3 ShowPreferences
  void (*connectScreen)() = nullptr;   // 4 ConnectScreen
  void (*replayCinema)() = nullptr;    // 5 ReplayCinema
  void (*returnToGame)() = nullptr;    // 6 ReturnToGame
  void (*gameOverMan)() = nullptr;     // 7 GameOverMan
  void (*loadGame)() = nullptr;        // 8 LoadGame
  void (*saveGame)() = nullptr;        // 9 SaveGame
  void (*deleteGame)() = nullptr;      // 10 DeleteGame
};
extern GenericScreenCallbacks genericScreenCallbacks;

extern int32_t LoadingSolo;  // 0x00808660 (logmain.obj)

struct LogGenHooks {
  void (*cancel)() = nullptr;  // stands for Cancel 0x00703650
  uint32_t (*caretBlinkTime)() = nullptr;  // stands for GetCaretBlinkTime (the caret's 530 ms when unset)
  int32_t (*playSample)(uint32_t bite) = logPlaySample;  // stands for SoundSystem::playDigitalSample 0x0073a6f0
  int32_t (*updateDisplay)() = logUpdateDisplay;         // stands for UpdateDisplay 0x0061e2e0
  void (*activatePalette)(const uint8_t* rgb, int32_t first, int32_t count) = logActivatePalette;  // stands for aSystem::activatePalette 0x006151c0
  void (*activateGamePalette)(int32_t a, int32_t b) = logActivateGamePalette;  // stands for Palette::activate 0x006b2ac0
};
extern LogGenHooks logGenHooks;

// A session in the game list: SessionManager::GetSessions' FIDPSession's guid (+0xc), maximum (+0x2c), players (+0x30)
// and name (+0x34); players is GetPlayers' count (+0x8).
struct GameListSession {
  uint32_t guid[4];
  int32_t maxPlayers;
  int32_t numPlayers;
  const char* name;
  int32_t playerCount;
};
struct GameListHooks {
  int32_t (*sessions)(GameListSession* out, int32_t max) = nullptr;  // stands for SessionManager::GetSessions 0x0074f6b0
  bool (*findSession)(const uint32_t guid[4], GameListSession* out) = nullptr;  // stands for FindMatchingSession
};
extern GameListHooks gameListHooks;

extern const char* EmptyFile;  // 0x0080864c
extern uint32_t deletedSessions[64][4];  // 0x008080d0
extern int32_t nextDeletedSession;       // 0x008080d0's count

// vtable 0x00781aa4
class aFont;
class lCallback : public aCallback {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006e4b30 ?operator new@lCallback@@SAPAXI@Z (lCallback::operator new): from the logistics heap
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006e4b50 ?operator delete@lCallback@@SAXPAX@Z (lCallback::operator delete)
  static void operator delete(void* block);
};

// vtable 0x007816f0
class lButton : public lObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4e4); }
  // MCX.EXE 2.99.7.2601 @ 0x006e0750 ??_GlButton@@UAEPAXI@Z (lButton::`vector deleting destructor')
  ~lButton() override { lButton::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006e4420 ?init@lButton@@UAEJJJJJPAD@Z (lButton::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006e44e0 ?destroy@lButton@@UAEXXZ (lButton::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e49d0 ?draw@lButton@@UAEXXZ (lButton::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e4930 ?handleEvent@lButton@@UAEXPAVaEvent@@@Z (lButton::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x006e4af0 ?enter@lButton@@UAEXXZ (lButton::enter)
  void enter() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e0690 ?leave@lButton@@UAEXXZ (lButton::leave)
  void leave() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e06b0 ?getUpPicture@lButton@@UAEPAVlPort@@XZ (lButton::getUpPicture)
  virtual lPort* getUpPicture() { return upPicture; }
  // MCX.EXE 2.99.7.2601 @ 0x006e06c0 ?getOverPicture@lButton@@UAEPAVlPort@@XZ (lButton::getOverPicture)
  virtual lPort* getOverPicture() { return overPicture; }
  // MCX.EXE 2.99.7.2601 @ 0x006e06d0 ?getDownPicture@lButton@@UAEPAVlPort@@XZ (lButton::getDownPicture)
  virtual lPort* getDownPicture() { return downPicture; }
  // MCX.EXE 2.99.7.2601 @ 0x006e06e0 ?getGrayPicture@lButton@@UAEPAVlPort@@XZ (lButton::getGrayPicture)
  virtual lPort* getGrayPicture() { return grayPicture; }
  // MCX.EXE 2.99.7.2601 @ 0x006e06f0 ?callback@lButton@@UAEPAVlCallback@@XZ (lButton::callback)
  virtual lCallback* callback() { return callbackValue; }

  // MCX.EXE 2.99.7.2601 @ 0x006e4600 ?setUpPicture@lButton@@QAEJPAD@Z (lButton::setUpPicture)
  int32_t setUpPicture(const char* fileName);
  // MCX.EXE 2.99.7.2601 @ 0x006e46f0 ?setOverPicture@lButton@@QAEJPAD@Z (lButton::setOverPicture)
  int32_t setOverPicture(const char* fileName);
  // MCX.EXE 2.99.7.2601 @ 0x006e47b0 ?setGrayPicture@lButton@@QAEJPAD@Z (lButton::setGrayPicture)
  int32_t setGrayPicture(const char* fileName);
  // MCX.EXE 2.99.7.2601 @ 0x006e4870 ?setDownPicture@lButton@@QAEJPAD@Z (lButton::setDownPicture)
  int32_t setDownPicture(const char* fileName);

  int32_t pressed = 0;            // +0x4bc
  lPort* upPicture = nullptr;     // +0x4c0
  lPort* downPicture = nullptr;   // +0x4c4
  lPort* grayPicture = nullptr;   // +0x4c8
  lPort* overPicture = nullptr;   // +0x4cc
  lCallback* callbackValue = nullptr;  // +0x4d0
  int32_t disabled = 0;           // +0x4d4
  int32_t over = 0;               // +0x4d8
  uint32_t clickSound = 0xf;      // +0x4dc
  uint32_t enterSound = 0xffffffff;  // +0x4e0
};

// vtable 0x00781838
class lTextObject : public lObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4ec); }
  // MCX.EXE 2.99.7.2601 @ 0x006e56cc (inline in MCSplashScreen::init; also 0x006e24f5 and 0x006e4088) lTextObject::lTextObject
  lTextObject() {
    cursor = -1;
    unused4d4 = -1;
    type = -1;
    blink = -1;
  }
  // MCX.EXE 2.99.7.2601 @ 0x006e2640 ??_GlTextObject@@UAEPAXI@Z (lTextObject::`vector deleting destructor')
  ~lTextObject() override { lTextObject::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006e1400 ?destroy@lTextObject@@UAEXXZ (lTextObject::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e1460 ?draw@lTextObject@@UAEXXZ (lTextObject::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e14b0 ?display@lTextObject@@UAEXXZ (lTextObject::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e15e0 ?handleEvent@lTextObject@@UAEXPAVaEvent@@@Z (lTextObject::handleEvent)
  void handleEvent(aEvent* event) override;

  // MCX.EXE 2.99.7.2601 @ 0x006e1520 ?setCursorPos@lTextObject@@QAEXJ@Z (lTextObject::setCursorPos)
  void setCursorPos(int32_t position);
  // MCX.EXE 2.99.7.2601 @ 0x006e1570 ?isValid@lTextObject@@QAEHD@Z (lTextObject::isValid)
  int32_t isValid(char c);
  // MCX.EXE 2.99.7.2601 @ 0x006e1930 ?initBuffer@lTextObject@@QAEXJJ@Z (lTextObject::initBuffer)
  void initBuffer(int32_t size, int32_t type);
  // MCX.EXE 2.99.7.2601 @ 0x006e1a20 ?setStringBuffer@lTextObject@@QAEJPAD@Z (lTextObject::setStringBuffer)
  int32_t setStringBuffer(const char* text);

  int32_t bufferSize = 0;       // +0x4bc
  char* buffer = nullptr;       // +0x4c0
  char* original = nullptr;     // +0x4c4
  int32_t length = 0;           // +0x4c8
  int32_t cursor = 0;           // +0x4cc
  int32_t cursorX = 0;          // +0x4d0
  int32_t unused4d4 = 0;        // +0x4d4
  int32_t unused4d8 = 0;        // +0x4d8
  int32_t type = 0;             // +0x4dc
  int32_t blink = 0;            // +0x4e0
  aFont* font = nullptr;        // +0x4e4
  int32_t clearOnFocus = 0;     // +0x4e8
};

// MCX.EXE 2.99.7.2601 @ 0x006e6260 ?LogPaintScrollTab@@YAXPAVaObject@@@Z (LogPaintScrollTab)
void LogPaintScrollTab(aObject* tab);
// MCX.EXE 2.99.7.2601 @ 0x006e62f0 ?LogScrollTabEventHandler@@YAXPAVaObject@@PAVaEvent@@@Z (LogScrollTabEventHandler)
void LogScrollTabEventHandler(aObject* tab, aEvent* event);

// vtable 0x00781f9c
class lScrollTextObject : public lObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4f8); }
  // MCX.EXE 2.99.7.2601 @ 0x006e5fe0 ??_GlScrollTextObject@@UAEPAXI@Z (lScrollTextObject::`vector deleting destructor')
  ~lScrollTextObject() override { lScrollTextObject::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006e6440 ?init@lScrollTextObject@@UAEJJJJJPAD@Z (lScrollTextObject::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* text = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006e65f0 ?destroy@lScrollTextObject@@UAEXXZ (lScrollTextObject::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e6650 ?draw@lScrollTextObject@@UAEXXZ (lScrollTextObject::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e6990 ?display@lScrollTextObject@@UAEXXZ (lScrollTextObject::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e6a20 ?resize@lScrollTextObject@@UAEXJJ@Z (lScrollTextObject::resize)
  void resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x006e6b60 ?Print@lScrollTextObject@@UAEXPADE@Z (lScrollTextObject::Print)
  virtual void Print(const char* line, uint8_t color);
  // MCX.EXE 2.99.7.2601 @ 0x006e6cb0 ?PrintWrapped@lScrollTextObject@@UAEXPADEJ@Z (lScrollTextObject::PrintWrapped)
  virtual void PrintWrapped(char* text, uint8_t color, int32_t maxWidth);
  // MCX.EXE 2.99.7.2601 @ 0x006e6d80 ?Clear@lScrollTextObject@@UAEXXZ (lScrollTextObject::Clear)
  virtual void Clear();

  // MCX.EXE 2.99.7.2601 @ 0x006e6ad0 ?ResetPortSize@lScrollTextObject@@QAEXXZ (lScrollTextObject::ResetPortSize)
  void ResetPortSize();
  // MCX.EXE 2.99.7.2601 @ 0x006e6dd0 ?CalcFirstPixel@lScrollTextObject@@QAEXJ@Z (lScrollTextObject::CalcFirstPixel)
  void CalcFirstPixel(int32_t tabY);
  // MCX.EXE 2.99.7.2601 @ 0x006e6e50 ?PositionScrollTab@lScrollTextObject@@QAEXXZ (lScrollTextObject::PositionScrollTab)
  void PositionScrollTab();
  // MCX.EXE 2.99.7.2601 @ 0x006e6f70 ?ReceiveClick@lScrollTextObject@@QAEXJJ@Z (lScrollTextObject::ReceiveClick)
  void ReceiveClick(int32_t which, int32_t y);
  // MCX.EXE 2.99.7.2601 @ 0x006e7090 ?getTextLine@lScrollTextObject@@QAEHJPADJ@Z (lScrollTextObject::getTextLine)
  int32_t getTextLine(int32_t line, char* out, int32_t size);

  int32_t firstPixel = 0;               // +0x4bc
  uint8_t highlightColor[4] = {};       // +0x4c0
  int32_t highlightLine[4] = {};        // +0x4c4
  char* textBuffer = nullptr;           // +0x4d4
  lObject* tab = nullptr;               // +0x4d8
  int16_t lines = 0;                    // +0x4dc
  int32_t textLength = 0;               // +0x4e0
  int32_t unused4e4 = 0;                // +0x4e4
  int32_t unused4e8 = 0;                // +0x4e8
  int32_t scrolling = 0;                // +0x4ec
  int32_t tabColumn = 0;                // +0x4f0
  int32_t fontSize = 0;                 // +0x4f4
};

// vtable 0x00781e5c
class GameList : public lScrollTextObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x910); }
  // MCX.EXE 2.99.7.2601 @ 0x006e6020 ??_GGameList@@UAEPAXI@Z (GameList::`vector deleting destructor')
  ~GameList() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x006e7110 ?init@GameList@@UAEJJJJJPAD@Z (GameList::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* text = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006e7160 ?draw@GameList@@UAEXXZ (GameList::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e72c0 ?handleEvent@GameList@@UAEXPAVaEvent@@@Z (GameList::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x006e7570 ?getSelectedGame@GameList@@QAEPAU_GUID@@XZ (GameList::getSelectedGame)
  uint32_t* getSelectedGame();

  uint32_t guids[64][4] = {};  // +0x4f8
  int32_t numGames = 0;        // +0x8f8
  int32_t selected = 0;        // +0x8fc
  uint32_t selectedGuid[4] = {};  // +0x900
};

// MCX.EXE 2.99.7.2601 @ 0x006e7270 ?IsSessionDeleted@@YAHPAVFIDPSession@@@Z (IsSessionDeleted)
bool IsSessionDeleted(const uint32_t guid[4]);

// vtable 0x007820dc
class lSlider : public lObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4cc); }
  // MCX.EXE 2.99.7.2601 @ 0x006e75d0 ??0lSlider@@QAE@XZ (lSlider::lSlider)
  lSlider();
  // MCX.EXE 2.99.7.2601 @ 0x006e7660 ??_GlSlider@@UAEPAXI@Z (lSlider::`vector deleting destructor')
  ~lSlider() override { lSlider::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006e76a0 ?init@lSlider@@UAEJJJJJPAD@Z (lSlider::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006e76e0 ?destroy@lSlider@@UAEXXZ (lSlider::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e7720 ?draw@lSlider@@UAEXXZ (lSlider::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e7800 ?handleEvent@lSlider@@UAEXPAVaEvent@@@Z (lSlider::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x006e77b0 ?setCurrentValue@lSlider@@QAEXJ@Z (lSlider::setCurrentValue)
  void setCurrentValue(int32_t value);

  int32_t minValue = 0;       // +0x4bc
  int32_t maxValue = 0;       // +0x4c0
  int32_t currentValue = 0;   // +0x4c4
  lPort* thumb = nullptr;     // +0x4c8
};

// vtable 0x0078196c
class FileScrollPane : public ScrollPane {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00727580 ??2ScrollPane@@SAPAXI@Z (ScrollPane::operator new): 0x550 here
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x550); }
  // MCX.EXE 2.99.7.2601 @ 0x006e42c0 ??_GFileScrollPane@@UAEPAXI@Z (FileScrollPane::`vector deleting destructor')
  ~FileScrollPane() override { FileScrollPane::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006e4172 (inline in GenericScreen::init; also 0x006e57d0) FileScrollPane::FileScrollPane
  FileScrollPane();

  // MCX.EXE 2.99.7.2601 @ 0x006e1ae0 ?init@FileScrollPane@@QAEXJJJJ@Z (FileScrollPane::init)
  void init(int32_t atX, int32_t atY, int32_t w, int32_t h);
  using ScrollPane::init;
  // MCX.EXE 2.99.7.2601 @ 0x006e1e10 ?destroy@FileScrollPane@@UAEXXZ (FileScrollPane::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e1fe0 ?draw@FileScrollPane@@UAEXXZ (FileScrollPane::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e2220 ?display@FileScrollPane@@UAEXXZ (FileScrollPane::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e2310 ?handleEvent@FileScrollPane@@UAEXPAVaEvent@@@Z (FileScrollPane::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x006e2680 ?setUpSlider@FileScrollPane@@UAEXXZ (FileScrollPane::setUpSlider)
  void setUpSlider() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e27d0 ?getFileAtPosition@FileScrollPane@@QAEJJJ@Z (FileScrollPane::getFileAtPosition)
  int32_t getFileAtPosition(int32_t atX, int32_t atY);
  // MCX.EXE 2.99.7.2601 @ 0x006e2860 ?setStartDirectory@FileScrollPane@@QAEXPAD@Z (FileScrollPane::setStartDirectory)
  void setStartDirectory(const char* directory);
  // MCX.EXE 2.99.7.2601 @ 0x006e28d0 ?drawFiles@FileScrollPane@@QAEXXZ (FileScrollPane::drawFiles)
  void drawFiles();
  // MCX.EXE 2.99.7.2601 @ 0x006e2a50 ?getAllFiles@FileScrollPane@@QAEXPAD_N@Z (FileScrollPane::getAllFiles)
  void getAllFiles(const char* extension, bool sort);
  // MCX.EXE 2.99.7.2601 @ 0x006e33a0 ?setSelectedFile@FileScrollPane@@QAEXJ@Z (FileScrollPane::setSelectedFile)
  void setSelectedFile(int32_t index);
  // MCX.EXE 2.99.7.2601 @ 0x006e3510 ?setMultiplayer@FileScrollPane@@QAEXH@Z (FileScrollPane::setMultiplayer)
  void setMultiplayer(int32_t on);

  int32_t selected = -1;            // +0x508
  int32_t multiplayer = 0;          // +0x50c
  lObject* header1 = nullptr;       // +0x510
  lObject* header2 = nullptr;       // +0x514
  lObject* header3 = nullptr;       // +0x518
  lPort* topArrow = nullptr;        // +0x51c
  lPort* bottomArrow = nullptr;     // +0x520
  char* directory = nullptr;        // +0x524
  char** names = nullptr;           // +0x528 (beside its block, namesBlock: docs/fixes.md)
  void* namesBlock = nullptr;       // +0x528 block, count * 4 bytes (docs/fixes.md)
  int32_t* operations = nullptr;    // +0x52c
  int32_t* missions = nullptr;      // +0x530
  int32_t* points = nullptr;        // +0x534
  int32_t count = 0;                // +0x538
  int32_t savePane = 0;             // +0x544
  lTextObject* nameEdit = nullptr;  // +0x548
  int32_t lineHeight = 0;           // +0x54c
};

// vtable 0x00781be0
class GenericScreen : public lObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00710d40 ??2lObject@@SAPAXI@Z (lObject::operator new): the fields end at 0x4dc; MCSplashScreen's block is larger
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4dc); }
  // MCX.EXE 2.99.7.2601 @ 0x006e4d50 ??_GGenericScreen@@UAEPAXI@Z (GenericScreen::`vector deleting destructor')
  ~GenericScreen() override { GenericScreen::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x006e3a10 ?init@GenericScreen@@QAEJPAVFitIniFile@@@Z (GenericScreen::init)
  int32_t init(FitIniFile* fit);
  using lObject::init;
  // MCX.EXE 2.99.7.2601 @ 0x006e3540 ?ShowGUIWindow@GenericScreen@@UAEXH@Z (GenericScreen::ShowGUIWindow)
  void ShowGUIWindow(int32_t show) override;
  // MCX.EXE 2.99.7.2601 @ 0x006e3840 ?getPaletteFromArt@GenericScreen@@QAEPAEPAD@Z (GenericScreen::getPaletteFromArt)
  uint8_t* getPaletteFromArt(const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x006e4310 ?destroy@GenericScreen@@UAEXXZ (GenericScreen::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006e43e0 ?handleEvent@GenericScreen@@UAEXPAVaEvent@@@Z (GenericScreen::handleEvent)
  void handleEvent(aEvent* event) override;

  aObject** elements = nullptr;      // +0x4bc (beside its block, elementsBlock: docs/fixes.md)
  void* elementsBlock = nullptr;     // +0x4bc block, numElements * 4 bytes (docs/fixes.md)
  int32_t numElements = 0;           // +0x4c0
  int32_t field4c4 = 0;              // +0x4c4
  uint8_t* palette = nullptr;        // +0x4c8
  FileScrollPane* filePane = nullptr;  // +0x4cc
  lButton* actionButton = nullptr;   // +0x4d0
  lButton* deleteButton = nullptr;   // +0x4d4
  lButton* cancelButton = nullptr;   // +0x4d8
};

