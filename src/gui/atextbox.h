#pragma once
// The interface's text boxes (the original's L:\mcx\gui\Atextbox.cpp): a one-line box the player types into, a
// scrolling box of colored lines with a drag tab, a transparent label, and a network game's chat window with its
// input line. docs/gui.md.
#include <cstdint>

#include "gui/aobject.h"

class aFont;
class aPort;
class aToolButton;
class FIDPMessage;

// MCX.EXE 2.99.7.2601 @ 0x00616bd0 ?PaintScrollTab@@YAXPAVaObject@@@Z (PaintScrollTab)
// A scroll text box's tab: color 0x1a with a light top and left, a dark right and bottom.
void PaintScrollTab(aObject* tab);
// MCX.EXE 2.99.7.2601 @ 0x00616c60 ?ScrollTabEventHandler@@YAXPAVaObject@@PAVaEvent@@@Z (ScrollTabEventHandler)
void ScrollTabEventHandler(aObject* tab, aEvent* event);

// A one-line box the player types into (vtable 0x0077a7a4, 0x5b8 bytes). Enter posts 0x17 to its parent.
class aTextObject : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x5b8); }
  // MCX.EXE 2.99.7.2601 @ 0x0060c150 ??_EaTextObject@@UAEPAXI@Z (aTextObject::`vector deleting destructor')
  ~aTextObject() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x00616860 ?init@aTextObject@@UAEJJJJJPAD@Z (aTextObject::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* text = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x00616a70 ?draw@aTextObject@@UAEXXZ (aTextObject::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x00616920 ?handleEvent@aTextObject@@UAEXPAVaEvent@@@Z (aTextObject::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x00616b80 ?setText@aTextObject@@QAEXPAD@Z (aTextObject::setText)
  void setText(const char* text);

  aFont* font = nullptr;     // +0x4ac greyFont
  char text[0xff] = {};      // +0x4b0 up to 0xfe characters; +0x5ae, the last, stays 0
  uint8_t pad5af = 0;        // +0x5af
  int16_t length = 0;        // +0x5b0
  int32_t disabled = 0;      // +0x5b4 non-zero: its events go only to its event routine
};

// A box of lines, each in its own color, on a port as tall as they are, scrolled by a tab beside it (vtable
// 0x007843b4, 0x4e8 bytes). The text is one buffer of entries: a color byte, the line, a newline.
class aScrollTextObject : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4e8); }
  // MCX.EXE 2.99.7.2601 @ 0x00742030 ??_EaScrollTextObject@@UAEPAXI@Z (aScrollTextObject::`vector deleting destructor')
  ~aScrollTextObject() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x00616db0 ?init@aScrollTextObject@@UAEJJJJJPAD@Z (aScrollTextObject::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* text = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006170b0 ?destroy@aScrollTextObject@@UAEXXZ (aScrollTextObject::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006174a0 ?resize@aScrollTextObject@@UAEXJJ@Z (aScrollTextObject::resize)
  void resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x00617110 ?draw@aScrollTextObject@@UAEXXZ (aScrollTextObject::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x00617420 ?display@aScrollTextObject@@UAEXXZ (aScrollTextObject::display)
  void display() override;
  // Its own virtuals, after aObject's 77 (+0x134).
  // MCX.EXE 2.99.7.2601 @ 0x006175e0 ?Print@aScrollTextObject@@UAEXPADE@Z (aScrollTextObject::Print)
  virtual void Print(const char* line, uint8_t color);
  // MCX.EXE 2.99.7.2601 @ 0x00617740 ?PrintWrapped@aScrollTextObject@@UAEXPADEJ@Z (aScrollTextObject::PrintWrapped)
  virtual void PrintWrapped(char* text, uint8_t color, int32_t maxWidth);
  // MCX.EXE 2.99.7.2601 @ 0x00617810 ?Clear@aScrollTextObject@@UAEXXZ (aScrollTextObject::Clear)
  virtual void Clear();

  // MCX.EXE 2.99.7.2601 @ 0x00617550 ?ResetPortSize@aScrollTextObject@@QAEXXZ (aScrollTextObject::ResetPortSize)
  void ResetPortSize();
  // MCX.EXE 2.99.7.2601 @ 0x00617860 ?CalcFirstPixel@aScrollTextObject@@QAEXJ@Z (aScrollTextObject::CalcFirstPixel)
  void CalcFirstPixel(int32_t tabY);
  // MCX.EXE 2.99.7.2601 @ 0x006178d0 ?PositionScrollTab@aScrollTextObject@@QAEXXZ (aScrollTextObject::PositionScrollTab)
  void PositionScrollTab();
  // MCX.EXE 2.99.7.2601 @ 0x006179f0 ?ReceiveClick@aScrollTextObject@@QAEXJJ@Z (aScrollTextObject::ReceiveClick)
  // -1 a line up, 1 a line down, 0 a box up or down when y is above or below the tab.
  void ReceiveClick(int32_t which, int32_t y);

  int32_t firstPixel = 0;               // +0x4ac the port's row at the box's top
  uint8_t highlightColor[4] = {};       // +0x4b0 init: 0xff
  int32_t highlightLine[4] = {};        // +0x4b4 a line filled with its color behind the text; -1 none
  char* textBuffer = nullptr;           // +0x4c4 0x1001 bytes from guiHeap
  aObject* tab = nullptr;               // +0x4c8
  int16_t lines = 0;                    // +0x4cc
  int32_t textLength = 0;               // +0x4d0
  int32_t unused4d4 = 0;                // +0x4d4 nothing here reads them
  int32_t unused4d8 = 0;                // +0x4d8
  int32_t failed = 0;                   // +0x4dc set when init or a port's growth fails
  int32_t tabColumn = 0;                // +0x4e0 a tab's second column; below 0, tabs are spaces. Never set: the
                                        // original's is the heap's leftover, 0 here.
  int32_t fontSize = 0;                 // +0x4e4 0 small, 1 medium, 2 large
};

// A label in one color over what is behind it (no vtable in the exe: never made; preserved). Its text in lgGreyFont,
// sized to it.
class aTransparentTextObject : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x5b0); }
  // MCX.EXE 2.99.7.2601 @ 0x00617b20 ?init@aTransparentTextObject@@UAEJJJJJPAD@Z (aTransparentTextObject::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* text = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x00617b90 ?draw@aTransparentTextObject@@UAEXXZ (aTransparentTextObject::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x00617c40 ?display@aTransparentTextObject@@UAEXXZ (aTransparentTextObject::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x00617cb0 ?setText@aTransparentTextObject@@QAEXPAD@Z (aTransparentTextObject::setText)
  void setText(const char* text);

  char text[0x100] = {};  // +0x4ac
  int16_t length = 0;     // +0x5ac
  uint8_t color = 0;      // +0x5ae init: 0xfd
};

