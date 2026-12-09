#pragma once
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"
#include "Object/objwtch.h"
#include "gui/abutton.h"
#include "gui/aobject.h"

class BaseObject;
class GameObject;
class aPort;
struct WINDOW;

constexpr int32_t MAX_SALVAGE = 100;

struct TacticalMapHooks {
  void (*draw)(class TacticalMap* map) = nullptr;  // stands for TacticalMap::draw 0x007438d0 (vtable +0x40, MC1-210)
  void (*setDisplayType)(class TacticalMap* map, int32_t type) = nullptr;  // FIX (A): docs/fixes.md (TacticalMapHooks::setDisplayType): the callers' tests only
  void (*sound)(uint32_t sample) = nullptr;  // FIX (A): docs/fixes.md (TacticalMap): sees each sample played, for the tests
};
extern TacticalMapHooks tacticalMapHooks;

// 0x746d57 (drawWeapons): the sort records, 4 bytes each.
struct WeaponRecord {
  uint8_t id;      // +0
  int8_t state;    // +1
  int16_t key;     // +2
};
static_assert(sizeof(WeaponRecord) == 4, "WeaponRecord");
// MCX.EXE 2.99.7.2601 @ 0x00746c90 ?CompareWeapons@@YAHPBX0@Z (CompareWeapons)
int CompareWeapons(const void* a, const void* b);

extern int32_t realSalvageCount;  // 0x0080a3f0
extern char* statusString[4];     // 0x0080a3b8 (init and draw: MC1-207, MC1-210)
extern char* typeString[5];       // 0x0080a3c8
extern char callingText[0x40];    // 0x0080a378
extern vector_3d tacMapCenter;    // 0x0080a3e0
extern float tacFrameLength;      // 0x0080a3f4 drawObjects' blink clock
extern int32_t onNow;             // 0x0080a3f8 its blink phase

class aScrollTextObject;
class aChatWindow;
struct aEvent;

class MechWarrior;

// The map's video window, the pilot who is talking (vtable 0x007844f4).
class VideoWindow : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c8); }
  // MCX.EXE 2.99.7.2601 @ 0x007420f0 ??_EVideoWindow@@UAEPAXI@Z (VideoWindow::`vector deleting destructor')
  ~VideoWindow() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x00740140 ?init@VideoWindow@@UAEJJJJJPAD@Z (VideoWindow::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x00740170 ?draw@VideoWindow@@UAEXXZ (VideoWindow::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x00740390 ?display@VideoWindow@@UAEXXZ (VideoWindow::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x007403f0 ?SetStar@VideoWindow@@QAEXPAVMechWarrior@@@Z (VideoWindow::SetStar)
  void SetStar(MechWarrior* pilot);

  MechWarrior* star = nullptr;  // +0x4ac the pilot shown
  float pilotX = 0;             // +0x4b0 the pilot's place on the map (draw)
  float pilotY = 0;             // +0x4b4
  float anchorX = 0;            // +0x4b8 the window's middle (draw)
  float anchorY = 0;            // +0x4bc
  float shownAt = 0;            // +0x4c0 scenarioTime less half a second when the pilot was set
  int32_t blink = 0;            // +0x4c4
};

// The order palette's buttons (vtable 0x00784628).
class ToolPalButton : public aToolButton {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x510); }
  // MCX.EXE 2.99.7.2601 @ 0x007420c0 ??_GToolPalButton@@UAEPAXI@Z (ToolPalButton::`vector deleting destructor')
  ~ToolPalButton() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x0073f550 ?enter@ToolPalButton@@UAEXXZ (ToolPalButton::enter)
  void enter() override;
  // MCX.EXE 2.99.7.2601 @ 0x0073f580 ?leave@ToolPalButton@@UAEXXZ (ToolPalButton::leave)
  void leave() override;

  int32_t order = 0;      // +0x4d8
  char name[0x34] = {};   // +0x4dc
};

