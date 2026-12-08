#include "iface/iface.h"

#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>

#include "Camera/viewwin.h"
#include "mission/mission.h"
#include "Object/team.h"
#include "Object/objtype.h"
#include "Camera/camera.h"
#include "iface/parser.h"
#include "mission/scenario.h"
#include "gui/display.h"
#include "gui/afont.h"
#include "crt/ftol.h"
#include "Vfx/sprites.h"
#include "Vfx/canvas.h"
#include "Lib/Cident.h"
#include "Color/Color.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Object/comndr.h"
#include "Object/gameobj.h"
#include "Object/group.h"
#include "Object/mover.h"
#include "Object/objevnt.h"
#include "Object/objque.h"
#include "Object/warrior.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "Terrain/terrmap.h"
#include "Vfx/vfx.h"
#include "crt/qsort.h"
#include "gui/ahelp.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/winput.h"
#include "main.h"
#include "crt/x87cmp.h"
#include "network/multplyr.h"
#include "Object/artlry.h"
#include "Object/bldng.h"
#include "Object/bridge.h"
#include "Object/cmponent.h"
#include "Object/gate.h"
#include "Object/mech.h"
#include "Object/tbldng.h"
#include "Object/train.h"
#include "Object/turret.h"

InterfaceHooks interfaceHooks;
aCallback* scrollCallback = nullptr;    // 0x00808034
aCallback* moveCallback = nullptr;      // 0x00808038
aObject* dragTarget = nullptr;          // 0x00808044
GameObject* selectedBuilding = nullptr; // 0x00808048
uint8_t danceStep = 0;                  // 0x0080802c
int16_t danceFrames = 0;                // 0x0080802e
const uint8_t lanceColorArray[8] = {0xee, 0xe5, 0x0e, 0xb5, 0x12, 0, 0, 0};  // 0x0079621c
const int32_t salvageOffsetX = 20;   // 0x00796224 sx
const int32_t salvageOffsetY = -10;  // 0x00796228 sy

namespace {
// SM_CXDRAG. FIX (A): docs/fixes.md (InterfaceObject::init).
constexpr int16_t kDragWidth = 4;

InterfaceObject* iface() { return events.theInterface; }

// The bar's lance i, none past the four or with no bar (the original's inline getter in DancingButtons).
LanceIcon* lanceAt(aMechBar* bar, int32_t i) { return bar != nullptr && i < 4 ? bar->lances[i] : nullptr; }

// A key command word: the key in the low 16 bits, the flags at 16, 20 and 24 kept (init 0x6cb920).
void setKey(uint32_t& word, uint32_t key) { word = (word & 0x1110000u) + key; }
void setShift(uint32_t& word) { word = (word & 0xfffeffffu) + 0x10000u; }
void setCtrl(uint32_t& word) { word = (word & 0xffefffffu) + 0x100000u; }
void setAlt(uint32_t& word) { word = (word & 0xfeffffffu) + 0x1000000u; }

uint32_t ticks() { return ::display.tickCount != nullptr ? ::display.tickCount() : 0; }  // GetTickCount

bool isMoverClass(const BaseObject* object) {
  const int32_t cls = object->objectClass;
  return cls == 2 || cls == 3 || cls == 4 || cls == 8;
}

void freeShapes(uint8_t*& shapes) {  // UserHeap::free(guiHeap, +0x514)
  if (shapes != nullptr) sprites::forgetTable(shapes);
  guiHeap->free(shapes);
  shapes = nullptr;
}

void deletePort(aPort*& port) {
  if (port == nullptr) return;
  port->destroy();  // vtable +0x4
  delete port;
  port = nullptr;
}
}  // namespace

// ---- aMechIcon

