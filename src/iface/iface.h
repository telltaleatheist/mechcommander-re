#pragma once
// iface\Iface.cpp (the original's L:\mcx\iface\Iface.cpp): the in-mission interface, its control bar of unit
// buttons and its lance icons. docs/iface.md.
#include <cstddef>
#include <cstdint>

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

// What the interface calls of the functions MC1-214 and MC1-215 port. Unset: nothing happens and nothing is selected.
struct InterfaceHooks {
  void (*mechIconSetId)(FriendlyMechIcon* icon, int32_t partId) = nullptr;  // stands for FriendlyMechIcon::SetID 0x006c9bf0 (MC1-214)
  // FriendlyMechIcon's overrides (vtable 0x00780ba4); unset, aObject's run in their place.
  int32_t (*mechIconInit)(FriendlyMechIcon* icon, int32_t x, int32_t y, int32_t w, int32_t h, const char* name) = nullptr;  // stands for FriendlyMechIcon::init 0x006c9450 (MC1-214)
  void (*mechIconDestroy)(FriendlyMechIcon* icon) = nullptr;  // stands for FriendlyMechIcon::destroy 0x006c94f0 (MC1-214)
  void (*mechIconDraw)(FriendlyMechIcon* icon) = nullptr;  // stands for FriendlyMechIcon::draw 0x006c97b0 (MC1-214)
  void (*mechIconDisplay)(FriendlyMechIcon* icon) = nullptr;  // stands for FriendlyMechIcon::display 0x006c9830 (MC1-214)
  void (*mechIconDrawBox)(FriendlyMechIcon* icon, uint8_t color, int32_t l, int32_t t, int32_t r, int32_t b) = nullptr;  // stands for FriendlyMechIcon::drawBox 0x006c9840 (MC1-214)
  void (*mechIconHandleEvent)(aObject* object, aEvent* event) = nullptr;  // stands for mechIconHandleEvent 0x006c7f90 (MC1-214)
  int32_t (*isSelected)(int32_t partId) = nullptr;  // stands for InterfaceObject::IsSelected(long) 0x006d0790 (MC1-214)
  int32_t (*isLanceSelected)(MoverGroup* group) = nullptr;  // stands for InterfaceObject::IsSelected(MoverGroup*) 0x006d07d0 (MC1-214)
  int32_t (*isOurs)(int16_t partId) = nullptr;  // stands for InterfaceObject::IsOurs 0x006d0e30 (MC1-214)
  void (*clearMechSelection)() = nullptr;  // stands for InterfaceObject::ClearMechSelection 0x006d0d70 (MC1-214)
  void (*deselectEnemy)() = nullptr;  // stands for InterfaceObject::DeselectEnemy 0x006d0b70 (MC1-214)
  void (*selectLance)(MoverGroup* group) = nullptr;  // stands for InterfaceObject::SelectLance 0x006d0bb0 (MC1-214)
  void (*deselectLance)(MoverGroup* group) = nullptr;  // stands for InterfaceObject::DeselectLance 0x006d0cc0 (MC1-214)
  Parser* (*newParser)() = nullptr;  // stands for operator new(0x50) and Parser::Parser 0x006d3530 (MC1-214)
  void (*deleteParser)(Parser* parser) = nullptr;  // stands for operator delete on the Parser (MC1-214)
  void (*parserInit)(Parser* parser) = nullptr;  // stands for Parser::init 0x006d3580 (MC1-214)
  void (*parserClearSubjects)(Parser* parser) = nullptr;  // stands for Parser::ClearSubjects 0x006d39d0 (MC1-214)
  void (*parserAddLance)(Parser* parser, MoverGroup* group, int32_t add) = nullptr;  // stands for Parser::AddSubject 0x006d3630 (MC1-214)
  void (*parserRemoveLance)(Parser* parser, MoverGroup* group) = nullptr;  // stands for Parser::RemoveSubject 0x006d3960 (MC1-214)
  void (*parserRemovePart)(Parser* parser, int32_t partId) = nullptr;  // stands for Parser::RemoveSubject 0x006d37b0 (MC1-214)
  void (*hideTags)() = nullptr;  // stands for InterfaceObject::HideTags 0x006d2ba0 (MC1-215)
  // FIX (A): docs/fixes.md (InterfaceHooks::called): watches each call the game makes of the interface (the method's
  // address and its arguments), before it runs; returns nothing and changes nothing. For the tests.
  void (*called)(uint32_t address, int32_t a, int32_t b, int32_t c, int32_t d) = nullptr;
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

// A unit's button on the control bar. Its code is MC1-214's; the class is declared here at its true size (0x538,
// vtable 0x00780ba4 over aMechIcon's 0x00780cd8) with the fields the bar reads.
class FriendlyMechIcon : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x538); }
  FriendlyMechIcon() = default;
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  void destroy() override;
  void draw() override;
  void display() override;
  using aObject::drawBox;
  void drawBox(uint8_t color, int32_t left, int32_t top, int32_t right, int32_t bottom) override;

  int32_t partId = 0;              // +0x4ac (aMechIcon's)
  uint8_t unused4b0[0x60] = {};    // +0x4b0
  int32_t field510 = 0;            // +0x510
  int32_t field514 = 0;            // +0x514
  int32_t active = 0;              // +0x518 awake (ActivateMech), shown on the bar
  int32_t lance = 0;               // +0x51c the lance's id, 5 for none
  int32_t placeX = 0;              // +0x520 where PlaceButtons puts it
  int32_t step = 0;                // +0x524 how far it moves each dance frame
  int32_t field528 = 0;            // +0x528
  aPort* picture = nullptr;        // +0x52c
  uint8_t unused530[8] = {};       // +0x530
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

  int32_t field00 = 0;                  // +0x00
  int32_t field04 = 0;                  // +0x04
  int32_t field08 = 0;                  // +0x08
  int16_t numSelected = 0;              // +0x0c the ids in selected
  int16_t field0e = 0;                  // +0x0e
  int32_t viewDirection = 0;            // +0x10 the main view's scroll (ScrollScreen)
  int32_t mapDirection = 0;             // +0x14 the tactical map's scroll
  int32_t field18 = 0;                  // +0x18
  int16_t shuffleFrames = 0;            // +0x1c the dance's frames ("Shuffle Frames")
  int32_t field20 = 0;                  // +0x20
  int32_t field24 = 0;                  // +0x24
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
  int32_t fielde8[4] = {};              // +0xe8
  int16_t fieldf8 = 0;                  // +0xf8
  float fieldfc = 0;                    // +0xfc
  float field100 = 0;                   // +0x100
  int32_t field104 = 0;                 // +0x104
  int32_t field108 = 0;                 // +0x108
  int32_t field10c = 0;                 // +0x10c
  int32_t field110 = 0;                 // +0x110
  GameObject* field114 = nullptr;       // +0x114
  uint32_t keys[77] = {};               // +0x118 the key commands (docs/iface.md)
  int32_t field24c = 0;                 // +0x24c
  aObject* salvageIcon = nullptr;       // +0x250
  aFloatHelp* tags[12] = {};            // +0x254 the floating tags
  int32_t field284 = 0;                 // +0x284
  int32_t field288 = 0;                 // +0x288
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

// MCX.EXE 2.99.7.2601 @ 0x006ca610 ?DancingButtons@@YAXXZ (DancingButtons)
void DancingButtons();
// MCX.EXE 2.99.7.2601 @ 0x006cab60 ?CompareButtons@@YAHPBX0@Z (CompareButtons)
int CompareButtons(const void* a, const void* b);