// The artillery buttons (vtable 0x00784770).
class ArtilleryButton : public aToolButton {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x508); }
  // MCX.EXE 2.99.7.2601 @ 0x00742090 ??_GArtilleryButton@@UAEPAXI@Z (ArtilleryButton::`vector deleting destructor')
  ~ArtilleryButton() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x0073f5b0 ?init@ArtilleryButton@@UAEJJJJJPAD@Z (ArtilleryButton::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0073f5f0 ?draw@ArtilleryButton@@UAEXXZ (ArtilleryButton::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x0073f790 ?handleEvent@ArtilleryButton@@UAEXPAVaEvent@@@Z (ArtilleryButton::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0073fbc0 ?enter@ArtilleryButton@@UAEXXZ (ArtilleryButton::enter)
  void enter() override;
  // MCX.EXE 2.99.7.2601 @ 0x0073fbf0 ?leave@ArtilleryButton@@UAEXXZ (ArtilleryButton::leave)
  void leave() override;

  // +0x4cc, 0x34 bytes (unused4cc and unused4d8)
  char* text() { return reinterpret_cast<char*>(unused4cc); }
  uint8_t unused4d8[0x28] = {};  // +0x4d8
  int32_t armed = 0;     // +0x500
  int32_t grabbed = 0;   // +0x504
};

// vtable 0x00784280
class TacticalMap : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x918); }
  // MCX.EXE 2.99.7.2601 @ 0x007404d0 ??0TacticalMap@@QAE@XZ (TacticalMap::TacticalMap)
  TacticalMap();
  // MCX.EXE 2.99.7.2601 @ 0x007405c0 ??_ETacticalMap@@UAEPAXI@Z (TacticalMap::`vector deleting destructor')
  ~TacticalMap() override;
  // MCX.EXE 2.99.7.2601 @ 0x00742120 ?destroy@TacticalMap@@UAEXXZ (TacticalMap::destroy)
  void destroy() override;
  // stands for TacticalMap::draw 0x007438d0 (MC1-210): a hook until then.
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x00742600 ?handleEvent@TacticalMap@@UAEXPAVaEvent@@@Z (TacticalMap::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x00742ca0 ?display@TacticalMap@@UAEXXZ (TacticalMap::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x00744010 ?drawObjects@TacticalMap@@QAEXXZ (TacticalMap::drawObjects)
  void drawObjects();
  // MCX.EXE 2.99.7.2601 @ 0x00745ec0 ?DrawBar@TacticalMap@@IAEXXZ (TacticalMap::DrawBar)
  void DrawBar();
  // MCX.EXE 2.99.7.2601 @ 0x00745f50 ?DrawParts@TacticalMap@@IAEXXZ (TacticalMap::DrawParts)
  void DrawParts();
  // MCX.EXE 2.99.7.2601 @ 0x007463e0 ?GetColors@TacticalMap@@IAEXXZ (TacticalMap::GetColors)
  void GetColors();
  // MCX.EXE 2.99.7.2601 @ 0x00746910 ?drawPilot@TacticalMap@@IAEXPAVMechWarrior@@@Z (TacticalMap::drawPilot)
  void drawPilot(class MechWarrior* pilot);
  // MCX.EXE 2.99.7.2601 @ 0x00746ce0 ?drawWeapons@TacticalMap@@IAEXXZ (TacticalMap::drawWeapons)
  void drawWeapons();
  // MCX.EXE 2.99.7.2601 @ 0x00744e10 ?SetDisplayType@TacticalMap@@QAEXW4TacmapDisplayTypes@@@Z (TacticalMap::SetDisplayType)
  void SetDisplayType(int32_t type);
  // MCX.EXE 2.99.7.2601 @ 0x00740590 ?resize@TacticalMap@@UAEXJJ@Z (TacticalMap::resize)
  void resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x007405a0 ?enter@TacticalMap@@UAEXXZ (TacticalMap::enter)
  void enter() override;
  // MCX.EXE 2.99.7.2601 @ 0x007405b0 ?leave@TacticalMap@@UAEXXZ (TacticalMap::leave)
  void leave() override;
  // MCX.EXE 2.99.7.2601 @ 0x00745d50 ?HideMe@TacticalMap@@UAEXH@Z (TacticalMap::HideMe)
  void HideMe(int32_t hide) override;

  // MCX.EXE 2.99.7.2601 @ 0x007436d0 ?worldToTacMap@TacticalMap@@QAEXAAVvector_3d@@H@Z (TacticalMap::worldToTacMap)
  void worldToTacMap(vector_3d& position, int32_t keepScale);
  // MCX.EXE 2.99.7.2601 @ 0x007437d0 ?tacMapToWorld@TacticalMap@@QAEXAAVvector_3d@@H@Z (TacticalMap::tacMapToWorld)
  void tacMapToWorld(vector_3d& position, int32_t keepScale);
  // MCX.EXE 2.99.7.2601 @ 0x00747600 ?positionOnMap@TacticalMap@@QAE?AVvector_3d@@V2@@Z (TacticalMap::positionOnMap)
  vector_3d positionOnMap(vector_3d position);
  // MCX.EXE 2.99.7.2601 @ 0x00745500 ?scrollMap@TacticalMap@@QAEXJJ@Z (TacticalMap::scrollMap)
  void scrollMap(int32_t dx, int32_t dy);
  // MCX.EXE 2.99.7.2601 @ 0x00745600 ?setScrollMapPosition@TacticalMap@@QAEXJJ@Z (TacticalMap::setScrollMapPosition)
  void setScrollMapPosition(int32_t x, int32_t y);
  // MCX.EXE 2.99.7.2601 @ 0x007454c0 ?centerOnObject@TacticalMap@@QAEXPAVGameObject@@@Z (TacticalMap::centerOnObject)
  void centerOnObject(GameObject* object);
  // MCX.EXE 2.99.7.2601 @ 0x007475e0 ?toggleZoom@TacticalMap@@QAEXXZ (TacticalMap::toggleZoom)
  void toggleZoom();
  // MCX.EXE 2.99.7.2601 @ 0x00745770 ?GetVideoRect@TacticalMap@@QAE?AUtagRECT@@XZ (TacticalMap::GetVideoRect)
  GuiRect GetVideoRect();
  // MCX.EXE 2.99.7.2601 @ 0x007476e0 ?handleChatMessage@TacticalMap@@QAEXKPBX@Z (TacticalMap::handleChatMessage)
  void handleChatMessage(uint32_t from, const void* message);
  // MCX.EXE 2.99.7.2601 @ 0x00747790 ?activateArtillery@TacticalMap@@QAEXJH@Z (TacticalMap::activateArtillery)
  void activateArtillery(int32_t index, int32_t on);

  // MCX.EXE 2.99.7.2601 @ 0x00745b00 ?AddSalvage@TacticalMap@@QAEHPAVGameObject@@@Z (TacticalMap::AddSalvage)
  int32_t AddSalvage(GameObject* object);
  // MCX.EXE 2.99.7.2601 @ 0x00745be0 ?RemoveSalvage@TacticalMap@@QAEHPAVGameObject@@H@Z (TacticalMap::RemoveSalvage)
  int32_t RemoveSalvage(GameObject* object, int32_t refresh);
  // MCX.EXE 2.99.7.2601 @ 0x007405f0 ?setRevealedBitmap@TacticalMap@@QAEXPAD@Z (TacticalMap::setRevealedBitmap)
  void setRevealedBitmap(const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x00745830 ?AddSalvageString@TacticalMap@@IAEXPAVGameObject@@@Z (TacticalMap::AddSalvageString)
  void AddSalvageString(GameObject* object);
  // MCX.EXE 2.99.7.2601 @ 0x00745c60 ?UpdateSalvage@TacticalMap@@QAEXXZ (TacticalMap::UpdateSalvage)
  void UpdateSalvage();
  // MCX.EXE 2.99.7.2601 @ 0x00745cd0 ?RefreshSalvage@TacticalMap@@QAEXXZ (TacticalMap::RefreshSalvage)
  void RefreshSalvage();
  // MCX.EXE 2.99.7.2601 @ 0x007465e0 ?SetID@TacticalMap@@QAEXJ@Z (TacticalMap::SetID)
  void SetID(int32_t partId);
  // MCX.EXE 2.99.7.2601 @ 0x00747410 ?updateOrderPalette@TacticalMap@@QAEXXZ (TacticalMap::updateOrderPalette)
  void updateOrderPalette();
  // MCX.EXE 2.99.7.2601 @ 0x00747570 ?SetDataDisplayMode@TacticalMap@@QAEXDH@Z (TacticalMap::SetDataDisplayMode)
  void SetDataDisplayMode(int8_t mode, int32_t quiet);
  using aObject::init;
  // MCX.EXE 2.99.7.2601 @ 0x007406c0 ?init@TacticalMap@@QAEJJJ@Z (TacticalMap::init)
  int32_t init(int32_t atX, int32_t atY);

  int32_t field4ac[8] = {};                 // +0x4ac
  GuiRect mapRect{};                        // +0x4cc
  uint8_t unused4dc[0x30] = {};             // +0x4dc
  float scale = 0.0f;                       // +0x50c the world-to-map divisor (baseScale / zoom)
  int32_t field510 = 0;                     // +0x510
  float baseScale = 0.0f;                   // +0x514
  int32_t zoom = 0;                         // +0x518 1, 2, 4 or 8
  int32_t field51c = 0;                     // +0x51c
  int32_t scrollX = 0;                      // +0x520
  int32_t scrollY = 0;                      // +0x524
  int32_t field528[2] = {};                 // +0x528
  int32_t field530 = 0;                     // +0x530
  int32_t mapWidth = 0;                     // +0x534
  int32_t mapHeight = 0;                    // +0x538
  int32_t field53c = 0;                     // +0x53c
  int32_t field540 = 0;                     // +0x540
  int32_t field544 = 0;                     // +0x544
  int32_t field548 = 0;                     // +0x548
  int32_t field54c = 0;                     // +0x54c
  int32_t field550 = 0;                     // +0x550
  int32_t field554 = 0;                     // +0x554
  int32_t field558 = -1;                    // +0x558
  aPort* port55c = nullptr;                 // +0x55c
  aPort* mapPort = nullptr;                 // +0x560
  aPort* port564 = nullptr;                 // +0x564
  aPort* port568 = nullptr;                 // +0x568
  aPort* port56c = nullptr;                 // +0x56c
  aPort* port570 = nullptr;                 // +0x570
  aPort* ports574[4] = {};                  // +0x574
  aObject* object584 = nullptr;             // +0x584
  aObject* object588 = nullptr;             // +0x588
  aObject* object58c = nullptr;             // +0x58c
  int32_t field590 = 0;                     // +0x590
  WINDOW* window594 = nullptr;              // +0x594
  int32_t field598 = 0;                     // +0x598
  int32_t field59c = 0;                     // +0x59c
  int32_t field5a0 = 0;                     // +0x5a0
  int32_t field5a4 = 0;                     // +0x5a4
  int32_t numSalvage = 0;                   // +0x5a8
  GameObject* salvage[MAX_SALVAGE] = {};    // +0x5ac
  aScrollTextObject* text = nullptr;        // +0x73c the briefing's text window (0x72ee42)
  aObject* object740 = nullptr;             // +0x740
  VideoWindow* videoWindow = nullptr;       // +0x744
  BaseObject* shown = nullptr;              // +0x748 the object SetID shows
  ArtilleryButton* artilleryButtons[4] = {};  // +0x74c
  aObject* object75c = nullptr;             // +0x75c
  aObject* palButtons[8] = {};              // +0x760 [7] (+0x77c) is toggleZoom's button
  aButton* scrollButtons[4] = {};           // +0x780
  aButton* zoomInButton = nullptr;          // +0x790
  aButton* zoomOutButton = nullptr;         // +0x794
  aObject* object798 = nullptr;             // +0x798
  aObject* object79c = nullptr;             // +0x79c
  aObject* objects7a0[3] = {};              // +0x7a0
  aObject* object7ac = nullptr;             // +0x7ac
  aObject* object7b0 = nullptr;             // +0x7b0
  aObject* object7b4 = nullptr;             // +0x7b4
  aObject* object7b8 = nullptr;             // +0x7b8
  aChatWindow* chatWindow = nullptr;        // +0x7bc
  int32_t field7c0 = 0;                     // +0x7c0
  int32_t field7c4 = 0;                     // +0x7c4
  int32_t field7c8 = 0;                     // +0x7c8
  void* heapBlock7cc = nullptr;             // +0x7cc
  uint8_t partColors[0x18] = {};            // +0x7d0 the armor locations' colors; the body locations' from +0x7db (GetColors)
  BaseObjectWatcher watcher7e8;             // +0x7e8
  int32_t field7ec = 0;                     // +0x7ec
  float field7f0 = 0.0f;                    // +0x7f0
  const char* helpText = nullptr;           // +0x7f4
  int32_t field7f8 = -1;                    // +0x7f8
  int32_t calling = 0;                      // +0x7fc
  int8_t dataDisplayMode = 0;               // +0x800
  uint8_t unused801[3] = {};                // +0x801
  int32_t field804 = 0;                     // +0x804
  int32_t inside = 0;                       // +0x808 enter() and leave()
  int32_t field80c = 0;                     // +0x80c
  int32_t field810 = 0;                     // +0x810
  int32_t field814[64] = {};                // +0x814
  uint8_t unused914[4] = {};                // +0x914
};

// The tactical-map buttons' callbacks, called with the object the event came from.
// MCX.EXE 2.99.7.2601 @ 0x0073edf0 ?TMCUp@@YAXPAVaObject@@PAVaEvent@@@Z (TMCUp)
void TMCUp(aObject* object, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x0073eed0 ?TMCLeft@@YAXPAVaObject@@PAVaEvent@@@Z (TMCLeft)
void TMCLeft(aObject* object, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x0073efb0 ?TMCDown@@YAXPAVaObject@@PAVaEvent@@@Z (TMCDown)
void TMCDown(aObject* object, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x0073f090 ?TMCRight@@YAXPAVaObject@@PAVaEvent@@@Z (TMCRight)
void TMCRight(aObject* object, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x0073f170 ?TMCZoomIn@@YAXXZ (TMCZoomIn)
void TMCZoomIn();
// MCX.EXE 2.99.7.2601 @ 0x0073f340 ?TMCZoomOut@@YAXXZ (TMCZoomOut)
void TMCZoomOut();
// MCX.EXE 2.99.7.2601 @ 0x0073ec90 ?TogglePalette@@YAXXZ (TogglePalette)
void TogglePalette();
// MCX.EXE 2.99.7.2601 @ 0x0073eda0 ?BlinkerHandleEvent@@YAXPAVaObject@@PAVaEvent@@@Z (BlinkerHandleEvent)
void BlinkerHandleEvent(aObject* object, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x0073f520 ?ArmorFrontButton@@YAXXZ (ArmorFrontButton)
void ArmorFrontButton();
// MCX.EXE 2.99.7.2601 @ 0x0073f530 ?PayloadButton@@YAXXZ (PayloadButton)
void PayloadButton();
// MCX.EXE 2.99.7.2601 @ 0x0073f540 ?RearButton@@YAXXZ (RearButton)
void RearButton();
// MCX.EXE 2.99.7.2601 @ 0x0073fc20 ?MapSwitch@@YAXXZ (MapSwitch)
void MapSwitch();
// MCX.EXE 2.99.7.2601 @ 0x0073fc50 ?SalvageSwitch@@YAXXZ (SalvageSwitch)
void SalvageSwitch();
// MCX.EXE 2.99.7.2601 @ 0x0073fd00 ?InfoSwitch@@YAXXZ (InfoSwitch)
void InfoSwitch();
// MCX.EXE 2.99.7.2601 @ 0x0073fdb0 ?MissionSwitch@@YAXXZ (MissionSwitch)
void MissionSwitch();
// MCX.EXE 2.99.7.2601 @ 0x0073fe60 ?ToolPaletteButtonEvent@@YAXPAVaObject@@PAVaEvent@@@Z (ToolPaletteButtonEvent)
void ToolPaletteButtonEvent(aObject* object, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x0073ff50 ?TabStripEvent@@YAXPAVaObject@@PAVaEvent@@@Z (TabStripEvent)
void TabStripEvent(aObject* object, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x007400a0 ?TabTopEvent@@YAXPAVaObject@@PAVaEvent@@@Z (TabTopEvent)
void TabTopEvent(aObject* object, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x007400f0 ?TabBottomEvent@@YAXPAVaObject@@PAVaEvent@@@Z (TabBottomEvent)
void TabBottomEvent(aObject* object, aEvent* event);
