#pragma once
// iface\Iface.cpp (the original's L:\mcx\iface\Iface.cpp): the in-mission interface, its control bar of unit
// buttons and its lance icons. docs/iface.md.
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"
#include "gui/aobject.h"

class GameObject;
class MoverGroup;
class Parser;
class TacticalMap;
class aFloatHelp;
class aPort;
class aCallback;
class FriendlyMechIcon;
class LanceIcon;
struct aEvent;

struct InterfaceHooks {
  // FIX (A): docs/fixes.md (InterfaceHooks::called): watches each call the game makes of the interface (the method's
  // address and its arguments), before it runs; returns nothing and changes nothing. For the tests.
  void (*called)(uint32_t address, int32_t a, int32_t b, int32_t c, int32_t d) = nullptr;
  // FIX (A): docs/fixes.md (InterfaceHooks::called): CallStrike's (0x006d2990) arguments, as called.
  void (*strikeCalled)(int32_t strikeType, vector_3d* position, GameObject* target, int32_t commanderStrike,
                       int32_t clanStrike, float time) = nullptr;
  // FIX (A): docs/fixes.md (InterfaceHooks::called): takes the event in handleEvent's (0x006cc4c0) place, so a
  // caller's test stubs it as the original's side does. For the tests.
  void (*handleEvent)(aEvent* event) = nullptr;
};
extern InterfaceHooks interfaceHooks;

// The control bar's sizes and slots (the original's aBaseBar, a virtual base of aMechBar: 0x20 bytes, vbtable
// 0x00780934, at the bar's +0x4f4).
class aBaseBar {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006c9e90 ?SetButtonSize@aBaseBar@@QAEXJJ@Z (aBaseBar::SetButtonSize)
  void SetButtonSize(int32_t w, int32_t h) {
    buttonWidth = w;
    buttonHeight = h;
  }

  int16_t maxButtons = 0;      // +0x00
  int32_t numButtons = 0;      // +0x04
  int32_t highlightId = 0;     // +0x08
  int32_t pressedId = 0;       // +0x0c
  int32_t field10 = 0;         // +0x10
  int32_t buttonWidth = 0;     // +0x14
  int32_t buttonHeight = 0;    // +0x18
  int32_t field1c = 0;         // +0x1c
};