// A network game's chat line (vtable 0x0077b30c, 0x5c4 bytes): a team button (pushed: to the team only) and the
// text, wrapped over lines; Enter sends it.
class aChatInput : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x5c4); }
  // MCX.EXE 2.99.7.2601 @ 0x00618690 ??_EaChatInput@@UAEPAXI@Z (aChatInput::`vector deleting destructor')
  ~aChatInput() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x00617da0 ?init@aChatInput@@UAEJJJJJPAD@Z (aChatInput::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* text = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x00617f00 ?destroy@aChatInput@@UAEXXZ (aChatInput::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00617f40 ?draw@aChatInput@@UAEXXZ (aChatInput::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x00618130 ?handleEvent@aChatInput@@UAEXPAVaEvent@@@Z (aChatInput::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x006180d0 ?display@aChatInput@@UAEXXZ (aChatInput::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x00617f60 ?drawAndCheck@aChatInput@@QAEHJ@Z (aChatInput::drawAndCheck)
  // 0: the text drawn. Otherwise nothing drawn: whether it fits in that many lines.
  int32_t drawAndCheck(int32_t maxLines);
  // MCX.EXE 2.99.7.2601 @ 0x00618480 ?setCursorPos@aChatInput@@QAEXJ@Z (aChatInput::setCursorPos)
  void setCursorPos(int32_t position);

  aToolButton* teamButton = nullptr;  // +0x4ac
  char text[0x100] = {};              // +0x4b0
  int32_t length = 0;                 // +0x5b0
  int32_t cursorX = 0;                // +0x5b4
  int32_t cursorY = 0;                // +0x5b8
  int32_t cursorOff = 0;              // +0x5bc non-zero: the cursor drawn in the back color (blinks with timer 0)
  aFont* font = nullptr;              // +0x5c0 whiteFont
};

// A network game's chat (vtable 0x007848b8, 0x4b0 bytes): the lines received, scrolled up, and its input line
// below it.
class aChatWindow : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4b0); }
  // MCX.EXE 2.99.7.2601 @ 0x00742060 ??_EaChatWindow@@UAEPAXI@Z (aChatWindow::`vector deleting destructor')
  ~aChatWindow() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x00618590 ?init@aChatWindow@@UAEJJJJJPAD@Z (aChatWindow::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006186c0 ?destroy@aChatWindow@@UAEXXZ (aChatWindow::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00618700 ?handleNetworkMessage@aChatWindow@@QAEXKPBX@Z (aChatWindow::handleNetworkMessage)
  // The message: +8 non-zero to all (6) or the team (4), the text from +9.
  void handleNetworkMessage(uint32_t from, const void* message);
  // MCX.EXE 2.99.7.2601 @ 0x00618730 ?processChatString@aChatWindow@@QAEXKPADJ@Z (aChatWindow::processChatString)
  // "name: text", the name in the sender's color and the text in color kind (-1: 6), added at the bottom.
  void processChatString(uint32_t from, const char* text, int32_t kind);

  aChatInput* input = nullptr;  // +0x4ac
};

// MCX.EXE 2.99.7.2601 @ 0x00617d80 ?ScenarioChatCallback@@YAXPAVFIDPMessage@@PAX@Z (ScenarioChatCallback)
void ScenarioChatCallback(FIDPMessage* message, void* data);

// The network game's side of the chat, hooks until its story (MC1-19) and the logistics text writer's.
struct ChatHooks {
  // MultiPlayer::sendChat(MPlayer, to, text): to 0 is everyone.
  void (*sendChat)(uint32_t to, const char* text) = nullptr;
  // MPlayer + 0x18: the team's address.
  uint32_t (*teamId)() = nullptr;
  // MPlayer's session manager (+4), its own player (+200), the player's id (+0x184).
  uint32_t (*localPlayerId)() = nullptr;
  // SessionManager::GetPlayer(id): its name (+4) and its color (+0x5d8, an index into playerColor).
  const char* (*playerName)(uint32_t id) = nullptr;
  int32_t (*playerColorIndex)(uint32_t id) = nullptr;
  // SMUTI::process(application + 0x7d4, text, port, x, y): the "%fc" colored text written to the port at x, y and
  // its height returned; with no port, x is the width and nothing is written.
  int32_t (*smutiProcess)(uint8_t* text, aPort* port, int32_t x, int32_t y) = nullptr;
  // TacticalMap::handleChatMessage(Terrain::terrainTacticalMap, the message's sender (+0xc), its data (+0x18)),
  // when the map is up.
  void (*scenarioChat)(FIDPMessage* message) = nullptr;
};
extern ChatHooks chatHooks;

extern const int32_t playerColor[6];  // 0x0078a7b4 a player's chat color by its color index
extern const int16_t rOffset;         // 0x0078a7b0 3: a highlighted line's right margin