// MCX.EXE 2.99.7.2601 @ 0x006c8c60 ?init@aMechIcon@@UAEJJJJJPAD@Z (aMechIcon::init)
int32_t aMechIcon::init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name) {
  int32_t result = aObject::init(x, y, w, h, name);
  if (result != 0) return result;
  field58 = 8;
  savePort = new aPort;
  if (savePort == nullptr) return 3;
  result = savePort->init(int32_t(10));
  if (result != 0) return result;
  for (int32_t i = 0; i < 8; i++) {
    colors[i] = 0xff;
    changed[i] = 0;
    dirty[i] = 1;
  }
  setBackColor(0x10);  // +0xb0
  VFX_pane_wipe(portValue->frame(), 0x10);
  shapeX = 0;
  shapeY = 0;
  flash = 0;
  object = nullptr;
  shapes = nullptr;
  lastDraw = ticks();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006c8d50 ?destroy@aMechIcon@@UAEXXZ (aMechIcon::destroy)
void aMechIcon::destroy() {
  deletePort(savePort);
  freeShapes(shapes);
  aObject::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006c8db0 ?draw@aMechIcon@@UAEXXZ (aMechIcon::draw)
void aMechIcon::draw() {
  if (object == nullptr) return;
  GetColors();
  DrawParts();
  const uint8_t status = uint8_t(object->status);  // +0x30, a byte
  if (status == 1 || status == 2) VFX_pane_copy(savePort->frame(), 0, 0, portValue->frame(), shapeX, shapeY, 0xfff);
}

// MCX.EXE 2.99.7.2601 @ 0x006c8e10 ?enter@aMechIcon@@UAEXXZ (aMechIcon::enter)
void aMechIcon::enter() {
  if (parent != nullptr) {  // FIX (A): docs/fixes.md (aMechIcon::enter)
    static_cast<aMechBar*>(parent)->highlightId = partId;
    parent->draw();  // +0x40
  }
  aObject::enter();
}

// MCX.EXE 2.99.7.2601 @ 0x006c8e40 ?leave@aMechIcon@@UAEXXZ (aMechIcon::leave)
void aMechIcon::leave() {
  iface()->tags[0]->ShowGUIWindow(0);  // +0xfc
  if (parent != nullptr) {
    static_cast<aMechBar*>(parent)->highlightId = -1;
    parent->draw();  // +0x40
  }
  application->SetCurrentCursor(0);
  aObject::leave();
}

// MCX.EXE 2.99.7.2601 @ 0x006c8ea0 ?DrawParts@aMechIcon@@IAEXXZ (aMechIcon::DrawParts)
void aMechIcon::DrawParts() {
  for (int16_t i = 0; int32_t(i) < numParts; i++) {
    const uint8_t color = (flash != 0 && changed[i] != 0) ? 0x10 : colors[i];
    if (color != 0xb) {
      const int32_t haze = gamePalette->numBitmapHazeLevels;  // +0x7c
      uint8_t* fades = gamePalette->fadeTables;               // +0x94
      int32_t row;
      switch (color) {
        case 0xeb: row = (haze + 0x11) * 0x200; break;
        case 0xef: row = haze * 0x200 + 0x2300; break;
        case 0xf2: row = haze * 0x200 + 0x2100; break;
        default: row = (haze + 0x12) * 0x200; break;
      }
      AG_shape_lookaside(fades + row);
      AG_shape_translate_draw(port()->frame(), shapes, i, shapeX, shapeY);  // +0xe8
    } else {
      AG_shape_draw(port()->frame(), shapes, i, shapeX, shapeY);  // +0xe8
    }
    if (dirty[i] != 0) dirty[i] = 0;
  }
  if (object == nullptr) VFX_pane_copy(savePort->frame(), 0, 0, portValue->frame(), shapeX, shapeY, 0xfff);
}

// MCX.EXE 2.99.7.2601 @ 0x006c9150 ?GetColors@aMechIcon@@IAEXXZ (aMechIcon::GetColors)
void aMechIcon::GetColors() {
  if (object == nullptr) return;
  auto* mover = static_cast<Mover*>(object);
  const int8_t count = mover->numBodyLocations;  // +0xfc
  auto percent = [](const MoverArmorLocation& a) {  // 0x6c923c
    return int16_t(crt_ftol(std::floor(double(a.cur) * 100.0 / double(a.max))));
  };
  for (int32_t i = 0; i < count; i++) {
    const MoverBodyLocation& body = mover->body[i];  // +0xf8
    uint8_t color;
    if (body.state == 2) {
      color = 0x19;
    } else {
      if (float(body.maxStructure) != body.curStructure) changed[i] = 1;
      const auto* armor = static_cast<const MoverArmorLocation*>(mover->armor);  // +0x10c
      int16_t left;
      if (mover->objectClass == 2 && i > 0 && i < 4) {
        const int16_t front = percent(armor[i]);
        left = percent(armor[i + 7]);
        if (front < left) left = front;
      } else {
        left = percent(armor[i]);
      }
      color = left >= 0x4c ? 0xb : left >= 0x33 ? 0xf2 : left >= 0x1a ? 0xeb : 0xef;
    }
    if (colors[i] != color) {
      colors[i] = color;
      dirty[i] = 1;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006c9310 ?display@aMechIcon@@UAEXXZ (aMechIcon::display)
void aMechIcon::display() {
  if (showing == 0) return;
  if (IsHidden() != 0 && slide == 0) return;  // +0x10c
  if (lastDraw + 500u < ticks()) {
    draw();  // +0x40
    lastDraw = ticks();
  }
  aObject::display();
}

// MCX.EXE 2.99.7.2601 @ 0x006c9360 ?SetID@aMechIcon@@QAEXJ@Z (aMechIcon::SetID): never called; preserved.
void aMechIcon::SetID(int32_t newId) {
  object = static_cast<GameObject*>(objectList->findObjectFromPart(newId));
  if (object == nullptr) {
    ObjectQueue* queue = events.scenario->scenarioObjectList;  // +0x23c
    BaseObject* at = nullptr;
    for (BaseObject* o = queue->traverse(at); o != nullptr; o = queue->traverse(at)) {
      if (o->partId == newId) {
        object = static_cast<GameObject*>(o);
        break;
      }
    }
  }
  if (object != nullptr) {
    partId = newId;
    numParts = static_cast<Mover*>(object)->numBodyLocations;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006c9430 ?SetFullUpdate@aMechIcon@@QAEXH@Z (aMechIcon::SetFullUpdate): never called; preserved.
void aMechIcon::SetFullUpdate(int32_t on) {
  for (int32_t& d : dirty) d = on;
}

// ---- FriendlyMechIcon

// MCX.EXE 2.99.7.2601 @ 0x006c9450 ?init@FriendlyMechIcon@@UAEJJJJJPAD@Z (FriendlyMechIcon::init)
int32_t FriendlyMechIcon::init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name) {
  field534 = 0;
  field530 = 0;
  const int32_t result = aMechIcon::init(x, y, w, h, name);
  if (result != 0) return result;
  picture = new aPort;
  shapeX = 6;
  shapeY = 0x10;
  for (int32_t i = 0; i < 8; i++) {
    changed[i] = 0;
    dirty[i] = 1;
  }
  lance = 5;
  field528 = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006c94f0 ?destroy@FriendlyMechIcon@@UAEXXZ (FriendlyMechIcon::destroy)
void FriendlyMechIcon::destroy() {
  deletePort(picture);
  aMechIcon::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006c9530 ?enter@FriendlyMechIcon@@UAEXXZ (FriendlyMechIcon::enter)
void FriendlyMechIcon::enter() {
  aFloatHelp* tag = iface()->tags[0];
  if (parent != nullptr) {  // FIX (A): docs/fixes.md (aMechIcon::enter)
    static_cast<aMechBar*>(parent)->highlightId = partId;
    parent->draw();  // +0x40
  }
  if (object != nullptr && active != 0 && object->getPilot() != nullptr) {  // +0x110
    char text[100];
    std::snprintf(text, sizeof(text), "%s\n%s", object->getPilot()->callsign,
                  static_cast<Mover*>(object)->getIfaceName());  // +0x368
    tag->object = object;
    tag->setBackColor(0);  // +0xb0
    tag->color = 0xb;
    tag->SetHelpText(text);
    if (object->getWindowsVisible() == events.turn) tag->ShowGUIWindow(1);  // +0x18c, +0xfc
  }
  InterfaceObject* in = iface();
  int32_t cursor = 0;
  if (in->AnySelected(0) != 0) {
    switch (in->order) {
      case 0xb:
      case 0x10: cursor = 6; break;
      case 0xc: cursor = 2; break;
      case 0xd: cursor = 3; break;
      case 0xe: cursor = 4; break;
      case 0xf:
      case 0x17: case 0x18: case 0x19: case 0x1a: case 0x1b: case 0x1c: case 0x1d: case 0x1e: cursor = 5; break;
      case 0x33: cursor = 0xe; break;
      default: {
        // FIX (A): docs/fixes.md (FriendlyMechIcon::enter): no unit, no refit check.
        if (in->numSelected == 1 && object != nullptr && static_cast<Mover*>(object)->needsRefit(0) != 0) {  // +0x2f8
          const int32_t id = in->numSelected < 1 ? -1 : in->selected[0];
          auto* chosen = static_cast<GameObject*>(objectList->findObjectFromPart(id));
          if (chosen != nullptr && chosen->objectClass == 3 && chosen->getRefitPoints() > 0.0f) {  // +0x1b0
            application->SetCurrentCursor(10);
            in->order = 9;
            in->field18 = 0;
            aObject::enter();
            return;
          }
        }
        cursor = 0;
        break;
      }
    }
    if (cursor != 0 && cursor != 0xe && in->AnySelected(1) == 0) {
      aObject::enter();
      return;
    }
  }
  application->SetCurrentCursor(cursor);
  aObject::enter();
}

// MCX.EXE 2.99.7.2601 @ 0x006c97b0 ?draw@FriendlyMechIcon@@UAEXXZ (FriendlyMechIcon::draw)
void FriendlyMechIcon::draw() {
  GameObject* unit = object;
  DrawWeapon();
  aMechIcon::draw();
  // FIX (A): docs/fixes.md (FriendlyMechIcon::draw): a lance past the eight colors.
  FillBox(2, 2, 0x31, 9, lance >= 0 && lance < 8 ? lanceColorArray[lance] : 0);
  if (unit == nullptr) return;  // FIX (A): docs/fixes.md (FriendlyMechIcon::draw)
  if (unit->objectClass == 3) {
    const char* name = static_cast<Mover*>(unit)->getIfaceName();  // +0x368
    if (name != nullptr) {
      aFont::writeString(guiFonts.whiteFont, portValue->frame(), 5, 3, reinterpret_cast<uint8_t*>(const_cast<char*>(name)), -1);
      return;
    }
  }
  DrawPilot();
}

// MCX.EXE 2.99.7.2601 @ 0x006c9830 ?display@FriendlyMechIcon@@UAEXXZ (FriendlyMechIcon::display)
void FriendlyMechIcon::display() {
  if (active != 0) aMechIcon::display();
}

// MCX.EXE 2.99.7.2601 @ 0x006c9840 ?drawBox@FriendlyMechIcon@@UAEXEJJJJ@Z (FriendlyMechIcon::drawBox)
void FriendlyMechIcon::drawBox(uint8_t color, int32_t l, int32_t t, int32_t r, int32_t b) {
  if (iface()->mechBar->dancing != 0) return;
  if (l == -1) l = 0;
  if (t == -1) t = 0;
  if (r == -1) r = width() - 1;   // +0xc
  if (b == -1) b = height() - 1;  // +0x10
  VFX_line_draw(frame(), l, t, r, t, 0, color);  // +0x24
  VFX_line_draw(frame(), l, t, l, b, 0, color);
  VFX_line_draw(frame(), l, b, r, b, 0, color);
  VFX_line_draw(frame(), r, t, r, b, 0, color);
}

// MCX.EXE 2.99.7.2601 @ 0x006c9920 ?DrawPilot@FriendlyMechIcon@@IAEXXZ (FriendlyMechIcon::DrawPilot)
void FriendlyMechIcon::DrawPilot() {
  if (object == nullptr || active == 0) return;
  MechWarrior* pilot = object->getPilot();  // +0x110
  if (pilot == nullptr) return;
  if (pilot->wounds >= 6.0f && field534 == 0) {
    picture->init(int32_t(3));
    field534 = 1;
  }
  const int32_t state = pilot->field34;
  if ((state == 3 || state == 5 || state == 6) && field530 == 0) {
    picture->init(int32_t(4));
    field530 = 1;
  }
  if (pilot->wounds > 0.0f) FillBox(int16_t(crt_ftol(47.0 - double(pilot->wounds) * 3.0)), 0xb, 0x30, 0xd, 0x10);  // 0x6c99ee
  aPort* target = portValue;
  // FIX (A): docs/fixes.md (FriendlyMechIcon::DrawPilot): a picture never loaded has no pane.
  if (picture->frame() != nullptr) VFX_pane_copy(picture->frame(), 0, 0, target->frame(), 0x1c, 0xe, 0xfff);
  if (object->objectClass == 2 && pilot->callsign != nullptr)
    aFont::writeString(guiFonts.whiteFont, target->frame(), 5, 3, reinterpret_cast<uint8_t*>(pilot->callsign), -1);
}

// MCX.EXE 2.99.7.2601 @ 0x006c9a90 ?DrawWeapon@FriendlyMechIcon@@IAEXXZ (FriendlyMechIcon::DrawWeapon)
void FriendlyMechIcon::DrawWeapon() {
  int32_t x = 2;
  if (object == nullptr || object->objectClass != 2) {
    FillBox(2, 0xb, 0x2e, 0xc, 0x10);
    x = 0xd;
  } else {
    FillBox(2, 0xb, 0x1b, 0xc, 0x10);
  }
  if (object == nullptr) return;
  const float effect = static_cast<Mover*>(object)->getTotalEffectiveness();  // +0x274
  int32_t bar = int16_t(crt_ftol(std::floor(double(effect) * 25.0)));
  if (bar == 0 && double(effect) > 0.001) bar = 3;
  uint32_t color = 0xe;
  if (double(effect) < 0.5) color = double(effect) <= 0.2 ? 0xef : 0xf2;
  if (bar == 0) return;
  PANE* pane = portValue->frame();
  VFX_line_draw(pane, x, 0xb, x, 0xc, 0, color);
  const int32_t end = bar + x;
  VFX_line_draw(pane, x, 0xb, end, 0xb, 0, color);
  VFX_line_draw(pane, x + 1, 0xc, end, 0xc, 0, color - 1);
  VFX_line_draw(pane, end, 0xb, end, 0xc, 0, color - 1);
}

// MCX.EXE 2.99.7.2601 @ 0x006c9bf0 ?SetID@FriendlyMechIcon@@QAEXJ@Z (FriendlyMechIcon::SetID)
void FriendlyMechIcon::SetID(int32_t newId) {
  auto* unit = static_cast<GameObject*>(objectList->findObjectFromPart(newId));
  if (unit == nullptr || !isMoverClass(unit)) return;
  char name[20];
  if (unit->objectClass == 2) {
    shapeX = 2;
    shapeY = 0xe;
    std::snprintf(name, sizeof(name), "mi%02i", unit->getObjectType()->iconNumber);  // +0x10, +0x28
  } else {
    shapeX = 0xe;
    shapeY = 0xe;
    std::snprintf(name, sizeof(name), "vi%i", unit->getObjectType()->iconNumber);
  }
  port()->init("guiub00.tga");  // +0xe8
  FullPathFileName path;
  path.init(artPath, name, ".shp");
  File file;
  if (file.open(path, READ, 0x32) != 0) Fatal(0, "Unable to open damage display shape file", nullptr);
  freeShapes(shapes);
  const uint32_t size = file.getLength();
  shapes = static_cast<uint8_t*>(guiHeap->malloc(size));
  if (shapes == nullptr) {
    file.close();
    Fatal(0, "Not enough memory for damage display shape file", nullptr);
  }
  file.read(shapes, int32_t(file.getLength()));
  file.close();
  sprites::registerTable(shapes, size);  // FIX (A): docs/fixes.md (FriendlyMechIcon::SetID)
  auto* mover = static_cast<Mover*>(unit);
  numParts = mover->numBodyLocations;  // +0xfc
  object = unit;
  partId = newId;
  if (unit->getPilot() != nullptr && unit->getPilot()->picture != nullptr) picture->init(unit->getPilot()->picture);
  field528 = unit == mover->getPoint() ? 1 : 0;
  draw();  // +0x40
}

// ---- aSalvageIcon

// MCX.EXE 2.99.7.2601 @ 0x006c9e10 ?display@aSalvageIcon@@UAEXXZ (aSalvageIcon::display): never called; preserved.
void aSalvageIcon::display() {
  for (Node* node = list; node != nullptr; node = node->next) {
    GameObject* thing = node->object;
    if (thing->onScreen() == 0) continue;  // +0x4c
    const vector_2d at = thing->getScreenPos(0);  // +0xa4
    if (portValue == nullptr) continue;
    portValue->copyTo(frameValue, crt_ftol(double(at.x) + salvageOffsetX), crt_ftol(double(at.y) + salvageOffsetY), 0);
  }
}

// ---- aMechBar

// MCX.EXE 2.99.7.2601 @ 0x006c9eb0 ??0aMechBar@@QAE@XZ (aMechBar::aMechBar)
aMechBar::aMechBar() {
  maxButtons = 0xc;
  numButtons = 0;
  for (int16_t i = 0; i < maxButtons; i++) buttons[i] = nullptr;
  lances[0] = lances[1] = lances[2] = lances[3] = nullptr;
  field1c = 1;
  SetButtonSize(4, 4);
  highlightId = -1;
  field10 = -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006c9fe0 ?init@aMechBar@@UAEJJJJJPAD@Z (aMechBar::init)
int32_t aMechBar::init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name) {
  aObject::init(x, y, w, h, name);
  WINDOW* bitmap = port()->bitmap();  // vtable +0xe8
  guiHeap->free(bitmap->buffer);
  port()->bitmap()->buffer = nullptr;
  ShowGUIWindow(0);
  dancing = 0;
  SetButtonSize(0x34, 0x2e);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006ca070 ?destroy@aMechBar@@UAEXXZ (aMechBar::destroy)
void aMechBar::destroy() {
  cleanUp();
  aObject::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006ca090 ?display@aMechBar@@UAEXXZ (aMechBar::display)
void aMechBar::display() {
  if (showing == 0) return;
  for (int32_t i = 0; i < numChildren; i++) childList[i]->display();  // +0xc8
  if (dancing == 0) {
    for (int32_t i = 0; i < 4; i++) {
      LanceIcon* lance = lances[i];
      if (lance != nullptr && lance->IsShowing() != 0) {  // +0x104
        const int32_t x = lance->right() - 1;  // +0x120
        VFX_line_draw(frame(), x, 0xf, x, height() - 1, 0, 0x10);
      }
    }
    for (int32_t i = 0; i < 0xc; i++) {
      FriendlyMechIcon* icon = GetButtonFromIndex(int16_t(i));
      if (icon == nullptr) continue;
      icon->drawBox(0x35, -1, -1, -1, -1);  // +0xf8
      if (icon->IsShowing() != 0 && icon->lance == 5) {
        const int32_t x = icon->right();
        VFX_line_draw(frame(), x, 0xf, x, height() - 1, 0, 0x10);
        VFX_line_draw(frame(), 0, 0xf, x, 0xf, 0, 0x10);
      }
    }
  }
  for (int32_t i = 0; i < 0xc; i++) {
    FriendlyMechIcon* icon = GetButtonFromIndex(int16_t(i));
    if (icon == nullptr) continue;
    const int32_t r = icon->width() - 2, b = icon->height() - 2;
    if (pressedId == icon->partId) {
      icon->drawBox(0xef, 1, 1, r, b);
    } else if (iface()->IsSelected(icon->partId) != 0) {
      icon->drawBox(0x1f, 1, 1, r, b);
    } else if (highlightId == icon->partId) {
      icon->drawBox(0xb, 1, 1, r, b);
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006ca290 ?handleEvent@aMechBar@@UAEXPAVaEvent@@@Z (aMechBar::handleEvent)
void aMechBar::handleEvent(aEvent* event) {
  if (event->type == 0x12) moveTo(1, application->height() - height() - 1, 0);
  event->object = mainHolder->GetActivePane();  // +0x154
  if (eventHooks.interfaceEvent) eventHooks.interfaceEvent(event);  // 0x6cc4c0
}

// MCX.EXE 2.99.7.2601 @ 0x006ca2f0 ?resize@aMechBar@@UAEXJJ@Z (aMechBar::resize)
void aMechBar::resize(int32_t w, int32_t h) {
  if (w > 0 && h > 0 && (w != widthValue || h != heightValue)) {
    widthValue = w;
    heightValue = h;
    frameValue->x1 = frameValue->x0 - 1 + w;
    frameValue->y1 = frameValue->y0 - 1 + h;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006ca330 ?cleanUp@aMechBar@@QAEXXZ (aMechBar::cleanUp)
void aMechBar::cleanUp() {
  for (int32_t i = numButtons - 1; int16_t(i) > -1; i--) RemoveButton(int16_t(i));
  for (LanceIcon*& lance : lances) {
    if (lance != nullptr) {
      lance->destroy();
      delete lance;
    }
    lance = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006ca390 ?AddButton@aMechBar@@QAEJPAVFriendlyMechIcon@@@Z (aMechBar::AddButton)
int32_t aMechBar::AddButton(FriendlyMechIcon* icon) {
  if (maxButtons <= numButtons) return -0x1111ffff;
  icon->moveTo((buttonWidth + 1) * numButtons + 2, 0xf, 0);
  buttons[numButtons] = icon;
  addChild(icon);
  numButtons++;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006ca420 ?RemoveButton@aMechBar@@QAEJF@Z (aMechBar::RemoveButton)
int32_t aMechBar::RemoveButton(int16_t index) {
  int32_t i = index;
  if (i >= numButtons) return -0x1111fffd;
  FriendlyMechIcon* icon = buttons[i];
  icon->destroy();
  delete icon;
  numButtons--;
  while (i < numButtons) {
    buttons[i] = buttons[i + 1];
    index++;
    i = index;
  }
  buttons[numButtons] = nullptr;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006ca4e0 ?RemoveButton@aMechBar@@QAEJK@Z (aMechBar::RemoveButton)
int32_t aMechBar::RemoveButton(uint32_t partId) {
  for (int16_t i = 0; i < maxButtons; i++) {
    FriendlyMechIcon* icon = GetButtonFromIndex(i);
    if (icon != nullptr && uint32_t(icon->partId) == partId) return RemoveButton(i);
  }
  return -0x1111fffd;
}

// MCX.EXE 2.99.7.2601 @ 0x006ca550 ?GetButtonFromIndex@aMechBar@@QAEPAVFriendlyMechIcon@@F@Z (aMechBar::GetButtonFromIndex)
FriendlyMechIcon* aMechBar::GetButtonFromIndex(int16_t index) {
  if (index > -1 && index < maxButtons) return buttons[index];
  return nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006ca590 ?GetButtonFromID@aMechBar@@QAEPAVFriendlyMechIcon@@J@Z (aMechBar::GetButtonFromID)
FriendlyMechIcon* aMechBar::GetButtonFromID(int32_t partId) {
  int16_t i = 0;
  for (; i < numButtons; i++) {
    FriendlyMechIcon* icon = GetButtonFromIndex(i);
    if (icon != nullptr && GetButtonFromIndex(i)->partId == partId) break;
  }
  if (numButtons <= i) return nullptr;
  return buttons[i];
}

// MCX.EXE 2.99.7.2601 @ 0x006caba0 ?PlaceButtons@aMechBar@@QAEXH@Z (aMechBar::PlaceButtons)
void aMechBar::PlaceButtons(int32_t dance) {
  struct Slot {
    int16_t index;
    int32_t key;
  } slots[12];
  for (int32_t i = 0; i < 12; i++) {
    FriendlyMechIcon* icon = GetButtonFromIndex(int16_t(i));
    if (icon == nullptr) {
      slots[i].index = -1;
      slots[i].key = -999999;
    } else {
      slots[i].index = int16_t(i);
      const int32_t key = icon->x() + icon->lance * 10000;
      slots[i].key = key;
      if (icon->field528 != 0) slots[i].key = key - 1000;
      if (icon->active == 0) slots[i].key += 100000;
    }
  }
  crt_qsort(slots, 12, sizeof(Slot), CompareButtons);  // VC6's qsort: its order of equal keys
  for (LanceIcon* lance : lances)
    if (lance != nullptr) lance->ShowTest();
  int32_t place = 0, lastLance = -1;
  for (const Slot& slot : slots) {
    FriendlyMechIcon* icon = GetButtonFromIndex(slot.index);
    if (icon == nullptr) continue;
    const int32_t lance = icon->lance;
    int32_t x = place;
    if (lance != lastLance || lance == 5) {
      if (place != 0) x = place + 1;
      lastLance = lance;
      // +0x4e4 + 4 * lance: below 0, buttons[12 + lance]; below -12, FIX (A): docs/fixes.md (aMechBar::PlaceButtons).
      aObject* const at = lance >= 0 ? static_cast<aObject*>(lance < 4 ? lances[lance] : nullptr)
                                     : lance >= -12 ? buttons[12 + lance] : nullptr;
      if (at != nullptr) at->moveTo(x, 2, 0);  // +0x1c
      x++;
    }
    icon->placeX = x;
    if (icon->active == 0) icon->placeX = x + 1000;
    icon->step = (x - icon->x()) / int32_t(iface()->shuffleFrames);
    place = x - 1 + buttonWidth;
  }
  if (dance == 0) {
    for (int32_t i = 0; i < 12; i++) {
      FriendlyMechIcon* icon = GetButtonFromIndex(int16_t(i));
      if (icon != nullptr) icon->moveTo(icon->placeX, icon->y(), 0);
    }
    for (LanceIcon* lance : lances) {
      const int32_t count = lance->getNumActiveMovers();
      lance->resize(count * (buttonWidth - 1) + 3, lance->height());  // +0x20
    }
  } else if (moveCallback == nullptr) {
    danceStep = 0;
    danceFrames = 0;
    dancing = 1;
    moveCallback = new aCallback;
    moveCallback->setExec(DancingButtons);
    application->addCallback(moveCallback);
    soundSystem->playDigitalSample(0x42, 1, nullptr, 0, 0);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006cae40 ?InitLances@aMechBar@@QAEJXZ (aMechBar::InitLances)
int32_t aMechBar::InitLances() {
  for (int32_t i = 0; i < 4; i++) {
    lances[i] = new LanceIcon;
    lances[i]->init(int16_t(i));
    addChild(lances[i]);
  }
  PlaceButtons(0);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006caf10 ?DestroyLances@aMechBar@@QAEXXZ (aMechBar::DestroyLances)
void aMechBar::DestroyLances() {
  for (LanceIcon*& lance : lances) {
    if (lance == nullptr) continue;
    lance->destroy();
    delete lance;
    lance = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006caf50 ?GetLanceIconFromID@aMechBar@@QAEPAVLanceIcon@@J@Z (aMechBar::GetLanceIconFromID)
LanceIcon* aMechBar::GetLanceIconFromID(int32_t id) {
  for (LanceIcon* lance : lances)
    if (lance != nullptr && lance->id == id) return lance;
  return nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006cab60 ?CompareButtons@@YAHPBX0@Z (CompareButtons)
int CompareButtons(const void* a, const void* b) {
  const double ka = double(static_cast<const int32_t*>(a)[1]), kb = double(static_cast<const int32_t*>(b)[1]);
  if (ka == kb) return 0;
  if (kb < ka) return 1;
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006ca610 ?DancingButtons@@YAXXZ (DancingButtons)
void DancingButtons() {
  aMechBar* bar = iface()->mechBar;
  const int32_t third = lanceAt(bar, 0)->height() / 3 + 1;
  if (danceFrames == 3) danceStep++;
  if (int32_t(danceFrames) == iface()->shuffleFrames + 3) {
    for (int32_t i = 0; i < 12; i++) {
      FriendlyMechIcon* icon = bar->GetButtonFromIndex(int16_t(i));
      if (icon != nullptr) icon->moveTo(icon->placeX, icon->y(), 0);
    }
    danceStep++;
  }
  switch (danceStep) {
    case 0:
      for (int32_t i = 0; i < 4; i++) {
        LanceIcon* lance = lanceAt(iface()->mechBar, i);
        lance->moveTo(lance->x(), lance->y() + third, 0);
        lanceAt(iface()->mechBar, i)->setDepth(-10);  // +0x78
      }
      for (int32_t i = 0; i < 12; i++) {
        FriendlyMechIcon* icon = iface()->mechBar->GetButtonFromIndex(int16_t(i));
        if (icon != nullptr && icon->placeX < icon->x()) {
          icon->moveTo(icon->x(), icon->y() - third, 0);
          icon->setDepth(10);
        }
      }
      break;
    case 1:
      for (int32_t i = 0; i < 12; i++) {
        FriendlyMechIcon* icon = iface()->mechBar->GetButtonFromIndex(int16_t(i));
        if (icon != nullptr) icon->moveTo(icon->x() + icon->step, icon->y(), 0);
      }
      for (int32_t i = 0; i < 4; i++) lanceAt(iface()->mechBar, i)->ShowGUIWindow(0);
      break;
    case 2:
      for (int32_t i = 0; i < 4; i++) {
        LanceIcon* lance = lanceAt(iface()->mechBar, i);
        if (lance->group != nullptr) lance->moverCount = lance->getNumActiveMovers();
        lance->moveTo(lance->x(), lance->y() - third, 0);
        lance->ShowTest();
      }
      for (int32_t i = 0; i < 12; i++) {
        FriendlyMechIcon* icon = iface()->mechBar->GetButtonFromIndex(int16_t(i));
        if (icon != nullptr && icon->y() != 0xf) icon->moveTo(icon->x(), icon->y() + third, 0);
      }
      if (iface()->shuffleFrames + 6 <= int32_t(danceFrames)) {
        for (int32_t i = 0; i < 12; i++) {
          FriendlyMechIcon* icon = iface()->mechBar->GetButtonFromIndex(int16_t(i));
          if (icon != nullptr) icon->setDepth(0);
        }
        for (int32_t i = 0; i < 4; i++) {
          LanceIcon* lance = lanceAt(iface()->mechBar, i);
          lance->setDepth(0);
          lance->moveTo(lance->x(), 2, 0);
          const int32_t count = lance->getNumActiveMovers();
          const int32_t w = iface()->mechBar->buttonWidth;
          lance->resize(count * (w - 1) + 3, lance->height());
        }
        iface()->mechBar->dancing = 0;
        application->removeCallback(moveCallback);
        iface()->mechBar->draw();  // +0x40
        freeCallback(moveCallback);
        moveCallback = nullptr;
        soundSystem->playDigitalSample(0x43, 1, nullptr, 0, 0);
      }
      break;
    default:
      break;
  }
  danceFrames++;
}

// ---- LanceIcon

// MCX.EXE 2.99.7.2601 @ 0x006caf90 ?init@LanceIcon@@QAEJF@Z (LanceIcon::init)
int32_t LanceIcon::init(int16_t lance) {
  int32_t result = aObject::init(0, 2, 0x25, 0xd, nullptr);
  if (result != 0) return result;
  aPort** ports[5] = {&gold, &firstCap, &shortLine, &longLine, &secondCap};
  for (aPort** p : ports) {
    *p = new aPort;
    Assert(*p != nullptr, 0, "Not enough memory for Lance icon ports");
  }
  char name[16];
  std::snprintf(name, sizeof(name), "guiubf%i.tga", lance + 1);
  result = gold->init(name);
  Assert(result == 0, 0, "Can't load lance icon's gold star");
  result = firstCap->init("guiub01.tga");
  Assert(result == 0, 0, "Can't load lance icon's first curve");
  result = shortLine->init("guiub02.tga");
  Assert(result == 0, 0, "Can't load lance icon's short line");
  result = longLine->init("guiub03.tga");
  Assert(result == 0, 0, "Can't load lance icon's long line");
  result = secondCap->init("guiub04.tga");
  Assert(result == 0, 0, "Can't load lance icon's second curve");
  group = HomeCommander->getGroup(lance);  // vtable +0x18
  if (group != nullptr) id = group->getId();  // +0x8; FIX (A): docs/fixes.md (LanceIcon)
  return result;
}

// MCX.EXE 2.99.7.2601 @ 0x006cb1d0 ?destroy@LanceIcon@@UAEXXZ (LanceIcon::destroy)
void LanceIcon::destroy() {
  deletePort(gold);
  deletePort(firstCap);
  deletePort(shortLine);
  deletePort(longLine);
  deletePort(secondCap);
}

// MCX.EXE 2.99.7.2601 @ 0x006cb2c0 ?display@LanceIcon@@UAEXXZ (LanceIcon::display)
void LanceIcon::display() {
  if (showing == 0) return;
  PANE* pane = frameValue;
  gold->copyTo(pane, 0, 0, 1);
  const int32_t goldWidth = gold->width();
  firstCap->copyTo(pane, goldWidth, 0, 1);
  const int32_t lineStart = goldWidth + firstCap->width();
  shortLine->copyTo(pane, lineStart, 4, 1);
  int32_t x = lineStart + shortLine->width();
  int32_t end = x;
  for (int32_t i = 1; i < getNumActiveMovers(); i++) {
    longLine->copyTo(frameValue, x, 4, 1);
    x += longLine->width();
    end += longLine->width();
  }
  pane = frameValue;
  secondCap->copyTo(pane, x, 4, 1);
  PANE wipe = *pane;
  wipe.x0 = pane->x0 + lineStart;
  wipe.y1 = pane->y0 + 10;
  wipe.x1 = pane->x0 - 1 + end;
  wipe.y0 = pane->y0 + 8;
  // FIX (A): docs/fixes.md (LanceIcon): an id past the eight colors.
  VFX_pane_wipe(&wipe, id >= 0 && id < 8 ? lanceColorArray[id] : 0);
}

// MCX.EXE 2.99.7.2601 @ 0x006cb400 ?handleEvent@LanceIcon@@UAEXPAVaEvent@@@Z (LanceIcon::handleEvent)
void LanceIcon::handleEvent(aEvent* event) {
  TacticalOrder order;
  order.init();
  if (event->type == 1) {
    application->grab(this);
    order.destroy();
    return;
  }
  if (event->type != 4 || application->grabbedObject() != this) {
    order.destroy();
    return;
  }
  application->release();
  const int32_t picked = iface()->order;
  if (picked == 1 || picked == 0x15 || picked == 0x16) {
    order.init(0, picked == 1 ? 0xf : picked == 0x15 ? 0xc : 0xd, 1);
    group->handleTacticalOrder(order, 1, nullptr, 0);  // vtable +0x34
    iface()->UpdateInterface();
    order.destroy();
    return;
  }
  Parser* parser = iface()->parser;
  if (event->shift == 0) {
    iface()->DeselectEnemy();
    iface()->ClearMechSelection();
    parser->ClearSubjects();
    soundSystem->playDigitalSample(0x30, 1, nullptr, 0, 0);
    iface()->SelectLance(group);
    parser->AddSubject(group, 0);
  } else if (iface()->IsSelected(group) != 0) {
    iface()->DeselectLance(group);
    parser->RemoveSubject(group);
  } else {
    iface()->DeselectEnemy();
    soundSystem->playDigitalSample(0x30, 1, nullptr, 0, 0);
    iface()->SelectLance(group);
    parser->AddSubject(group, 1);
  }
  iface()->UpdateInterface();
  order.destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006cb640 ?enter@LanceIcon@@UAEXXZ (LanceIcon::enter)
void LanceIcon::enter() {
  for (uint32_t i = 0; int32_t(i) < getNumActiveMovers(); i++) {
    aFloatHelp* tag = uint8_t(i) < 0xc ? iface()->tags[uint8_t(i)] : nullptr;
    GameObject* mover = group->movers[i];  // +0xc
    if (mover == nullptr || mover->onScreen() == 0) continue;  // +0x4c
    FriendlyMechIcon* icon = iface()->mechBar->GetButtonFromID(mover->partId);
    if (icon == nullptr || icon->active == 0 || mover->getPilot() == nullptr) continue;  // +0x110
    char text[100];
    std::snprintf(text, sizeof(text), "%s\n%s", mover->getPilot()->callsign,
                  static_cast<Mover*>(mover)->getIfaceName());  // +0x368
    tag->object = mover;
    tag->setBackColor(0);  // +0xb0
    tag->color = 0xb;
    tag->SetHelpText(text);
    tag->ShowGUIWindow(1);
  }
  aObject::enter();
}

// MCX.EXE 2.99.7.2601 @ 0x006cb770 ?leave@LanceIcon@@UAEXXZ (LanceIcon::leave)
void LanceIcon::leave() {
  if (InterfaceObject* in = iface()) in->HideTags();  // FIX (A): docs/fixes.md (theInterface)
  aObject::leave();
}

// MCX.EXE 2.99.7.2601 @ 0x006cb790 ?ShowTest@LanceIcon@@QAEXXZ (LanceIcon::ShowTest)
void LanceIcon::ShowTest() {
  if (group != nullptr && getNumActiveMovers() > 0) {
    ShowGUIWindow(1);
    return;
  }
  ShowGUIWindow(0);
}

// MCX.EXE 2.99.7.2601 @ 0x006cb7d0 ?getNumActiveMovers@LanceIcon@@QAEJXZ (LanceIcon::getNumActiveMovers)
int32_t LanceIcon::getNumActiveMovers() {
  int32_t count = 0;
  for (int32_t i = 0; i < 0xc; i++) {
    FriendlyMechIcon* icon = iface()->mechBar->GetButtonFromIndex(int16_t(i));
    if (icon != nullptr && icon->lance == id && icon->active != 0) count++;
  }
  return count;
}

// ---- InterfaceObject

// MCX.EXE 2.99.7.2601 @ 0x006cb8e0 ??2InterfaceObject@@SAPAXI@Z (InterfaceObject::operator new)
void* InterfaceObject::operator new(size_t size) noexcept { return heapObjectNew(guiHeap, size, 0x28c); }
// MCX.EXE 2.99.7.2601 @ 0x006cb900 ??3InterfaceObject@@SAXPAX@Z (InterfaceObject::operator delete)
void InterfaceObject::operator delete(void* p) { heapObjectDelete(guiHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x006cb820 ??0InterfaceObject@@QAE@XZ (InterfaceObject::InterfaceObject)
InterfaceObject::InterfaceObject() {
  order = -1;
  mouseClass = -1;
  field108 = 1;
  tacScrollSpeed = 1;
  dragDistance = 10;
  scrollSpeed = 4;
  scrollStart = 500;
}

// MCX.EXE 2.99.7.2601 @ 0x006cb920 ?init@InterfaceObject@@QAEJXZ (InterfaceObject::init)
int32_t InterfaceObject::init() {
  viewDirection = -1;
  mapDirection = -1;
  aMechBar* bar = new aMechBar;
  mechBar = bar;
  if (bar == nullptr) return 3;
  if (bar->maxButtons < 0xd) bar->maxButtons = 0xc;
  bar->init(0, 0, 1, 1, nullptr);  // vtable +0x4
  bar->resize(0x280, 0x3d);
  bar->ShowGUIWindow(0);
  events.screenWindow->addChild(bar);
  bar->moveTo(0, application->height() - bar->height() - 1, 0);
  bar->setDepth(0x4b);
  FitIniFile* fit = new FitIniFile;
  if (fit == nullptr) return 3;
  FullPathFileName path;
  path.init(interfacePath, "iface", ".fit");
  int32_t result = fit->open(path, READ, 0x32);  // vtable +0x4
  if (result != 0) return result;
  result = fit->seekBlock("Parameters");
  if (result != 0) return result;
  if (fit->readIdShort("Drag Distance", dragDistance) != 0) dragDistance = kDragWidth;
  fit->readIdShort("Scroll Speed", scrollSpeed);
  fit->readIdShort("Tac Scroll Speed", tacScrollSpeed);
  fit->readIdShort("Scroll Start", scrollStart);
  if (fit->readIdShort("Shuffle Frames", shuffleFrames) != 0) shuffleFrames = 0xf;
  fit->close();  // vtable +0xc
  delete fit;
  for (aFloatHelp*& tag : tags) {
    tag = new aFloatHelp;
    Assert(tag != nullptr, 0, "Not enough RAM for floating tags");
    const int32_t made = tag->init(0, 0, 10, 10, nullptr);
    Assert(made == 0, 0, "Error initializing floating tags");
    tag->setBackColor(0xf4);  // +0xb0
    events.screenWindow->addChild(tag);
    tag->setDepth(0x28);
    tag->ShowGUIWindow(0);
  }
  auto k = [this](int32_t index) -> uint32_t& { return keys[index - 0x118 / 4]; };
  setKey(k(0x11c / 4), 0x147);
  setKey(k(0x120 / 4), 0xe);
  setKey(k(0x124 / 4), 0x39);
  setKey(k(0x128 / 4), 0x43);
  setKey(k(0x12c / 4), 0x44);
  setKey(k(0x134 / 4), 0x57);
  setKey(k(0x130 / 4), 0x58);
  setKey(k(0x138 / 4), 0x39);
  setCtrl(k(0x138 / 4));
  setKey(k(0x1e4 / 4), 0x17);
  setKey(k(0x144 / 4), 0x18);
  setKey(k(0x158 / 4), 0x1e);
  setKey(k(0x148 / 4), 0x26);
  setKey(k(0x14c / 4), 0x32);
  setKey(k(0x150 / 4), 0x1f);
  setKey(k(0x154 / 4), 0x2e);
  setKey(k(0x15c / 4), 0x24);
  setKey(k(0x160 / 4), 0x24);
  setCtrl(k(0x160 / 4));
  setKey(k(0x194 / 4), 0x21);
  setKey(k(0x198 / 4), 0x21);
  setCtrl(k(0x198 / 4));
  setKey(k(0x164 / 4), 0x22);
  setKey(k(0x168 / 4), uint32_t(-1));
  setKey(k(0x16c / 4), 0x149);
  setKey(k(0x170 / 4), 0x151);
  setKey(k(0x174 / 4), 0x48);
  setKey(k(0x178 / 4), 0x47);
  setKey(k(0x17c / 4), 0x49);
  setKey(k(0x180 / 4), 0x4c);
  setKey(k(0x184 / 4), 0x4b);
  setKey(k(0x188 / 4), 0x4d);
  setKey(k(0x18c / 4), 0x4f);
  setKey(k(0x190 / 4), 0x51);
  setKey(k(0x240 / 4), 0x14);
  setKey(k(0x1d0 / 4), 2);
  setKey(k(0x1d4 / 4), 3);
  setKey(k(0x1dc / 4), 4);
  setKey(k(0x1d8 / 4), 5);
  setKey(k(0x1e0 / 4), 0x30);
  for (int32_t off = 0x1bc, key = 0x3b; off <= 0x1c8; off += 4, key++) {
    setKey(k(off / 4), uint32_t(key));
    setCtrl(k(off / 4));
  }
  for (int32_t off = 0x19c, key = 0x3b; off <= 0x1a8; off += 4, key++) setKey(k(off / 4), uint32_t(key));
  for (int32_t off = 0x1ac, key = 0x3b; off <= 0x1b8; off += 4, key++) {
    setKey(k(off / 4), uint32_t(key));
    setShift(k(off / 4));
  }
  setKey(k(0x1cc / 4), 0x3f);
  setKey(k(0x1ec / 4), 0x4e);
  setKey(k(0x1f0 / 4), 0x4a);
  setKey(k(0x1f4 / 4), 0xd);
  setKey(k(0x1f8 / 4), 0xc);
  const uint32_t ctrlKeys[4] = {0x4e, 0x4a, 0xd, 0xc};
  for (int32_t i = 0; i < 4; i++) {
    setKey(k((0x1fc + 4 * i) / 4), ctrlKeys[i]);
    setCtrl(k((0x1fc + 4 * i) / 4));
  }
  setKey(k(0x1e8 / 4), 0x38);
  setAlt(k(0x1e8 / 4));
  const uint32_t altKeys[3] = {0x32, 0x1f, 0x20};
  for (int32_t i = 0; i < 3; i++) {
    setKey(k((0x20c + 4 * i) / 4), altKeys[i]);
    setAlt(k((0x20c + 4 * i) / 4));
  }
  field0e = 0x38;
  setKey(k(0x218 / 4), 0x30);
  selectedEnemy = nullptr;
  numReserve = 0;
  setAlt(k(0x218 / 4));
  const uint32_t arrowKeys[4] = {0x148, 0x150, 0x14b, 0x14d};
  for (int32_t i = 0; i < 4; i++) setKey(k((0x21c + 4 * i) / 4), arrowKeys[i]);
  for (int32_t i = 0; i < 4; i++) {
    setKey(k((0x22c + 4 * i) / 4), arrowKeys[i]);
    setCtrl(k((0x22c + 4 * i) / 4));
  }
  setKey(k(0x23c / 4), 0xf);
  setKey(k(0x244 / 4), 0x12);
  setKey(k(0x248 / 4), 0x1c);
  for (FriendlyMechIcon*& icon : reserve) icon = nullptr;
  cursorBase = 0;
  jumpMode = 0;
  jumpCursor = -1;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006cc450 ?destroy@InterfaceObject@@QAEXXZ (InterfaceObject::destroy)
void InterfaceObject::destroy() {
  if (mechBar != nullptr) {
    mechBar->destroy();
    delete mechBar;
    mechBar = nullptr;
  }
  if (parser != nullptr) {
    delete parser;  // ::operator delete
    parser = nullptr;
  }
  for (aFloatHelp*& tag : tags) {
    if (tag == nullptr) continue;
    tag->destroy();
    delete tag;
    tag = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006d01c0 ?StartScenario@InterfaceObject@@QAEJXZ (InterfaceObject::StartScenario)
int32_t InterfaceObject::StartScenario() {
  parser = new Parser;  // operator new(0x50)
  if (parser == nullptr) return 3;
  parser->init();
  fielda4 = 0;
  mouseClass = -1;
  mouseObject = nullptr;
  order = 0;
  field18 = 0;
  UpdateInterface();
  if (mainHolder != nullptr) mainHolder->ShowGUIWindow(1);  // +0xfc
  if (scrollCallback == nullptr) {
    scrollCallback = new aCallback;
    scrollCallback->setExec(ScrollScreen);
    application->addCallback(scrollCallback);
  }
  TacticalMap* map = Terrain::terrainTacticalMap;
  salvageIcon = nullptr;
  selectedEnemy = nullptr;
  map->setDepth(0x50);  // +0x78
  aMechBar* bar = mechBar;
  if (bar->GetButtonFromIndex(0) != nullptr) Terrain::terrainTacticalMap->SetID(bar->GetButtonFromIndex(0)->partId);
  bar->ShowGUIWindow(1);
  bar->InitLances();
  dragTarget = nullptr;
  jumpMode = 0;
  setKey(keys[(0x210 - 0x118) / 4], events.MPlayer != nullptr ? 0x2e : 0x1f);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006d0320 ?EndScenario@InterfaceObject@@QAEXXZ (InterfaceObject::EndScenario)
void InterfaceObject::EndScenario() {
  ClearMechSelection();
  selectedBuilding = nullptr;
  if (parser != nullptr) {
    delete parser;  // ::operator delete
    parser = nullptr;
  }
  aMechBar* bar = mechBar;
  for (int32_t i = 0; i < 0xc; i++)
    if (bar != nullptr && i < 4 && bar->lances[i] != nullptr) bar->lances[i]->destroy();  // +0x8
  bar->cleanUp();
  bar->ShowGUIWindow(0);
  bar->DestroyLances();
  HideTags();
  if (salvageIcon != nullptr) {
    salvageIcon->destroy();
    delete salvageIcon;
    salvageIcon = nullptr;
  }
  if (mainHolder != nullptr) mainHolder->ShowGUIWindow(0);
  application->removeCallback(scrollCallback);
  if (scrollCallback != nullptr) {
    freeCallback(scrollCallback);
    scrollCallback = nullptr;
  }
  numReserve = 0;
  for (FriendlyMechIcon*& icon : reserve) {
    if (icon == nullptr) continue;
    icon->destroy();
    delete icon;
    icon = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006d0450 ?AddMech@InterfaceObject@@QAEJJJHH@Z (InterfaceObject::AddMech)
int32_t InterfaceObject::AddMech(int32_t partId, int32_t lance, int32_t active, int32_t onBar) {
  FriendlyMechIcon* icon = new FriendlyMechIcon;
  icon->init(0, 0, 0x34, 0x2e, nullptr);  // vtable +0x4, 0x6c9450
  icon->SetID(partId);
  icon->active = active;
  icon->ShowGUIWindow(active);
  if (onBar != 0) {
    aMechBar* bar = mechBar;
    icon->lance = lance;
    bar->AddButton(icon);
    bar->draw();  // +0x40
    icon->setEventRoutine(mechIconHandleEvent);  // +0xd0
    return 0;
  }
  icon->lance = 5;
  // FIX (A): docs/fixes.md (InterfaceObject::AddMech): past the 24 slots.
  if (numReserve >= 0 && numReserve < 24) reserve[numReserve] = icon;
  numReserve++;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006d05a0 ?ActivateMech@InterfaceObject@@QAEXJ@Z (InterfaceObject::ActivateMech)
void InterfaceObject::ActivateMech(int32_t partId) {
  aMechBar* bar = mechBar;
  FriendlyMechIcon* icon = bar->GetButtonFromID(partId);
  if (icon == nullptr) return;
  icon->active = 1;
  icon->ShowGUIWindow(1);
  icon->SetID(icon->partId);
  bar->PlaceButtons(1);
}

// MCX.EXE 2.99.7.2601 @ 0x006d05f0 ?RemoveMech@InterfaceObject@@QAEXJ@Z (InterfaceObject::RemoveMech)
void InterfaceObject::RemoveMech(int32_t partId) {
  if (IsOurs(int16_t(partId)) != 0) {
    aMechBar* bar = mechBar;
    FriendlyMechIcon* icon = bar->GetButtonFromID(partId);
    if (icon != nullptr) {
      if (icon->field528 == 0) {
        int16_t n = numSelected, i = 0;
        while (i < n && selected[i] != partId) i++;
        if (i < n) {
          int32_t j = i;
          while (j < numSelected - 1) {
            selected[j] = selected[j + 1];
            i++;
            j = i;
          }
          if (numSelected < 12) selected[numSelected] = 0;  // +0xb8 + 4 * count
          else selectedLances[numSelected - 12] = nullptr;
          numSelected--;
        }
        if (objectList != nullptr) {
          BaseObject* object = objectList->findObjectFromPart(partId);
          ObjectEvent event;
          event.type = -1;
          event.attackerId = 0;
          event.targetId = 0;
          event.init(0x1d, nullptr);
          if (object != nullptr) object->handleEvent(&event);  // +0x24
        }
      } else {
        LanceIcon* lance = bar != nullptr ? bar->GetLanceIconFromID(icon->lance) : nullptr;
        Assert(lance != nullptr, uint32_t(partId), " InterfaceObject.RemoveMech: NULL lanceIcon ");
        if (lance != nullptr) {  // FIX (A): docs/fixes.md (InterfaceObject::RemoveMech)
          lance->field4cc = 0;
          MoverGroup* group = lance->group;
          bool anyUp = false;
          for (int16_t m = 0; m < group->numMovers; m++) {
            if (group->movers[m]->isDisabled() == 0) {  // +0xb8
              anyUp = true;
              break;
            }
          }
          if (!anyUp) {
            DeselectLance(group);
            if (parser != nullptr) parser->RemoveSubject(group);  // FIX (A): docs/fixes.md (InterfaceObject: no parser)
          }
        }
      }
    }
    if (parser != nullptr) parser->RemoveSubject(partId);
  }
  if (selectedEnemy != nullptr && selectedEnemy->partId == partId) selectedEnemy = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006d0780 ?UpdateInterface@InterfaceObject@@QAEXXZ (InterfaceObject::UpdateInterface)
void InterfaceObject::UpdateInterface() { mechBar->draw(); }

// MCX.EXE 2.99.7.2601 @ 0x006d34d0 ?GetMechIconFromID@InterfaceObject@@QAEPAVFriendlyMechIcon@@J@Z (InterfaceObject::GetMechIconFromID)
FriendlyMechIcon* InterfaceObject::GetMechIconFromID(int32_t partId) {
  FriendlyMechIcon* icon = mechBar->GetButtonFromID(partId);
  if (icon != nullptr) return icon;
  for (int32_t i = 0; i < numReserve; i++) {
    FriendlyMechIcon* r = i < 24 ? reserve[i] : nullptr;  // FIX (A): docs/fixes.md (InterfaceObject::AddMech)
    if (r != nullptr && r->partId == partId) return r;
  }
  return nullptr;
}

namespace {
void watch(uint32_t address, int32_t a = 0, int32_t b = 0, int32_t c = 0, int32_t d = 0) {
  if (interfaceHooks.called) interfaceHooks.called(address, a, b, c, d);
}
}  // namespace

void interfaceStartScenario() {
  watch(0x6d01c0);
  if (events.theInterface) events.theInterface->StartScenario();
}
void interfaceEndScenario() {
  watch(0x6d0320);
  if (events.theInterface) events.theInterface->EndScenario();
}
void interfaceAddMech(int32_t partId, int32_t lance, int32_t active, int32_t onBar) {
  watch(0x6d0450, partId, lance, active, onBar);
  if (events.theInterface) events.theInterface->AddMech(partId, lance, active, onBar);
}
void interfaceActivateMech(int32_t partId) {
  watch(0x6d05a0, partId);
  if (events.theInterface) events.theInterface->ActivateMech(partId);
}
void interfaceRemoveMech(int32_t partId) {
  watch(0x6d05f0, partId);
  if (events.theInterface) events.theInterface->RemoveMech(partId);
}
FriendlyMechIcon* interfaceMechIcon(int32_t partId) {
  watch(0x6d34d0, partId);
  return events.theInterface ? events.theInterface->GetMechIconFromID(partId) : nullptr;
}
void interfaceSetPoint(int32_t partId, int32_t on) {
  watch(0x6d3180, partId, on);
  if (events.theInterface) events.theInterface->setPoint(partId, on);
}
void interfaceObjectAttacked(int32_t partId) {
  watch(0x6d0ea0, partId);
  if (events.theInterface) events.theInterface->ObjectAttacked(partId);
}
void interfaceHideTags() {
  watch(0x6d2ba0);
  if (events.theInterface) events.theInterface->HideTags();
}
void interfaceCallStrike(int32_t strikeType, vector_3d* position, GameObject* target, int32_t commanderStrike,
                         int32_t clanStrike, float time) {
  if (interfaceHooks.strikeCalled)
    interfaceHooks.strikeCalled(strikeType, position, target, commanderStrike, clanStrike, time);
  if (events.theInterface) events.theInterface->CallStrike(strikeType, position, target, commanderStrike, clanStrike, time);
}

// ---- InterfaceObject: selection

// MCX.EXE 2.99.7.2601 @ 0x006d0790 ?IsSelected@InterfaceObject@@QAEHJ@Z (InterfaceObject::IsSelected)
int32_t InterfaceObject::IsSelected(int32_t partId) {
  for (int16_t i = 0; i < numSelected; i++)
    if (selected[i] == partId) return 1;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006d07d0 ?IsSelected@InterfaceObject@@QAEHPAVMoverGroup@@@Z (InterfaceObject::IsSelected)
int32_t InterfaceObject::IsSelected(MoverGroup* group) {
  for (int16_t i = 0; i < numSelectedLances; i++)
    if (selectedLances[i] == group) return 1;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006d0810 ?SelectMech@InterfaceObject@@QAEXJ@Z (InterfaceObject::SelectMech)
void InterfaceObject::SelectMech(int32_t partId) {
  const int16_t count = numSelected;
  if (count >= 0xc) return;
  if (objectList != nullptr) {
    auto* object = static_cast<GameObject*>(objectList->findObjectFromPart(partId));
    // FIX (A): docs/fixes.md (InterfaceObject::SelectMech): no object, nothing told (the original calls through 0).
    if (object != nullptr && object->isDisabled() != 0) return;  // +0xb8
    ObjectEvent event;
    event.type = -1;
    event.attackerId = 0;
    event.targetId = 0;
    event.init(0x1c, nullptr);
    event.field54 = count;
    if (object != nullptr) object->handleEvent(&event);  // +0x24
  }
  selected[count] = partId;
  numSelected++;
}

// MCX.EXE 2.99.7.2601 @ 0x006d08a0 ?SelectVisibleMechs@InterfaceObject@@QAEXXZ (InterfaceObject::SelectVisibleMechs)
void InterfaceObject::SelectVisibleMechs() {
  ClearMechSelection();
  ObjectQueueNode* list = homeTeam->alignment == -1 ? clanMechList : innerSphereMechList;  // +0x8
  if (list == nullptr) return;
  for (BaseObject* o = list->head; o != nullptr; o = o->queueNext) {
    if (!isMoverClass(o) || static_cast<Mover*>(o)->localMoverId == -1) continue;  // +0x1d8
    auto* mover = static_cast<GameObject*>(o);
    if (mover->getWindowsVisible() != events.turn || mover->isDisabled() != 0) continue;  // +0x18c, +0xb8
    SelectMech(mover->partId);
    parser->AddSubject(mover->partId, 1);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006d09c0 ?DeselectMech@InterfaceObject@@QAEXJ@Z (InterfaceObject::DeselectMech)
void InterfaceObject::DeselectMech(int32_t partId) {
  const int16_t n = numSelected;
  int16_t i = 0;
  while (i < n && selected[i] != partId) i++;
  if (i < n) {
    for (int32_t j = i; j < numSelected - 1; j++) selected[j] = selected[j + 1];
    if (numSelected < 12) selected[numSelected] = 0;  // +0xb8 + 4 * count
    else selectedLances[numSelected - 12] = nullptr;
    numSelected--;
  }
  aMechBar* bar = mechBar;
  FriendlyMechIcon* icon = bar->GetButtonFromID(partId);
  if (icon != nullptr && bar != nullptr) {
    LanceIcon* lance = bar->GetLanceIconFromID(icon->lance);
    if (lance != nullptr) {
      MoverGroup* group = lance->group;
      if (IsSelected(group) != 0) {
        DeselectLance(group);
        parser->RemoveSubject(group);
        for (int16_t m = 0; m < group->numMovers; m++) {
          GameObject* mover = group->movers[m];
          if (mover == icon->object) continue;
          SelectMech(mover->partId);
          parser->AddSubject(mover->partId, 1);
        }
      }
    }
  }
  if (objectList != nullptr) {
    BaseObject* object = objectList->findObjectFromPart(partId);
    ObjectEvent event;
    event.type = -1;
    event.attackerId = 0;
    event.targetId = 0;
    event.init(0x1d, nullptr);
    if (object != nullptr) object->handleEvent(&event);  // +0x24
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006d0b10 ?SelectEnemy@InterfaceObject@@QAEXJ@Z (InterfaceObject::SelectEnemy)
void InterfaceObject::SelectEnemy(int32_t partId) {
  if (objectList == nullptr) return;
  BaseObject* object = objectList->findObjectFromPart(partId);
  ObjectEvent event;
  event.type = -1;
  event.attackerId = 0;
  event.targetId = 0;
  event.init(0x1c, nullptr);
  event.field54 = 0;
  if (object != nullptr) object->handleEvent(&event);  // +0x24
}

// MCX.EXE 2.99.7.2601 @ 0x006d0b70 ?DeselectEnemy@InterfaceObject@@QAEXXZ (InterfaceObject::DeselectEnemy)
void InterfaceObject::DeselectEnemy() {
  if (selectedEnemy == nullptr) return;
  ObjectEvent event;
  event.type = -1;
  event.attackerId = 0;
  event.targetId = 0;
  event.init(0x1d, nullptr);
  selectedEnemy->handleEvent(&event);  // +0x24
}

// MCX.EXE 2.99.7.2601 @ 0x006d0bb0 ?SelectLance@InterfaceObject@@QAEXPAVMoverGroup@@@Z (InterfaceObject::SelectLance)
void InterfaceObject::SelectLance(MoverGroup* group) {
  LanceIcon* lance = mechBar->GetLanceIconFromID(group->getId());  // +0x8
  // FIX (A): docs/fixes.md (InterfaceObject::SelectLance): no lance icon reads as a lance not whole.
  if (lance == nullptr || lance->field4cc == 0) {
    for (int32_t m = 0; m < group->numMovers; m++) {
      GameObject* mover = group->movers[m];
      if (mover == nullptr || IsSelected(mover->partId) != 0) continue;
      SelectMech(mover->partId);
      parser->AddSubject(mover->partId, 1);
    }
    return;
  }
  if (numSelectedLances >= 4 || IsSelected(group) != 0) return;
  const int32_t members = group->numMovers;
  selectedLances[numSelectedLances] = group;
  numSelectedLances++;
  for (int32_t m = 0; m < members; m++) {
    GameObject* mover = group->movers[m];
    if (mover != nullptr && IsSelected(mover->partId) == 0) SelectMech(mover->partId);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006d0cc0 ?DeselectLance@InterfaceObject@@QAEXPAVMoverGroup@@@Z (InterfaceObject::DeselectLance)
void InterfaceObject::DeselectLance(MoverGroup* group) {
  if (group == nullptr) return;
  if (IsSelected(group) != 0) {
    const int16_t count = numSelectedLances;
    int32_t i = 0;
    while (i < count && selectedLances[i] != group) i++;
    numSelectedLances = int16_t(count - 1);
    for (; i < numSelectedLances; i++) selectedLances[i] = selectedLances[i + 1];
    selectedLances[i] = nullptr;
  }
  const int32_t members = group->numMovers;
  for (int32_t m = 0; m < members; m++) {
    GameObject* mover = group->movers[m];
    DeselectMech(mover != nullptr ? mover->partId : -1);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006d0d70 ?ClearMechSelection@InterfaceObject@@QAEXXZ (InterfaceObject::ClearMechSelection)
void InterfaceObject::ClearMechSelection() {
  ObjectEvent event;
  event.type = -1;
  event.attackerId = 0;
  event.targetId = 0;
  for (int32_t i = 0; i < 0xc; i++) {
    if (scenarioCallback != nullptr) {
      FriendlyMechIcon* icon = mechBar->GetButtonFromIndex(int16_t(i));
      if (icon != nullptr && icon->object != nullptr) {
        event.init(0x1d, nullptr);
        icon->object->handleEvent(&event);  // +0x24
      }
    }
    selected[i] = 0;
  }
  numSelected = 0;
  numSelectedLances = 0;
  for (MoverGroup*& g : selectedLances) g = nullptr;
  if (parser != nullptr) parser->ClearSubjects();  // FIX (A): docs/fixes.md (InterfaceObject: no parser)
}

// MCX.EXE 2.99.7.2601 @ 0x006d0e30 ?IsOurs@InterfaceObject@@QAEHF@Z (InterfaceObject::IsOurs)
int32_t InterfaceObject::IsOurs(int16_t partId) {
  aMechBar* bar = mechBar;
  for (int16_t i = 0; i < bar->numButtons; i++) {
    FriendlyMechIcon* icon = bar->GetButtonFromIndex(i);
    if (icon != nullptr && bar->GetButtonFromIndex(i)->partId == int32_t(partId)) return 1;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006d2c00 ?JumperSelected@InterfaceObject@@QAEHXZ (InterfaceObject::JumperSelected)
int32_t InterfaceObject::JumperSelected() {
  const int32_t count = numSelected;
  int32_t result = 0;
  for (int32_t i = 0; i < count; i++) {
    BaseObject* object = objectList->findObjectFromPart(selected[i]);
    // FIX (A): docs/fixes.md (InterfaceObject::JumperSelected): no object is no jumper.
    if (object == nullptr || !isMoverClass(object) || static_cast<Mover*>(object)->canJump() == 0) return 0;  // +0x33c
    result = 1;
  }
  return result;
}

// MCX.EXE 2.99.7.2601 @ 0x006d2f70 ?AnySelected@InterfaceObject@@QAEHH@Z (InterfaceObject::AnySelected)
int32_t InterfaceObject::AnySelected(int32_t withWeapons) {
  const int16_t count = numSelected;
  if (count == 0 && numSelectedLances == 0) return 0;
  if (withWeapons == 0) return 1;
  for (int32_t i = 0; i < count; i++) {
    auto* object = static_cast<GameObject*>(objectList->findObjectFromPart(selected[i]));
    if (object == nullptr || object->isDisabled() != 0 || !isMoverClass(object)) continue;  // +0xb8
    if (static_cast<Mover*>(object)->numWeapons != 0) return 1;  // +0x119
  }
  int32_t any = 0;
  for (int32_t l = 0; l < numSelectedLances; l++) {
    MoverGroup* group = selectedLances[l];
    if (group == nullptr) continue;
    for (int32_t m = 0; m < group->numMovers; m++) {
      GameObject* mover = group->movers[m];
      if (mover != nullptr && static_cast<Mover*>(mover)->numWeapons != 0) {
        any = 1;
        break;
      }
    }
  }
  return any;
}

// MCX.EXE 2.99.7.2601 @ 0x006d3070 ?setUnit@InterfaceObject@@QAEXJJPAPAVGameObject@@J@Z (InterfaceObject::setUnit)
void InterfaceObject::setUnit(int32_t lance, int32_t count, GameObject** movers, int32_t point) {
  HomeCommander->setGroup(lance, count, movers, point);
  if (events.MPlayer != nullptr && parserHooks.sendPlayerMoverGroup) parserHooks.sendPlayerMoverGroup(lance, count, movers, point);
  for (int32_t i = 0; i < 0xc; i++) {
    aMechBar* bar = mechBar;
    if (bar->GetButtonFromIndex(int16_t(i)) != nullptr) bar->GetButtonFromIndex(int16_t(i))->lance = 5;
  }
  for (int32_t g = 0; g < 4; g++) {
    MoverGroup* group = HomeCommander->getGroup(g);  // +0x18
    for (int32_t m = 0; m < group->numMovers; m++) {
      GameObject* mover = group->movers[m];
      if (mover == nullptr) continue;
      // FIX (A): docs/fixes.md (InterfaceObject::setUnit): a mover with no button on the bar.
      if (FriendlyMechIcon* icon = mechBar->GetButtonFromID(mover->partId)) icon->lance = g;
    }
    if (GameObject* lead = group->getPoint()) {  // +0x24
      if (FriendlyMechIcon* icon = mechBar->GetButtonFromID(lead->partId)) icon->field528 = 1;
    }
    if (LanceIcon* icon = mechBar->GetLanceIconFromID(lance)) icon->field4cc = 1;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006d3180 ?setPoint@InterfaceObject@@QAEXJH@Z (InterfaceObject::setPoint)
void InterfaceObject::setPoint(int32_t partId, int32_t on) {
  aMechBar* bar = mechBar;
  if (bar->GetButtonFromID(partId) != nullptr) bar->GetButtonFromID(partId)->field528 = on;
}

// ---- iCallbk.cpp

namespace {
// mechIconHandleEvent 0x6c81b6..0x6c8387
void orderUnit(GameObject* unit, TacticalOrder& order, int32_t partId) {
  if (inNetworkGame() && !isNetworkServer()) {
    if (parserHooks.sendPlayerOrder) parserHooks.sendPlayerOrder(0, &order, 0, 1, &partId, 0, nullptr, 0);
  } else {
    static_cast<Mover*>(unit)->handleTacticalOrder(order, 1, 0);  // +0x1e8
  }
}

// mechIconHandleEvent 0x6c7fdd, 0x6c85a4
void followUnit(aObject* button, GameObject* unit) {
  aObject* pane = mainHolder != nullptr ? mainHolder->GetActivePane() : nullptr;  // +0x154
  Camera* camera = pane != nullptr ? pane->GetCamera() : nullptr;  // +0x100
  // FIX (A): docs/fixes.md (mechIconHandleEvent): with no pane the original calls the button's resize with the unit.
  (void)button;
  if (camera == nullptr) return;
  camera->changeTarget(unit, 0);  // +0x20
  iface()->tags[0]->ShowGUIWindow(-1);  // +0xfc
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006c7f90 ?mechIconHandleEvent@@YAXPAVaObject@@PAVaEvent@@@Z (mechIconHandleEvent)
void mechIconHandleEvent(aObject* object, aEvent* event) {
  auto* button = static_cast<FriendlyMechIcon*>(object);
  InterfaceObject* in = iface();
  GameObject* unit = button->object;  // +0x4b0
  TacticalOrder order;
  order.init();
  // FIX (A): docs/fixes.md (mechIconHandleEvent): a button with no unit (the original reads its id through 0).
  int32_t partId = unit != nullptr ? unit->partId : 0;
  if (event->type == 1) {
    application->grab(object);
    order.destroy();
    return;
  }
  if (event->type == 6) {
    followUnit(object, unit);
    order.destroy();
    return;
  }
  if (event->type != 4 || application->grabbedObject() != object || unit == nullptr) {
    order.destroy();
    return;
  }
  application->release();
  int32_t picked = in->order;
  if (((picked >= 0xb && picked <= 0x10) || (picked >= 0x17 && picked <= 0x1e)) && in->AnySelected(-1) != 0) {
    if (unit->objectClass != 2 && picked >= 0x17 && picked <= 0x1e) picked = 0xb;
    order.init(0, 0x10, 0);
    order.target = unit;
    order.fieldf8 = 1;
    order.attackKind = 0;
    order.attackRange = -4;
    order.field108 = -1;
    switch (picked) {
      case 0xb: order.attackRange = -1; break;
      case 0xc: order.attackRange = 2; break;
      case 0xd: order.attackRange = 1; break;
      case 0xe: order.attackRange = 0; break;
      case 0xf: order.field108 = 0; break;
      default: break;
    }
    in->parser->SendTacOrder(order, -1);  // GetCommandParser 0x6c87e0
    in->UpdateInterface();
    order.destroy();
    return;
  }
  switch (in->order) {
    case 0: {
      const int32_t id = button->partId;
      if (event->shift == 0) {
        in->DeselectEnemy();
        in->ClearMechSelection();
        in->parser->ClearSubjects();
        if (in->AnySelected(0) == 0) Terrain::terrainTacticalMap->SetID(id);
        in->SelectMech(id);
        in->parser->AddSubject(id, 0);
      } else if (in->IsSelected(id) != 0) {
        in->DeselectMech(id);
        in->parser->RemoveSubject(id);
        in->UpdateInterface();
        order.destroy();
        return;
      } else {
        in->SelectMech(id);
        in->DeselectEnemy();
        in->parser->AddSubject(id, -1);
      }
      soundSystem->playDigitalSample(0x10, 1, nullptr, 0, 0);
      break;
    }
    case 1:
    case 2:
    case 0x15:
    case 0x16:
      order.init(0, in->order == 1 ? 0xf : in->order == 2 ? 0x12 : in->order == 0x15 ? 0xc : 0xd, 0);
      orderUnit(unit, order, partId);
      in->UpdateInterface();
      order.destroy();
      return;
    case 9:
      order.init(0, 0x16, 0);
      order.target = unit;
      in->parser->SendTacOrder(order, 0);
      in->UpdateInterface();
      order.destroy();
      return;
    case 0x13:
      order.init(0, 10, 0);
      order.target = unit;
      order.fieldd8 = 0;
      order.fieldec = -1;
      in->parser->SendTacOrder(order, -1);
      in->UpdateInterface();
      order.destroy();
      return;
    case 0x29:
    case 0x2a:
    case 0x2b:
    case 0x2c: {
      soundSystem->playBettySample(5);
      const int32_t lance = in->order - 0x29;
      if (in->IsSelected(unit->partId) == 0) in->SelectMech(unit->partId);
      const int32_t count = in->numSelected;
      auto** movers = static_cast<GameObject**>(::operator new(size_t(count) * sizeof(GameObject*)));
      int32_t point = 0;  // FIX (A): docs/fixes.md (mechIconHandleEvent): the original leaves it unset
      for (int32_t i = 0; i < in->numSelected; i++) {
        movers[i] = nullptr;  // FIX (A): docs/fixes.md (mechIconHandleEvent)
        FriendlyMechIcon* icon = in->mechBar->GetButtonFromID(in->selected[i]);
        if (icon == nullptr) continue;
        movers[i] = icon->object;
        if (icon->field528 != 0) icon->field528 = 0;
        if (icon->object == unit) {
          icon->field528 = -1;
          point = i;
        }
      }
      in->setUnit(lance, in->numSelected, movers, point);
      ::operator delete(movers);
      in->mechBar->PlaceButtons(-1);
      in->order = 0;
      in->field18 = 0;
      application->fieldae0 = 0;
      object->enter();  // +0xa4
      in->SelectLance(HomeCommander->getGroup(lance));  // +0x18
      in->parser->AddSubject(HomeCommander->getGroup(lance), -1);
      in->UpdateInterface();
      order.destroy();
      return;
    }
    case 0x33:
      Terrain::terrainTacticalMap->HideMe(0);  // +0x108
      if (tacticalMapHooks.setDisplayType) tacticalMapHooks.setDisplayType(Terrain::terrainTacticalMap, 1);  // 0x6c83f9
      Terrain::terrainTacticalMap->SetID(button->partId);
      in->UpdateInterface();
      order.destroy();
      return;
    case 0x4a:
      followUnit(object, unit);
      break;
    default:
      break;
  }
  in->UpdateInterface();
  order.destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006c87f0 ?PaintSelBox@@YAXPAVaObject@@@Z (PaintSelBox): never called; preserved.
void PaintSelBox(aObject* object) {
  const int32_t w = object->width();   // +0xc
  const int32_t h = object->height();  // +0x10
  PANE* pane = object->port()->frame();  // +0xe8
  VFX_pane_wipe(pane, 0xff);
  VFX_line_draw(pane, 0, h - 1, w - 1, h - 1, 0, 0);
  VFX_line_draw(pane, 0, 0, w - 1, 0, 0, 0);
  VFX_line_draw(pane, 0, 0, 0, h - 1, 0, 0);
  VFX_line_draw(pane, w - 1, 0, w - 1, h - 1, 0, 0);
}

// MCX.EXE 2.99.7.2601 @ 0x006c8880 ?SelBoxEvent@@YAXPAVaObject@@PAVaEvent@@@Z (SelBoxEvent): never called; preserved.
void SelBoxEvent(aObject*, aEvent* event) {
  if (eventHooks.interfaceEvent) eventHooks.interfaceEvent(event);  // InterfaceObject::handleEvent 0x6cc4c0
}

// ---- InterfaceObject: the mouse, the cursor, the tags and the strikes (docs/iface.md, "The cursor")

namespace {
// 0x00796280; the ninth is the next constant's bytes ("%s\n%s" at 0x007962a0), which setCursorOffset's search reads.
const float slopeTest[9] = {0.0984914f, 0.303347f, 0.534511f, 0.820679f, 1.2185035f,
                            1.8708684f, 3.2965581f, 10.153171f, 1.2008604e-16f};

// sx's table at 0x0079622c: each strike type, then its artillery kind for the Inner Sphere's and the Clans' teams. A
// third team reads the next row's type (the last row's, slopeTest's first word).
const uint32_t strikeKinds[21] = {0xf9, 0, 4, 0xf8, 1, 5, 0xfa, 2, 6, 0x1fc, 0, 4, 0x1fb, 1, 5, 0x1fd, 2, 6, 0x204, 3, 7};

uint32_t strikeKindAt(int32_t index) {
  if (index >= 0 && index < 21) return strikeKinds[index];
  uint32_t bits = 0;
  // FIX (A): docs/fixes.md (InterfaceObject::CallStrike): past slopeTest's first word, none.
  if (index == 21) std::memcpy(&bits, &slopeTest[0], 4);
  return bits;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#pragma GCC diagnostic ignored "-Wformat-security"
// sprintf with a format from the string table (0x6d13a8, 0x6d18f9, 0x6d1ac8).
void formatLoaded(char* out, size_t room, const char* format, const char* arg = nullptr) {
  std::snprintf(out, room, format, arg);
}
#pragma GCC diagnostic pop

bool inSight(GameObject* object) { return homeTeam->lineOfSight(object->getPosition()) != 0; }  // 0x6982f0

// MPlayer +0xc4's first six rows of twelve (0x30 apart, each to its first empty place): the row holding object, its
// player's name (SessionManager::GetPlayerNumber's record +4) in out (0x6d1240..0x6d12d6).
void playerName(GameObject* object, char* out, size_t room) {
  auto* mp = static_cast<MultiPlayer*>(events.MPlayer);
  int32_t row = -1;
  for (int32_t r = 0; r < 6 && row == -1; r++) {
    for (int32_t i = 0; i < 12; i++) {
      GameObject* mover = mp->commanders[r][i];
      if (mover == nullptr) break;
      if (mover == object) {
        row = r;
        break;
      }
    }
  }
  out[0] = 0;
  if (row == -1 || multiPlayerHooks.getPlayerNumber == nullptr) return;
  if (multiPlayerHooks.getPlayerNumber(mp->sessionManager, row) != nullptr)
    std::snprintf(out, room, "%s", multiPlayerHooks.getPlayerNumber(mp->sessionManager, row) + 4);
}

void setCursor(int32_t type) { application->SetCurrentCursor(type); }  // 0x615690
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006d0eb0 ?UpdateMouseState@InterfaceObject@@QAEXPAVaEvent@@@Z (InterfaceObject::UpdateMouseState)
void InterfaceObject::UpdateMouseState(aEvent* event) {
  aFloatHelp* const tag = tags[0];  // +0x254
  aEvent own;
  ObjectEvent objectEvent;
  char text[0x100];
  // FIX (A): docs/fixes.md (InterfaceObject::UpdateMouseState): zeroed, for the class 0x18 object of another kind.
  char str[0x100] = {};
  int32_t tagged = 0;
  int32_t contact = 0;
  GameObject* mouse = nullptr;
  aObject* object = nullptr;
  vector_2d m{};
  vector_3d pos{};
  cursorBase = 0;
  if (events.screenWindow == nullptr || objectList == nullptr) return;
  if (event == nullptr) {
    int32_t x = 0, y = 0;
    winput::cursorPos(&x, &y);  // GetCursorPos, MapWindowPoints
    own.clear();
    own.x = x;
    own.y = y;
    own.object = events.screenWindow->findObject(x, y);  // +0x44
    if (own.object == mechBar) own.object = mainHolder->GetActivePane();  // +0x154
    if (own.object == nullptr) return;
    event = &own;
  }
  object = event->object;
  if (object == nullptr) return;  // FIX (A): docs/fixes.md (InterfaceObject::UpdateMouseState)
  if (object->field58 == 7) return;
  if (object->parent != mechBar) {  // +0x474
    HideTags();
    mechBar->highlightId = -1;  // 0x6d0fa9
  }
  if (object->GetCamera() == nullptr) {  // +0x100
    if (object->field58 == 8) {
      mouseClass = 0;
      mouseObject = static_cast<aMechIcon*>(object)->object;  // +0x4b0
    }
    goto cursor;
  }
  objectEvent.init(0, event);
  mouse = static_cast<GameObject*>(objectList->findObjectFromEvent(&objectEvent));
  mouseObject = mouse;
  if (mouse == nullptr) {
    mouseClass = 7;
    goto cursor;
  }
  contact = mouse->getContactType(homeTeam->id, tagged);  // +0x9c
  if (tagged == 0 && contact == 2) {
    mouseClass = 4;
    goto cursor;
  }
  if (!inSight(mouse)) {
    mouseClass = 7;
    goto cursor;
  }
  switch (mouse->objectClass) {
    case 2:
    case 3: {  // 0x6d11f6
      auto* mover = static_cast<Mover*>(mouse);
      tag->object = mouse;
      if (mover->localMoverId >= 0 && mouse->isCaptureable() == 0) {  // +0x1d8, +0x120
        if (mouse->getAwake() != 0) {  // +0x128
          if (events.MPlayer != nullptr) {
            playerName(mouse, str, sizeof(str));
            const char* callsign = mouse->getPilot()->callsign;
            std::snprintf(text, sizeof(text), "%s\n%s\n%s", callsign, mover->getIfaceName(), str);
          } else {
            const char* callsign = mouse->getPilot()->callsign;
            std::snprintf(text, sizeof(text), "%s\n%s", callsign, mover->getIfaceName());
          }
        } else {
          cLoadString(thisInstance, mouse->isCaptureable() != 0 ? 0x99 : 0x9a, str, 0xfe);
          formatLoaded(text, sizeof(text), str, mover->getIfaceName());
        }
        mouseClass = 0;
        tag->setBackColor(0);
        tag->color = 0xb;
        tag->SetHelpText(text);
        tag->ShowGUIWindow(1);
        mechBar->highlightId = mouse->partId;
        mechBar->draw();  // +0x40
        goto cursor;
      }
      if ((mouse->isCaptured() != 0 && homeTeam->alignment == mouse->getAlignment()) || mouse->getTeam() == alliedTeam) {
        std::snprintf(text, sizeof(text), "%s", mover->getIfaceName());
        mouseClass = 3;
        tag->setBackColor(0x1f);
        tag->color = 0xc;
        tag->SetHelpText(text);
        tag->ShowGUIWindow(1);
        goto cursor;
      }
      if (events.MPlayer != nullptr && mouse->getAlignment() == homeTeam->alignment) {
        playerName(mouse, str, sizeof(str));
        const char* callsign = mouse->getPilot()->callsign;
        std::snprintf(text, sizeof(text), "%s\n%s\n%s", callsign, mover->getIfaceName(), str);
        mouseClass = 3;
        tag->setBackColor(0);
        tag->color = 0xb;
        tag->SetHelpText(text);
        tag->ShowGUIWindow(1);
        goto cursor;
      }
      if (contact != 1) goto cursor;
      if (mouse->isDisabled() != 0)
        mouseClass = 2;
      else if (mouse->isDestroyed() == 0)
        mouseClass = 1;
      if (mouse->isCaptureable() != 0) {
        cLoadString(thisInstance, 0x99, str, 0xfe);
        formatLoaded(text, sizeof(text), str, mover->getIfaceName());
      } else if (mouse->getAwake() != 0) {
        if (events.MPlayer != nullptr) {
          playerName(mouse, str, sizeof(str));
          std::snprintf(text, sizeof(text), "%s\n%s", mover->getIfaceName(), str);
        } else {
          std::snprintf(text, sizeof(text), "%s", mover->getIfaceName());
        }
      } else {
        cLoadString(thisInstance, mouse->objectClass == 2 ? 0x9c : 0x9d, str, 0xfe);
        formatLoaded(text, sizeof(text), str, mover->getIfaceName());
      }
      tag->setBackColor(0);
      tag->color = 0xef;
      tag->SetHelpText(text);
      tag->ShowGUIWindow(1);
      goto cursor;
    }
    case 7:
    case 0x13:
    case 0x14:  // 0x6d17b0
      mouseClass = 7;
      mouseObject = nullptr;
      goto cursor;
    case 0x10:
    case 0x18:
    case 0x1b:
    case 0x1e:
    case 0x1f: {  // 0x6d17c9
      const int32_t cls = mouse->objectClass;
      if (cls == 0x10) std::snprintf(text, sizeof(text), "%s", static_cast<Building*>(mouse)->name);  // +0xec
      if (mouse->objectClass == 0x1b) std::snprintf(text, sizeof(text), "%s", static_cast<TreeBuilding*>(mouse)->name);
      if (mouse->objectClass == 0x1e) std::snprintf(text, sizeof(text), "%s", static_cast<Turret*>(mouse)->name);
      if (mouse->objectClass == 0x1f) std::snprintf(text, sizeof(text), "%s", static_cast<Gate*>(mouse)->name);
      if (mouse->objectClass == 0x18) {
        const int32_t kind = static_cast<MiscTerrainObject*>(mouse)->kind;  // +0x4c
        if (kind >= 5 && kind <= 9) cLoadString(thisInstance, uint32_t(0x9e + kind - 5), str, 0xfe);
        formatLoaded(text, sizeof(text), str);
      }
      if (selectedBuilding != nullptr) {
        selectedBuilding->setSelected(0);  // +0xfc
        selectedBuilding = nullptr;
      }
      auto* turret = static_cast<Turret*>(mouse);
      if (mouse->objectClass == 0x1e && turret->fieldE4 == 0 && turret->groundAppearance == 0) goto other;
      selectedBuilding = mouse;
      mouse->setSelected(1);
      tag->object = mouse;
      if (mouse->isCaptured() != 0 && homeTeam->alignment == mouse->getAlignment()) {
        tag->setBackColor(0x1f);
        tag->color = 0xc;
      } else if (homeTeam->alignment == mouse->getAlignment()) {
        tag->setBackColor(0);
        tag->color = 0xb;
      } else if (homeTeam->alignment != mouse->getAlignment() && inSight(mouse)) {
        tag->setBackColor(0);
        tag->color = 0xef;
      } else {
        goto other;
      }
      tag->SetHelpText(text);
      tag->ShowGUIWindow(1);
      goto other;
    }
    case 0x1c:  // 0x6d1a93
      mouseClass = 5;
      cLoadString(thisInstance, 0x96, str, 0xfe);
      formatLoaded(text, sizeof(text), str);
      tag->object = mouse;
      if (homeTeam->alignment == mouse->getAlignment()) {
        tag->setBackColor(0);
        tag->color = 0xb;
      } else if (homeTeam->alignment != mouse->getAlignment() && inSight(mouse)) {
        tag->setBackColor(0);
        tag->color = 0xef;
      } else {
        goto cursor;
      }
      tag->SetHelpText(text);
      tag->ShowGUIWindow(1);
      goto cursor;
    case 0x1d:  // 0x6d10bd
      std::snprintf(text, sizeof(text), "%s", static_cast<TrainCar*>(mouse)->name);  // +0x84
      tag->object = mouse;
      tag->setBackColor(0x1f);
      tag->color = 0xc;
      if (mouse->isCaptured() != 0) {
        tag->setBackColor(0x1f);
        tag->color = 0xc;
      } else if (homeTeam->alignment == mouse->getAlignment()) {
        tag->setBackColor(0);
        tag->color = 0xb;
      } else if (homeTeam->alignment != mouse->getAlignment() && inSight(mouse)) {
        tag->setBackColor(0);
        tag->color = 0xef;
      } else {
        mouseClass = mouse->getAlignment() == homeTeam->alignment ? 3 : 1;
        goto cursor;
      }
      tag->SetHelpText(text);
      tag->ShowGUIWindow(1);
      mouseClass = mouse->getAlignment() == homeTeam->alignment ? 3 : 1;
      goto cursor;
    default:
      goto other;
  }
other:  // 0x6d1a48
  if (homeTeam->alignment == mouse->getAlignment() || mouse->isDestroyed() != 0 ||
      (mouse->objectClass == 0x18 && static_cast<MiscTerrainObject*>(mouse)->kind == 5))
    mouseClass = 5;
  else
    mouseClass = 6;

cursor:  // 0x6d1b88
  {
    aObject* const target = event->object;
    const int32_t dy = event->y - target->globalY();  // +0x3c
    const int32_t dx = event->x - target->globalX();  // +0x38
    m.x = float(dx);
    m.y = float(dy);
  }
  if (jumpMode != 0) {
    auto noJump = [&] {  // 0x6d1bd6
      setCursor(8);
      jumpCursor = -1;
    };
    if (event->object->GetCamera() == nullptr) {
      noJump();
      return;
    }
    for (int32_t i = 0; i < numSelected; i++) {
      auto* unit = static_cast<GameObject*>(objectList->findObjectFromPart(selected[i]));
      if (unit == nullptr) continue;  // FIX (A): docs/fixes.md (InterfaceObject::UpdateMouseState)
      if (isMoverClass(unit) && unit->getPilot() != nullptr && unit->getPilot()->getTacOrderQueue(nullptr) >= 0xf) {
        noJump();
        return;
      }
    }
    if (order != 0x1f && order != 3 && order != 0x11 && application->fieldae0 == 0) {
      order = 0;
      field18 = 0;
    }
    if (mouseObject != nullptr)
      pos = mouseObject->getPosition();
    else
      event->object->GetCamera()->inverseProject(m, pos);
    const int32_t picked = order;
    if (picked == 0x11) {
      if (JumpOK(pos, nullptr, jumpMode) == 0) {
        noJump();
        return;
      }
      setCursorOffset(m);
      setCursor(picked);
      jumpCursor = 2;
      return;
    }
    if (GameMap->cellPassable(pos) != 0) {
      setCursorOffset(m);
      if (order == 3) {
        setCursor(0x10);
        jumpCursor = 1;
      } else {
        setCursor(0xf);
        jumpCursor = 0;
      }
      return;
    }
    setCursor(8);
    jumpCursor = picked == 3 ? 1 : 0;
    return;
  }
  if (order == 9 && refitCheck(mouseObject) == 0) {
    order = 0;
    field18 = 0;
  } else if (order == 0 && refitCheck(mouseObject) != 0) {
    order = 9;
    field18 = 0;
  }
  if (order == 10 && getFixedCheck(mouseObject) == 0) {
    order = 0;
    field18 = 0;
  } else if (order == 0 && getFixedCheck(mouseObject) != 0) {
    order = 10;
    field18 = 0;
  }
  {
    GameObject* const under = mouseObject;
    // IsBadReadPtr (0x77a090)
    Assert(under == nullptr || readable(under) ? 1 : 0, uint32_t(reinterpret_cast<uintptr_t>(under)),
           " Mouseobject is bad!!! ", nullptr);
    Assert(homeTeam == nullptr || readable(homeTeam) ? 1 : 0, uint32_t(reinterpret_cast<uintptr_t>(homeTeam)),
           " homeTeam is bad!!! ", nullptr);
    if (under != nullptr && under->isCaptureable() != 0 && (order == 0 || order == 3) &&
        under->getAlignment() != homeTeam->alignment && inSight(under)) {
      canCapture = 1;
      captureBlocked = under->getCaptureBlocker(homeTeam->alignment) != nullptr ? 1 : 0;  // +0x194
    } else {
      canCapture = 0;
      captureBlocked = 0;
    }
    if (selectedBuilding != nullptr && (under == nullptr || under->isBuilding() == 0)) {  // +0x114
      selectedBuilding->setSelected(0);
      selectedBuilding = nullptr;
    }
    // FIX (A): docs/fixes.md (InterfaceObject::UpdateMouseState): no tactical map, no palette.
    if (Terrain::terrainTacticalMap != nullptr) Terrain::terrainTacticalMap->updateOrderPalette();
    if (event->object->GetCamera() == nullptr && event->object->field58 != 8) return;
    if (order == 0x33) {
      setCursor(under != nullptr && isMoverClass(under) && under->objectClass != 4 && under->isRevealed() != 0 ? 0xe
                                                                                                             : 8);
      return;
    }
  }
  if (AnySelected(0) == 0 || order == 0x4a) {
    setCursor(0);
    return;
  }
  updateCursor(*event, m, pos);
}

// UpdateMouseState's cursor by what is under it and the order picked (0x6d2051..0x6d2765).
void InterfaceObject::updateCursor(aEvent& event, vector_2d& m, vector_3d& pos) {
  auto moveCursor = [&] {  // 0x6d2703
    setCursorOffset(m);
    setCursor(order == 3 ? 0x10 : 0xf);
  };
  auto ifArmed = [&](int32_t type) { setCursor(AnySelected(1) != 0 ? type : 8); };
  auto attackCursor = [&] {  // 0x6d2266
    if (AnySelected(1) == 0) {
      setCursor(8);
      return;
    }
    setCursor(mouseObject != nullptr && mouseObject->objectClass == 2 ? 5 : 1);
  };
  auto captureCursor = [&] { setCursor(captureBlocked != 0 ? 0xc : 0xb); };  // 0x6d25fb
  auto jumpTo = [&](const vector_3d& where) {
    if (JumpOK(where, nullptr, jumpMode) == 0) {
      setCursor(8);
      return;
    }
    setCursorOffset(m);
    setCursor(0x11);
  };
  auto jumpToGround = [&] {  // 0x6d23fb, 0x6d2541
    Camera* camera = event.object->GetCamera();
    if (camera == nullptr) return;  // FIX (A): docs/fixes.md (InterfaceObject::UpdateMouseState)
    camera->inverseProject(m, pos);
    jumpTo(pos);
  };
  auto moveToGround = [&] {  // 0x6d26bc, 0x6d2331
    Camera* camera = event.object->GetCamera();
    if (camera == nullptr) return;  // FIX (A): docs/fixes.md (InterfaceObject::UpdateMouseState)
    camera->inverseProject(m, pos);
    if (GameMap->cellPassable(pos) == 0) {
      setCursor(8);
      return;
    }
    moveCursor();
  };
  // The orders the tables share: 0xc..0xf the attacks, 0x13, 0x17..0x1e. Answers whether it was one.
  auto shared = [&](int32_t picked) {
    switch (picked) {
      case 0xc: ifArmed(2); return true;
      case 0xd: ifArmed(3); return true;
      case 0xe: ifArmed(4); return true;
      case 0xf: ifArmed(5); return true;
      case 0x13: setCursor(7); return true;
      default: break;
    }
    if (picked >= 0x17 && picked <= 0x1e) {
      attackCursor();
      return true;
    }
    return false;
  };
  const int32_t picked = order;
  switch (uint32_t(mouseClass)) {
    case 5:
    case 7: {  // 0x6d2067
      if (picked == 0xa) {
        setCursor(0xa);
        return;
      }
      if (AnySelected(0) == 0 || mouseClass != 5) break;
      GameObject* const under = mouseObject;
      if (under->isRevealed() == 0) {  // +0x190
        moveCursor();
        return;
      }
      int32_t type = 0;
      switch (order) {
        case 3:
          setCursorOffset(m);
          type = 0x10;
          break;
        case 0xc:
        case 0xd:
        case 0xe:
        case 0xf:
          type = AnySelected(1) != 0 ? order - 0xa : 8;
          break;
        case 0x11:
          if (under != nullptr) {
            if (JumpOK(under->getPosition(), nullptr, jumpMode) == 0) {
              type = 8;
            } else {
              setCursorOffset(m);
              type = 0x11;
            }
          } else {
            Camera* camera = event.object->GetCamera();
            if (camera == nullptr) return;  // FIX (A): docs/fixes.md (InterfaceObject::UpdateMouseState)
            camera->inverseProject(m, pos);
            if (JumpOK(pos, nullptr, jumpMode) == 0) {
              type = 8;
            } else {
              setCursorOffset(m);
              type = 0x11;
            }
          }
          break;
        case 0x13:
          type = 7;
          break;
        default:  // 0x6d21e7
          if (uint8_t(under->status) == 2 || uint8_t(under->status) == 1 ||  // +0x30
              (under->objectClass == 0x18 && static_cast<MiscTerrainObject*>(under)->kind == 5) ||
              under->getAlignment() == homeTeam->alignment) {
            setCursorOffset(m);
            type = 0xf;
          } else {
            type = 1;
          }
          break;
      }
      setCursor(type);
      if (canCapture != 0) captureCursor();
      return;
    }
    case 3:
      break;
    case 0:  // 0x6d236b
      if (shared(picked)) return;
      switch (picked) {
        case 3:
          setCursorOffset(m);
          setCursor(0x10);
          return;
        case 9: setCursor(0xa); return;
        case 0xb:
        case 0x10: ifArmed(6); return;
        case 0x11: jumpToGround(); return;
        case 0x33: setCursor(0xe); return;
        default: setCursor(0); return;
      }
    case 1:
    case 6:  // 0x6d2433
      if (shared(picked)) return;
      switch (picked) {
        case 3:
          setCursorOffset(m);
          setCursor(0x10);
          return;
        case 0x10: ifArmed(6); return;
        case 0x11: {  // 0x6d2489
          GameObject* const under = mouseObject;
          if (under == nullptr) {
            jumpToGround();
            return;
          }
          if (isMoverClass(under)) {
            setCursor(JumpOK(under->getPosition(), nullptr, jumpMode) != 0 ? 1 : 8);
            return;
          }
          jumpTo(under->getPosition());
          return;
        }
        case 0x33: setCursor(mouseClass == 1 ? 0xe : 0xf); return;
        default:  // 0x6d25f4
          if (canCapture != 0)
            captureCursor();
          else
            ifArmed(1);
          return;
      }
    case 2:  // 0x6d2655
      if (shared(picked)) return;
      switch (picked) {
        case 3:
          setCursorOffset(m);
          setCursor(0x10);
          return;
        case 0xb:
        case 0x10: ifArmed(6); return;
        case 0x33: setCursor(0xe); return;
        default: setCursor(8); return;
      }
    case 4:  // 0x6d26bc
      moveToGround();
      return;
    default:
      return;
  }
  // 0x6d2245
  if (shared(order)) return;
  switch (order) {
    case 0xb:
    case 0x10: ifArmed(6); return;
    case 0x11: {  // 0x6d22a5
      Camera* camera = event.object->GetCamera();
      if (camera == nullptr) return;  // FIX (A): docs/fixes.md (InterfaceObject::UpdateMouseState)
      camera->inverseProject(m, pos);
      jumpTo(pos);
      return;
    }
    case 0x33: setCursor(mouseClass == 3 ? 0xe : 0xf); return;
    default:  // 0x6d22f8
      if (AnySelected(0) == 0) return;
      if (canCapture != 0)
        captureCursor();
      else
        moveToGround();
      return;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006d2990 ?CallStrike@InterfaceObject@@QAEXHPAVvector_3d@@PAVGameObject@@HHM@Z (InterfaceObject::CallStrike)
void InterfaceObject::CallStrike(int32_t strikeType, vector_3d* position, GameObject* target, int32_t commanderStrike,
                                 int32_t clanStrike, float time) {
  if (strikeType != 0xf8 && strikeType != 0xf9 && strikeType != 0xfa && strikeType != 0x1fb && strikeType != 0x1fc &&
      strikeType != 0x1fd && strikeType != 0x204)
    return;
  vector_3d where;
  if (position != nullptr) {
    where = *position;
  } else {
    if (target == nullptr) return;
    where = target->getPosition();
  }
  int32_t commander = 0;
  Team* team = innerSphereTeam;
  if (commanderStrike != 0) {
    commander = HomeCommander->getId();  // +0x8
    team = HomeCommander->getTeam();     // +0x10
  } else if (clanStrike != 0) {
    if (events.MPlayer != nullptr) Fatal(0, " Iface.CallStrike: Need more info than clanStrike in MPlayer ", nullptr);
    team = clanTeam;
    commander = 1;
  }
  uint32_t kind = 0;
  for (int32_t row = 0; row < 7; row++) {
    if (strikeKinds[row * 3] == uint32_t(strikeType)) {
      kind = strikeKindAt(row * 3 + team->id + 1);
      break;
    }
  }
  // 0x6d2b3c: kinds 0, 1, 4 and 5 want the spot in sight
  if (kind <= 5 && kind != 2 && kind != 3 && team->lineOfSight(where) == 0) {
    soundSystem->playDigitalSample(0x33, 1, nullptr, 0, 0);
    return;
  }
  const int32_t seconds = crt_ftol(time);
  if (events.MPlayer != nullptr && !isNetworkServer()) {
    if (multiPlayerHooks.sendPlayerArtillery)
      multiPlayerHooks.sendPlayerArtillery(static_cast<MultiPlayer*>(events.MPlayer)->field20, int32_t(kind), where,
                                           seconds);
    return;
  }
  CallArtillery(commander, int32_t(kind), where, seconds, 0);
}

// MCX.EXE 2.99.7.2601 @ 0x006d2b60 ?AddSalvageIcon@InterfaceObject@@QAEXPAVGameObject@@@Z (InterfaceObject::AddSalvageIcon): never called; preserved.
void InterfaceObject::AddSalvageIcon(GameObject* object) {
  auto* node = new (std::nothrow) aSalvageIcon::Node;
  if (node == nullptr) return;
  node->object = object;
  auto* icon = static_cast<aSalvageIcon*>(salvageIcon);
  node->next = icon->list;
  icon->list = node;
}

// MCX.EXE 2.99.7.2601 @ 0x006d2ba0 ?HideTags@InterfaceObject@@QAEXXZ (InterfaceObject::HideTags)
void InterfaceObject::HideTags() {
  for (aFloatHelp* tag : tags)
    if (tag != nullptr) tag->ShowGUIWindow(0);  // FIX (A): docs/fixes.md (InterfaceObject::HideTags)
}

// MCX.EXE 2.99.7.2601 @ 0x006d2bd0 ?WhackTags@InterfaceObject@@QAEXXZ (InterfaceObject::WhackTags): never called; preserved.
void InterfaceObject::WhackTags() {
  HideTags();
  for (aFloatHelp* tag : tags)
    if (tag != nullptr) tag->tossBitmaps();  // FIX (A): docs/fixes.md (InterfaceObject::HideTags)
}

// MCX.EXE 2.99.7.2601 @ 0x006d2c60 ?JumpOK@InterfaceObject@@QAEHVvector_3d@@PAVGameObject@@H@Z (InterfaceObject::JumpOK)
int32_t InterfaceObject::JumpOK(vector_3d position, GameObject* object, int32_t queued) {
  int32_t result = 1;
  if (object != nullptr && isMoverClass(object) && object->getTeam() == homeTeam) return 0;
  if (GameMap->cellPassable(position) == 0) return 0;
  // FIX (A): docs/fixes.md (InterfaceObject::JumpOK): room for a pilot's whole queue (the original's holds 16).
  QueuedTacOrder queue[1 + 0x7f];
  auto outOfRange = [&](GameObject* unit, bool useQueue) {
    const int32_t n = unit->getPilot()->getTacOrderQueue(nullptr);
    vector_3d from;
    if (n > 0 && useQueue) {
      unit->getPilot()->getTacOrderQueue(queue);
      from = queue[n - 1].firstWayPoint;
    } else {
      from = unit->getPosition();
    }
    const double dx = double(from.x) - double(position.x);
    const double dy = double(from.y) - double(position.y);
    const float dz = float(double(from.z) - double(position.z));
    const float distance = float(std::sqrt((dy * dy + double(dz) * double(dz)) + dx * dx));
    return x87Below(static_cast<Mover*>(unit)->getJumpRange(nullptr, nullptr), distance);  // +0x340
  };
  const int32_t count = numSelected;
  for (int32_t i = 0; i < count; i++) {
    auto* unit = static_cast<GameObject*>(objectList->findObjectFromPart(selected[i]));
    if (unit == nullptr) continue;  // FIX (A): docs/fixes.md (InterfaceObject::JumpOK)
    if (!isMoverClass(unit) || unit->getPilot() == nullptr) continue;
    if (outOfRange(unit, queued != 0)) return 0;
  }
  const int32_t lances = numSelectedLances;
  for (int32_t l = 0; l < lances; l++) {
    MoverGroup* group = selectedLances[l];
    if (group == nullptr) continue;
    const int32_t movers = group->numMovers;
    for (int32_t k = 0; k < movers; k++) {
      GameObject* unit = group->movers[k];
      if (unit == nullptr) continue;  // FIX (A): docs/fixes.md (InterfaceObject::JumpOK)
      if (!isMoverClass(unit) || unit->getPilot() == nullptr) continue;
      if (outOfRange(unit, true)) {
        result = 0;
        break;
      }
    }
  }
  return result;
}

// MCX.EXE 2.99.7.2601 @ 0x006d31b0 ?setCursorOffset@InterfaceObject@@QAEXVvector_2d@@@Z (InterfaceObject::setCursorOffset)
void InterfaceObject::setCursorOffset(vector_2d mouse) {
  if (Terrain::terrainTacticalMap != nullptr && Terrain::terrainTacticalMap->inside != 0) cursorBase = 6;  // +0x808
  if (numSelected == 0) cursorBase = 6;
  const int32_t count = numSelected;
  float sumX = 0.0f;
  float sumY = 0.0f;
  for (int32_t i = 0; i < count; i++) {
    auto* unit = static_cast<GameObject*>(objectList->findObjectFromPart(selected[i]));
    if (unit == nullptr) continue;
    sumX = float(double(sumX) + double(unit->getScreenPos(0).x));  // +0xa4
    sumY = float(double(sumY) + double(unit->getScreenPos(0).y));
  }
  const float meanX = float(double(sumX) / double(count));
  const double meanY = double(sumY) / double(count);
  const float slope = float(std::fabs(double(mouse.y) - meanY) / std::fabs(double(mouse.x) - double(meanX)));
  int32_t step = 0;
  if (!x87BelowOrEqual(slope, slopeTest[0])) {
    while (step < 8) {
      const float next = slopeTest[step + 1];
      step++;
      if (x87BelowOrEqual(slope, next)) break;
    }
  }
  if (x87Below(mouse.y, meanY)) {
    cursorBase = x87Below(mouse.x, meanX) ? step : 0x10 - step;
  } else if (!x87BelowOrEqual(mouse.x, meanX)) {
    cursorBase = step + 0x10;
  } else {
    cursorBase = 0x20 - step;
    if (cursorBase == 0x20) cursorBase = 0;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006d3330 ?refitCheck@InterfaceObject@@QAEHPAVGameObject@@@Z (InterfaceObject::refitCheck)
int32_t InterfaceObject::refitCheck(GameObject* target) {
  if (numSelected != 1) return 0;
  auto* refitter = static_cast<GameObject*>(objectList->findObjectFromPart(selected[0]));
  if (refitter == nullptr || refitter->objectClass != 3) return 0;
  if (x87BelowOrEqual(refitter->getRefitPoints(), 0.0)) return 0;  // +0x1b0
  if (target == nullptr || !isMoverClass(target)) return 0;
  int32_t ammoOnly = 0;
  std::memcpy(&ammoOnly, static_cast<Mover*>(refitter)->field7c4, 4);  // +0x7c4
  if (static_cast<Mover*>(target)->needsRefit(ammoOnly) == 0) return 0;  // +0x2f8
  return static_cast<Mover*>(target)->localMoverId >= 0 ? 1 : 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006d33c0 ?getFixedCheck@InterfaceObject@@QAEHPAVGameObject@@@Z (InterfaceObject::getFixedCheck)
int32_t InterfaceObject::getFixedCheck(GameObject* building) {
  if (building == nullptr || building->objectClass != 0x1b) return 0;
  if (x87BelowOrEqual(building->getRefitPoints(), 0.0)) return 0;
  if (homeTeam->alignment != building->getAlignment()) return 0;
  if (numSelected != 1) return 0;
  auto* unit = static_cast<GameObject*>(objectList->findObjectFromPart(selected[0]));
  if (unit == nullptr || !isMoverClass(unit)) return 0;
  if (static_cast<Mover*>(unit)->needsRefit(0) == 0) return 0;
  const int32_t mechBay = static_cast<TreeBuilding*>(building)->mechBay;  // +0x130
  if (!((unit->objectClass == 2 && mechBay != 0) || (unit->objectClass == 3 && mechBay == 0))) return 0;
  return x87Below(unit->distanceFrom(building->getPosition()), 100.0) ? 1 : 0;  // +0xd8
}

// ---- iCallbk.cpp: the interface's callback and the cheats

// MCX.EXE 2.99.7.2601 @ 0x006c88a0 ?UpdateMouseStateCallback@@YAXXZ (UpdateMouseStateCallback)
void UpdateMouseStateCallback() {
  if (events.turn > 1 && iface() != nullptr) iface()->UpdateMouseState(nullptr);  // FIX (A): docs/fixes.md (theInterface)
}

namespace {
// The bar's units in button order, each live one handed to fn (the loops of 0x6c88c0, 0x6c8a20, 0x6c8ac0).
// FIX (A): docs/fixes.md (HealAll): no interface or bar, none.
template <typename Fn>
void eachLiveUnit(Fn fn) {
  InterfaceObject* in = iface();
  if (in == nullptr || in->mechBar == nullptr) return;
  for (int16_t i = 0; i < int16_t(in->mechBar->numButtons); i++) {
    if (in->mechBar->GetButtonFromIndex(i) == nullptr) continue;
    GameObject* unit = in->mechBar->GetButtonFromIndex(i)->object;  // +0x4b0
    if (unit == nullptr || unit->isDisabled() != 0) continue;
    fn(static_cast<Mover*>(unit));
  }
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006c88c0 ?HealAll@@YAXXZ (HealAll)
void HealAll() {
  watch(0x6c88c0);
  eachLiveUnit([](Mover* unit) {
    auto* armor = static_cast<MoverArmorLocation*>(unit->armor);
    for (int32_t k = 0; k < int8_t(unit->numArmorLocations); k++) armor[k].cur = float(armor[k].max);
    for (int32_t k = 0; k < unit->numBodyLocations; k++) unit->body[k].curStructure = float(unit->body[k].maxStructure);
    if (unit->objectClass == 2) {
      static_cast<BattleMech*>(unit)->calcLegStatus();
      static_cast<BattleMech*>(unit)->calcTorsoStatus();
    }
    for (int32_t k = unit->numOther; k < unit->numOther + unit->numWeapons; k++) unit->inventory[k].broken = 0;
    for (int32_t k = 0; k < unit->numAmmoTypes; k++)
      if (unit->ammoTypeTotals[k * 3 + 1] != 9999) unit->ammoTypeTotals[k * 3 + 1] = unit->ammoTypeTotals[k * 3 + 2];
  });
}

// MCX.EXE 2.99.7.2601 @ 0x006c8a20 ?DeadEye@@YAXXZ (DeadEye)
void DeadEye() {
  watch(0x6c8a20);
  eachLiveUnit([](Mover* unit) {
    if (unit->getPilot() != nullptr) unit->getPilot()->skills[3] = 0x78;  // +0x24
  });
}

// MCX.EXE 2.99.7.2601 @ 0x006c8ac0 ?Test3@@YAXXZ (Test3): never called; preserved.
void Test3() {
  eachLiveUnit([](Mover* unit) {
    MasterComponent* list = MasterComponentList;
    if (unit->ammoTypeTotals != nullptr) {
      for (int32_t k = unit->numOther; k < unit->numOther + unit->numWeapons; k++) {
        MoverInventoryItem& item = unit->inventory[k];
        item.masterId = 0x70;
        item.health = uint8_t(list[0x70].health);  // +0x3a01
        item.amount = int16_t(list[item.masterId].count.amount);
        item.broken = 0;
        item.ammoType = 0;
      }
      unit->ammoTypeTotals[0] = list[0x70].weapon.ammoMasterId;  // +0x3a25
      unit->ammoTypeTotals[1] = 0x14d;
      unit->ammoTypeTotals[2] = 0x14d;
    } else {
      for (int32_t k = unit->numOther; k < unit->numOther + unit->numWeapons; k++) {
        MoverInventoryItem& item = unit->inventory[k];
        item.masterId = 0x9a;
        item.health = uint8_t(list[0x9a].health);  // +0x4fa9
        item.amount = -1;
        item.broken = 0;
        item.ammoType = -1;
      }
    }
    unit->calcWeaponEffectiveness(-1);  // +0x2ac
    unit->calcWeaponEffectiveness(0);
    unit->calcWeaponRangeRatings();  // +0x2b0
  });
}