// aMechIcon (0x518 bytes, vtable 0x00780cd8); docs/iface.md, "The buttons".
class aMechIcon : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x518); }
  aMechIcon() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006d0570 ??_EaMechIcon@@UAEPAXI@Z (aMechIcon::`vector deleting destructor')
  ~aMechIcon() override { aMechIcon::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006c8c60 ?init@aMechIcon@@UAEJJJJJPAD@Z (aMechIcon::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006c8d50 ?destroy@aMechIcon@@UAEXXZ (aMechIcon::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006c8db0 ?draw@aMechIcon@@UAEXXZ (aMechIcon::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006c8e10 ?enter@aMechIcon@@UAEXXZ (aMechIcon::enter)
  void enter() override;
  // MCX.EXE 2.99.7.2601 @ 0x006c8e40 ?leave@aMechIcon@@UAEXXZ (aMechIcon::leave)
  void leave() override;
  // MCX.EXE 2.99.7.2601 @ 0x006c9310 ?display@aMechIcon@@UAEXXZ (aMechIcon::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x006c9360 ?SetID@aMechIcon@@QAEXJ@Z (aMechIcon::SetID)
  void SetID(int32_t newId);
  // MCX.EXE 2.99.7.2601 @ 0x006c9430 ?SetFullUpdate@aMechIcon@@QAEXH@Z (aMechIcon::SetFullUpdate)
  void SetFullUpdate(int32_t on);
  // MCX.EXE 2.99.7.2601 @ 0x006c8ea0 ?DrawParts@aMechIcon@@IAEXXZ (aMechIcon::DrawParts)
  void DrawParts();
  // MCX.EXE 2.99.7.2601 @ 0x006c9150 ?GetColors@aMechIcon@@IAEXXZ (aMechIcon::GetColors)
  void GetColors();

  int32_t partId = 0;              // +0x4ac
  GameObject* object = nullptr;    // +0x4b0 the unit
  int32_t flash = 0;               // +0x4b4 changed parts drawn in color 0x10
  uint8_t colors[8] = {};          // +0x4b8 each part's color
  int32_t changed[8] = {};         // +0x4c0
  int32_t dirty[8] = {};           // +0x4e0
  int32_t numParts = 0;            // +0x500
  uint32_t lastDraw = 0;           // +0x504 the tick of the last draw
  int32_t shapeX = 0;              // +0x508 where the parts are drawn
  int32_t shapeY = 0;              // +0x50c
  aPort* savePort = nullptr;       // +0x510 art packet 10
  uint8_t* shapes = nullptr;       // +0x514 the damage display's shape table (guiHeap)
};

// FriendlyMechIcon (0x538 bytes, vtable 0x00780ba4).
class FriendlyMechIcon : public aMechIcon {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x538); }
  FriendlyMechIcon() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006d0530 ??_EFriendlyMechIcon@@UAEPAXI@Z (FriendlyMechIcon::`vector deleting destructor')
  ~FriendlyMechIcon() override { FriendlyMechIcon::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006c9450 ?init@FriendlyMechIcon@@UAEJJJJJPAD@Z (FriendlyMechIcon::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006c94f0 ?destroy@FriendlyMechIcon@@UAEXXZ (FriendlyMechIcon::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006c9530 ?enter@FriendlyMechIcon@@UAEXXZ (FriendlyMechIcon::enter)
  void enter() override;
  // MCX.EXE 2.99.7.2601 @ 0x006c97b0 ?draw@FriendlyMechIcon@@UAEXXZ (FriendlyMechIcon::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006c9830 ?display@FriendlyMechIcon@@UAEXXZ (FriendlyMechIcon::display)
  void display() override;
  using aObject::drawBox;
  // MCX.EXE 2.99.7.2601 @ 0x006c9840 ?drawBox@FriendlyMechIcon@@UAEXEJJJJ@Z (FriendlyMechIcon::drawBox)
  void drawBox(uint8_t color, int32_t left, int32_t top, int32_t right, int32_t bottom) override;
  // MCX.EXE 2.99.7.2601 @ 0x006c9bf0 ?SetID@FriendlyMechIcon@@QAEXJ@Z (FriendlyMechIcon::SetID)
  void SetID(int32_t newId);
  // MCX.EXE 2.99.7.2601 @ 0x006c9920 ?DrawPilot@FriendlyMechIcon@@IAEXXZ (FriendlyMechIcon::DrawPilot)
  void DrawPilot();
  // MCX.EXE 2.99.7.2601 @ 0x006c9a90 ?DrawWeapon@FriendlyMechIcon@@IAEXXZ (FriendlyMechIcon::DrawWeapon)
  void DrawWeapon();

  int32_t active = 0;              // +0x518 awake (ActivateMech), shown on the bar
  int32_t lance = 0;               // +0x51c the lance's id, 5 for none
  int32_t placeX = 0;              // +0x520 where PlaceButtons puts it
  int32_t step = 0;                // +0x524 how far it moves each dance frame
  int32_t field528 = 0;            // +0x528 the lance's point
  aPort* picture = nullptr;        // +0x52c the pilot's picture
  int32_t field530 = 0;            // +0x530 art packet 4 loaded (the pilot out)
  int32_t field534 = 0;            // +0x534 art packet 3 loaded (the pilot badly hurt)
};

// aSalvageIcon; docs/iface.md, "Ported in part 2".
class aSalvageIcon : public aObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006c9e10 ?display@aSalvageIcon@@UAEXXZ (aSalvageIcon::display)
  void display() override;

  struct Node {
    GameObject* object;
    Node* next;
  };
  Node* list = nullptr;  // +0x4ac
};

// A lance's icon on the control bar (0x4d0 bytes, vtable 0x0078093c).
class LanceIcon : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4d0); }
  LanceIcon() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006caee0 ??_ELanceIcon@@UAEPAXI@Z (LanceIcon::`vector deleting destructor')
  ~LanceIcon() override { LanceIcon::destroy(); }
  using aObject::init;
  // MCX.EXE 2.99.7.2601 @ 0x006caf90 ?init@LanceIcon@@QAEJF@Z (LanceIcon::init)
  int32_t init(int16_t lance);
  // MCX.EXE 2.99.7.2601 @ 0x006cb1d0 ?destroy@LanceIcon@@UAEXXZ (LanceIcon::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006caed0 ?draw@LanceIcon@@UAEXXZ (LanceIcon::draw)
  void draw() override {}
  // MCX.EXE 2.99.7.2601 @ 0x006cb2c0 ?display@LanceIcon@@UAEXXZ (LanceIcon::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x006cb400 ?handleEvent@LanceIcon@@UAEXPAVaEvent@@@Z (LanceIcon::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x006cb640 ?enter@LanceIcon@@UAEXXZ (LanceIcon::enter)
  void enter() override;
  // MCX.EXE 2.99.7.2601 @ 0x006cb770 ?leave@LanceIcon@@UAEXXZ (LanceIcon::leave)
  void leave() override;
  // MCX.EXE 2.99.7.2601 @ 0x006cb790 ?ShowTest@LanceIcon@@QAEXXZ (LanceIcon::ShowTest)
  void ShowTest();
  // MCX.EXE 2.99.7.2601 @ 0x006cb7d0 ?getNumActiveMovers@LanceIcon@@QAEJXZ (LanceIcon::getNumActiveMovers)
  int32_t getNumActiveMovers();

  MoverGroup* group = nullptr;  // +0x4ac HomeCommander's group
  int32_t id = -1;              // +0x4b0 the group's id
  int32_t moverCount = 0;       // +0x4b4 (DancingButtons)
  aPort* gold = nullptr;        // +0x4b8 guiubf<n>.tga
  aPort* firstCap = nullptr;    // +0x4bc guiub01.tga
  aPort* shortLine = nullptr;   // +0x4c0 guiub02.tga
  aPort* longLine = nullptr;    // +0x4c4 guiub03.tga
  aPort* secondCap = nullptr;   // +0x4c8 guiub04.tga
  int32_t field4cc = 0;         // +0x4cc
};

// The control bar (0x514 bytes, vtable 0x00780800).
class aMechBar : public aObject, public virtual aBaseBar {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x514); }
  // MCX.EXE 2.99.7.2601 @ 0x006c9eb0 ??0aMechBar@@QAE@XZ (aMechBar::aMechBar)
  aMechBar();
  // MCX.EXE 2.99.7.2601 @ 0x006c9fb0 ??_EaMechBar@@UAEPAXI@Z (aMechBar::`vector deleting destructor')
  ~aMechBar() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x006c9fe0 ?init@aMechBar@@UAEJJJJJPAD@Z (aMechBar::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ca070 ?destroy@aMechBar@@UAEXXZ (aMechBar::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006ca090 ?display@aMechBar@@UAEXXZ (aMechBar::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x006ca290 ?handleEvent@aMechBar@@UAEXPAVaEvent@@@Z (aMechBar::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ca2f0 ?resize@aMechBar@@UAEXJJ@Z (aMechBar::resize)
  void resize(int32_t w, int32_t h) override;

  // MCX.EXE 2.99.7.2601 @ 0x006ca330 ?cleanUp@aMechBar@@QAEXXZ (aMechBar::cleanUp)
  void cleanUp();
  // MCX.EXE 2.99.7.2601 @ 0x006ca390 ?AddButton@aMechBar@@QAEJPAVFriendlyMechIcon@@@Z (aMechBar::AddButton)
  int32_t AddButton(FriendlyMechIcon* icon);
  // MCX.EXE 2.99.7.2601 @ 0x006ca420 ?RemoveButton@aMechBar@@QAEJF@Z (aMechBar::RemoveButton)
  int32_t RemoveButton(int16_t index);
  // MCX.EXE 2.99.7.2601 @ 0x006ca4e0 ?RemoveButton@aMechBar@@QAEJK@Z (aMechBar::RemoveButton)
  int32_t RemoveButton(uint32_t partId);
  // MCX.EXE 2.99.7.2601 @ 0x006ca550 ?GetButtonFromIndex@aMechBar@@QAEPAVFriendlyMechIcon@@F@Z (aMechBar::GetButtonFromIndex)
  FriendlyMechIcon* GetButtonFromIndex(int16_t index);
  // MCX.EXE 2.99.7.2601 @ 0x006ca590 ?GetButtonFromID@aMechBar@@QAEPAVFriendlyMechIcon@@J@Z (aMechBar::GetButtonFromID)
  FriendlyMechIcon* GetButtonFromID(int32_t partId);
  // MCX.EXE 2.99.7.2601 @ 0x006caba0 ?PlaceButtons@aMechBar@@QAEXH@Z (aMechBar::PlaceButtons)
  void PlaceButtons(int32_t dance);
  // MCX.EXE 2.99.7.2601 @ 0x006cae40 ?InitLances@aMechBar@@QAEJXZ (aMechBar::InitLances)
  int32_t InitLances();
  // MCX.EXE 2.99.7.2601 @ 0x006caf10 ?DestroyLances@aMechBar@@QAEXXZ (aMechBar::DestroyLances)
  void DestroyLances();
  // MCX.EXE 2.99.7.2601 @ 0x006caf50 ?GetLanceIconFromID@aMechBar@@QAEPAVLanceIcon@@J@Z (aMechBar::GetLanceIconFromID)
  LanceIcon* GetLanceIconFromID(int32_t id);

  // +0x4ac the vbtable pointer (aBaseBar at +0x4f4)
  int32_t dancing = 0;                     // +0x4b0 the buttons are moving (no lines drawn)
  FriendlyMechIcon* buttons[12] = {};      // +0x4b4
  LanceIcon* lances[4] = {};               // +0x4e4
};

// The in-mission interface (theInterface 0x007ab1dc; 0x28c bytes from guiHeap). Its key commands are words of a
// key (low 16 bits) and shift (bit 16), control (bit 20) and alt (bit 24) flags: docs/iface.md.
class InterfaceObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006cb8e0 ??2InterfaceObject@@SAPAXI@Z (InterfaceObject::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006cb900 ??3InterfaceObject@@SAXPAX@Z (InterfaceObject::operator delete)
  static void operator delete(void* p);
  // MCX.EXE 2.99.7.2601 @ 0x006cb820 ??0InterfaceObject@@QAE@XZ (InterfaceObject::InterfaceObject)
  InterfaceObject();

  // MCX.EXE 2.99.7.2601 @ 0x006cb920 ?init@InterfaceObject@@QAEJXZ (InterfaceObject::init)
  int32_t init();
  // MCX.EXE 2.99.7.2601 @ 0x006cc450 ?destroy@InterfaceObject@@QAEXXZ (InterfaceObject::destroy)
  void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x006d01c0 ?StartScenario@InterfaceObject@@QAEJXZ (InterfaceObject::StartScenario)
  int32_t StartScenario();
  // MCX.EXE 2.99.7.2601 @ 0x006d0320 ?EndScenario@InterfaceObject@@QAEXXZ (InterfaceObject::EndScenario)
  void EndScenario();
  // MCX.EXE 2.99.7.2601 @ 0x006d0450 ?AddMech@InterfaceObject@@QAEJJJHH@Z (InterfaceObject::AddMech)
  int32_t AddMech(int32_t partId, int32_t lance, int32_t active, int32_t onBar);
  // MCX.EXE 2.99.7.2601 @ 0x006d05a0 ?ActivateMech@InterfaceObject@@QAEXJ@Z (InterfaceObject::ActivateMech)
  void ActivateMech(int32_t partId);
  // MCX.EXE 2.99.7.2601 @ 0x006d05f0 ?RemoveMech@InterfaceObject@@QAEXJ@Z (InterfaceObject::RemoveMech)
  void RemoveMech(int32_t partId);
  // MCX.EXE 2.99.7.2601 @ 0x006d0780 ?UpdateInterface@InterfaceObject@@QAEXXZ (InterfaceObject::UpdateInterface)
  void UpdateInterface();
  // MCX.EXE 2.99.7.2601 @ 0x006d34d0 ?GetMechIconFromID@InterfaceObject@@QAEPAVFriendlyMechIcon@@J@Z (InterfaceObject::GetMechIconFromID)
  FriendlyMechIcon* GetMechIconFromID(int32_t partId);
  // MCX.EXE 2.99.7.2601 @ 0x006d0790 ?IsSelected@InterfaceObject@@QAEHJ@Z (InterfaceObject::IsSelected)
  int32_t IsSelected(int32_t partId);
  // MCX.EXE 2.99.7.2601 @ 0x006d07d0 ?IsSelected@InterfaceObject@@QAEHPAVMoverGroup@@@Z (InterfaceObject::IsSelected)
  int32_t IsSelected(MoverGroup* group);
  // MCX.EXE 2.99.7.2601 @ 0x006d0810 ?SelectMech@InterfaceObject@@QAEXJ@Z (InterfaceObject::SelectMech)
  void SelectMech(int32_t partId);
  // MCX.EXE 2.99.7.2601 @ 0x006d08a0 ?SelectVisibleMechs@InterfaceObject@@QAEXXZ (InterfaceObject::SelectVisibleMechs)
  void SelectVisibleMechs();
  // MCX.EXE 2.99.7.2601 @ 0x006d09c0 ?DeselectMech@InterfaceObject@@QAEXJ@Z (InterfaceObject::DeselectMech)
  void DeselectMech(int32_t partId);
  // MCX.EXE 2.99.7.2601 @ 0x006d0b10 ?SelectEnemy@InterfaceObject@@QAEXJ@Z (InterfaceObject::SelectEnemy)
  void SelectEnemy(int32_t partId);
  // MCX.EXE 2.99.7.2601 @ 0x006d0b70 ?DeselectEnemy@InterfaceObject@@QAEXXZ (InterfaceObject::DeselectEnemy)
  void DeselectEnemy();
  // MCX.EXE 2.99.7.2601 @ 0x006d0bb0 ?SelectLance@InterfaceObject@@QAEXPAVMoverGroup@@@Z (InterfaceObject::SelectLance)
  void SelectLance(MoverGroup* group);
  // MCX.EXE 2.99.7.2601 @ 0x006d0cc0 ?DeselectLance@InterfaceObject@@QAEXPAVMoverGroup@@@Z (InterfaceObject::DeselectLance)
  void DeselectLance(MoverGroup* group);
  // MCX.EXE 2.99.7.2601 @ 0x006d0d70 ?ClearMechSelection@InterfaceObject@@QAEXXZ (InterfaceObject::ClearMechSelection)
  void ClearMechSelection();
  // MCX.EXE 2.99.7.2601 @ 0x006d0e30 ?IsOurs@InterfaceObject@@QAEHF@Z (InterfaceObject::IsOurs)
  int32_t IsOurs(int16_t partId);
  // MCX.EXE 2.99.7.2601 @ 0x006d0ea0 ?ObjectAttacked@InterfaceObject@@QAEXJ@Z (InterfaceObject::ObjectAttacked)
  void ObjectAttacked(int32_t) {}
  // MCX.EXE 2.99.7.2601 @ 0x006d2c00 ?JumperSelected@InterfaceObject@@QAEHXZ (InterfaceObject::JumperSelected)
  int32_t JumperSelected();
  // MCX.EXE 2.99.7.2601 @ 0x006d2f70 ?AnySelected@InterfaceObject@@QAEHH@Z (InterfaceObject::AnySelected)
  int32_t AnySelected(int32_t withWeapons);
  // MCX.EXE 2.99.7.2601 @ 0x006d3070 ?setUnit@InterfaceObject@@QAEXJJPAPAVGameObject@@J@Z (InterfaceObject::setUnit)
  void setUnit(int32_t lance, int32_t count, GameObject** movers, int32_t point);
  // MCX.EXE 2.99.7.2601 @ 0x006d3180 ?setPoint@InterfaceObject@@QAEXJH@Z (InterfaceObject::setPoint)
  void setPoint(int32_t partId, int32_t on);
  // MCX.EXE 2.99.7.2601 @ 0x006d0eb0 ?UpdateMouseState@InterfaceObject@@QAEXPAVaEvent@@@Z (InterfaceObject::UpdateMouseState)
  void UpdateMouseState(aEvent* event);
  // MCX.EXE 2.99.7.2601 @ 0x006d2990 ?CallStrike@InterfaceObject@@QAEXHPAVvector_3d@@PAVGameObject@@HHM@Z (InterfaceObject::CallStrike)
  void CallStrike(int32_t strikeType, vector_3d* position, GameObject* target, int32_t commanderStrike,
                  int32_t clanStrike, float time);
  // MCX.EXE 2.99.7.2601 @ 0x006d2b60 ?AddSalvageIcon@InterfaceObject@@QAEXPAVGameObject@@@Z (InterfaceObject::AddSalvageIcon): never called; preserved.
  void AddSalvageIcon(GameObject* object);
  // MCX.EXE 2.99.7.2601 @ 0x006d2ba0 ?HideTags@InterfaceObject@@QAEXXZ (InterfaceObject::HideTags)
  void HideTags();
  // MCX.EXE 2.99.7.2601 @ 0x006d2bd0 ?WhackTags@InterfaceObject@@QAEXXZ (InterfaceObject::WhackTags): never called; preserved.
  void WhackTags();
  // MCX.EXE 2.99.7.2601 @ 0x006d2c60 ?JumpOK@InterfaceObject@@QAEHVvector_3d@@PAVGameObject@@H@Z (InterfaceObject::JumpOK)
  int32_t JumpOK(vector_3d position, GameObject* object, int32_t queued);
  // MCX.EXE 2.99.7.2601 @ 0x006d31b0 ?setCursorOffset@InterfaceObject@@QAEXVvector_2d@@@Z (InterfaceObject::setCursorOffset)
  void setCursorOffset(vector_2d mouse);
  // MCX.EXE 2.99.7.2601 @ 0x006d3330 ?refitCheck@InterfaceObject@@QAEHPAVGameObject@@@Z (InterfaceObject::refitCheck)
  int32_t refitCheck(GameObject* target);
  // MCX.EXE 2.99.7.2601 @ 0x006d33c0 ?getFixedCheck@InterfaceObject@@QAEHPAVGameObject@@@Z (InterfaceObject::getFixedCheck)
  int32_t getFixedCheck(GameObject* building);
  // MCX.EXE 2.99.7.2601 @ 0x006cc4c0 ?handleEvent@InterfaceObject@@QAEXPAVaEvent@@@Z (InterfaceObject::handleEvent)
  void handleEvent(aEvent* event);

 private:
  void updateCursor(aEvent& event, vector_2d& m, vector_3d& pos);  // part of UpdateMouseState 0x006d0eb0
  // The parts of handleEvent 0x006cc4c0 (docs/iface.md, "Keys and clicks").
  void keyDown(aEvent* event);
  void keyUp(aEvent* event);
  void leftDown(aEvent* event);
  void mouseMove(aEvent* event);
  void leftUp(aEvent* event);
  void dragRelease(aEvent* event);
  void clickOrder(aEvent* event, aObject* pane, Camera* camera);
  uint32_t key(int32_t offset) const { return keys[(offset - 0x118) / 4]; }

 public:
  vector_3d mouseWorld{};               // +0x00 handleEvent's inverseProject into the world (0x6ce402)
  int16_t numSelected = 0;              // +0x0c the ids in selected
  int16_t field0e = 0;                  // +0x0e
  int32_t viewDirection = 0;            // +0x10 the main view's scroll (ScrollScreen)
  int32_t mapDirection = 0;             // +0x14 the tactical map's scroll
  int32_t field18 = 0;                  // +0x18
  int16_t shuffleFrames = 0;            // +0x1c the dance's frames ("Shuffle Frames")
  int32_t canCapture = 0;               // +0x20 the object under the cursor can be captured
  int32_t captureBlocked = 0;           // +0x24 and something stops it
  int32_t cursorBase = 0;               // +0x28
  Parser* parser = nullptr;             // +0x2c
  aMechBar* mechBar = nullptr;          // +0x30
  FriendlyMechIcon* reserve[24] = {};   // +0x34 the units not on the bar
  int32_t numReserve = 0;               // +0x94
  int32_t field98 = 0;                  // +0x98
  TacticalMap* tacMap = nullptr;        // +0x9c (Terrain::init sets it)
  int32_t order = 0;                    // +0xa0 the order picked
  int32_t fielda4 = 0;                  // +0xa4
  int16_t dragDistance = 0;             // +0xa8 "Drag Distance"
  int16_t scrollSpeed = 0;              // +0xaa "Scroll Speed"
  int16_t tacScrollSpeed = 0;           // +0xac "Tac Scroll Speed"
  int16_t scrollStart = 0;              // +0xae "Scroll Start"
  int32_t fieldb0 = 0;                  // +0xb0
  int32_t fieldb4 = 0;                  // +0xb4
  int32_t selected[12] = {};            // +0xb8 the selected units' part ids
  MoverGroup* selectedLances[4] = {};   // +0xe8
  int16_t numSelectedLances = 0;        // +0xf8
  float fieldfc = 0;                    // +0xfc
  float field100 = 0;                   // +0x100
  int32_t field104 = 0;                 // +0x104
  int32_t field108 = 0;                 // +0x108
  int32_t mouseClass = 0;               // +0x10c what is under the cursor (docs/iface.md, "The cursor")
  GameObject* mouseObject = nullptr;    // +0x110 the object under the cursor
  GameObject* selectedEnemy = nullptr;  // +0x114
  uint32_t keys[77] = {};               // +0x118 the key commands (docs/iface.md)
  int32_t field24c = 0;                 // +0x24c
  aObject* salvageIcon = nullptr;       // +0x250
  aFloatHelp* tags[12] = {};            // +0x254 the floating tags
  int32_t jumpMode = 0;                 // +0x284 the jump order is picked
  int32_t jumpCursor = 0;               // +0x288 what UpdateMouseState showed for it
};

extern aCallback* scrollCallback;      // 0x00808034
extern aCallback* moveCallback;        // 0x00808038
extern aObject* dragTarget;            // 0x00808044
extern GameObject* selectedBuilding;   // 0x00808048
extern uint8_t danceStep;              // 0x0080802c
extern int16_t danceFrames;            // 0x0080802e
extern const uint8_t lanceColorArray[8];  // 0x0079621c

// The game's calls of theInterface (the call sites' addresses in docs/iface.md). FIX (A): docs/fixes.md
// (theInterface): with no interface nothing runs (the original calls through address 0).
void interfaceStartScenario();                                                  // 0x6d01c0
void interfaceEndScenario();                                                    // 0x6d0320
void interfaceAddMech(int32_t partId, int32_t lance, int32_t active, int32_t onBar);  // 0x6d0450
void interfaceActivateMech(int32_t partId);                                     // 0x6d05a0
void interfaceRemoveMech(int32_t partId);                                       // 0x6d05f0
FriendlyMechIcon* interfaceMechIcon(int32_t partId);                            // 0x6d34d0
void interfaceSetPoint(int32_t partId, int32_t on);                            // 0x6d3180
void interfaceObjectAttacked(int32_t partId);                                  // 0x6d0ea0
void interfaceHideTags();                                                       // 0x6d2ba0
void interfaceHandleEvent(aEvent* event);                                       // 0x6cc4c0
void interfaceCallStrike(int32_t strikeType, vector_3d* position, GameObject* target, int32_t commanderStrike,
                         int32_t clanStrike, float time);                       // 0x6d2990

// MCX.EXE 2.99.7.2601 @ 0x006c88a0 ?UpdateMouseStateCallback@@YAXXZ (UpdateMouseStateCallback)
void UpdateMouseStateCallback();
// MCX.EXE 2.99.7.2601 @ 0x006c88c0 ?HealAll@@YAXXZ (HealAll)
void HealAll();
// MCX.EXE 2.99.7.2601 @ 0x006c8a20 ?DeadEye@@YAXXZ (DeadEye)
void DeadEye();
// MCX.EXE 2.99.7.2601 @ 0x006c8ac0 ?Test3@@YAXXZ (Test3): never called; preserved.
void Test3();

// MCX.EXE 2.99.7.2601 @ 0x006ca610 ?DancingButtons@@YAXXZ (DancingButtons)
void DancingButtons();
// MCX.EXE 2.99.7.2601 @ 0x006cab60 ?CompareButtons@@YAHPBX0@Z (CompareButtons)
int CompareButtons(const void* a, const void* b);
// MCX.EXE 2.99.7.2601 @ 0x006c7f90 ?mechIconHandleEvent@@YAXPAVaObject@@PAVaEvent@@@Z (mechIconHandleEvent)
void mechIconHandleEvent(aObject* object, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x006c87f0 ?PaintSelBox@@YAXPAVaObject@@@Z (PaintSelBox): never called; preserved.
void PaintSelBox(aObject* object);
// MCX.EXE 2.99.7.2601 @ 0x006c8880 ?SelBoxEvent@@YAXPAVaObject@@PAVaEvent@@@Z (SelBoxEvent): never called; preserved.
void SelBoxEvent(aObject* object, aEvent* event);
