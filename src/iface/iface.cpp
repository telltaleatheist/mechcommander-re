#include "iface/iface.h"

#include <cstdio>
#include <cstdlib>

#include "Camera/viewwin.h"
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

InterfaceHooks interfaceHooks;
aCallback* scrollCallback = nullptr;    // 0x00808034
aCallback* moveCallback = nullptr;      // 0x00808038
aObject* dragTarget = nullptr;          // 0x00808044
GameObject* selectedBuilding = nullptr; // 0x00808048
uint8_t danceStep = 0;                  // 0x0080802c
int16_t danceFrames = 0;                // 0x0080802e
const uint8_t lanceColorArray[8] = {0xee, 0xe5, 0x0e, 0xb5, 0x12, 0, 0, 0};  // 0x0079621c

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

void deletePort(aPort*& port) {
  if (port == nullptr) return;
  port->destroy();  // vtable +0x4
  delete port;
  port = nullptr;
}
}  // namespace

// ---- FriendlyMechIcon (MC1-214's; its overrides through interfaceHooks)

int32_t FriendlyMechIcon::init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name) {
  if (interfaceHooks.mechIconInit) return interfaceHooks.mechIconInit(this, x, y, w, h, name);  // 0x6c9450
  return aObject::init(x, y, w, h, name);
}
void FriendlyMechIcon::destroy() {
  if (interfaceHooks.mechIconDestroy) return interfaceHooks.mechIconDestroy(this);  // 0x6c94f0
  aObject::destroy();
}
void FriendlyMechIcon::draw() {
  if (interfaceHooks.mechIconDraw) return interfaceHooks.mechIconDraw(this);  // 0x6c97b0
  aObject::draw();
}
void FriendlyMechIcon::display() {
  if (interfaceHooks.mechIconDisplay) return interfaceHooks.mechIconDisplay(this);  // 0x6c9830
  aObject::display();
}
void FriendlyMechIcon::drawBox(uint8_t color, int32_t left, int32_t top, int32_t right, int32_t bottom) {
  if (interfaceHooks.mechIconDrawBox) return interfaceHooks.mechIconDrawBox(this, color, left, top, right, bottom);  // 0x6c9840
  aObject::drawBox(color, left, top, right, bottom);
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
    } else if (interfaceHooks.isSelected != nullptr && interfaceHooks.isSelected(icon->partId) != 0) {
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
    if (interfaceHooks.deselectEnemy) interfaceHooks.deselectEnemy();
    if (interfaceHooks.clearMechSelection) interfaceHooks.clearMechSelection();
    if (interfaceHooks.parserClearSubjects) interfaceHooks.parserClearSubjects(parser);
    soundSystem->playDigitalSample(0x30, 1, nullptr, 0, 0);
    if (interfaceHooks.selectLance) interfaceHooks.selectLance(group);
    if (interfaceHooks.parserAddLance) interfaceHooks.parserAddLance(parser, group, 0);
  } else if (interfaceHooks.isLanceSelected != nullptr && interfaceHooks.isLanceSelected(group) != 0) {
    if (interfaceHooks.deselectLance) interfaceHooks.deselectLance(group);
    if (interfaceHooks.parserRemoveLance) interfaceHooks.parserRemoveLance(parser, group);
  } else {
    if (interfaceHooks.deselectEnemy) interfaceHooks.deselectEnemy();
    soundSystem->playDigitalSample(0x30, 1, nullptr, 0, 0);
    if (interfaceHooks.selectLance) interfaceHooks.selectLance(group);
    if (interfaceHooks.parserAddLance) interfaceHooks.parserAddLance(parser, group, 1);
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
  if (interfaceHooks.hideTags) interfaceHooks.hideTags();  // 0x6d2ba0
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
  field10c = -1;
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
  field114 = nullptr;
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
  field284 = 0;
  field288 = -1;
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
    if (interfaceHooks.deleteParser) interfaceHooks.deleteParser(parser);  // ::operator delete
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
  parser = interfaceHooks.newParser ? interfaceHooks.newParser() : nullptr;
  if (parser == nullptr) return 3;
  if (interfaceHooks.parserInit) interfaceHooks.parserInit(parser);
  fielda4 = 0;
  field10c = -1;
  field110 = 0;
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
  field114 = nullptr;
  map->setDepth(0x50);  // +0x78
  aMechBar* bar = mechBar;
  if (bar->GetButtonFromIndex(0) != nullptr) Terrain::terrainTacticalMap->SetID(bar->GetButtonFromIndex(0)->partId);
  bar->ShowGUIWindow(1);
  bar->InitLances();
  dragTarget = nullptr;
  field284 = 0;
  setKey(keys[(0x210 - 0x118) / 4], events.MPlayer != nullptr ? 0x2e : 0x1f);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006d0320 ?EndScenario@InterfaceObject@@QAEXXZ (InterfaceObject::EndScenario)
void InterfaceObject::EndScenario() {
  if (interfaceHooks.clearMechSelection) interfaceHooks.clearMechSelection();  // 0x6d0d70
  selectedBuilding = nullptr;
  if (parser != nullptr) {
    if (interfaceHooks.deleteParser) interfaceHooks.deleteParser(parser);  // ::operator delete
    parser = nullptr;
  }
  aMechBar* bar = mechBar;
  for (int32_t i = 0; i < 0xc; i++)
    if (bar != nullptr && i < 4 && bar->lances[i] != nullptr) bar->lances[i]->destroy();  // +0x8
  bar->cleanUp();
  bar->ShowGUIWindow(0);
  bar->DestroyLances();
  if (interfaceHooks.hideTags) interfaceHooks.hideTags();  // 0x6d2ba0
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
  if (interfaceHooks.mechIconSetId) interfaceHooks.mechIconSetId(icon, partId);  // 0x6c9bf0
  icon->active = active;
  icon->ShowGUIWindow(active);
  if (onBar != 0) {
    aMechBar* bar = mechBar;
    icon->lance = lance;
    bar->AddButton(icon);
    bar->draw();  // +0x40
    icon->setEventRoutine(interfaceHooks.mechIconHandleEvent);  // +0xd0, 0x6c7f90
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
  if (interfaceHooks.mechIconSetId) interfaceHooks.mechIconSetId(icon, icon->partId);  // 0x6c9bf0
  bar->PlaceButtons(1);
}

// MCX.EXE 2.99.7.2601 @ 0x006d05f0 ?RemoveMech@InterfaceObject@@QAEXJ@Z (InterfaceObject::RemoveMech)
void InterfaceObject::RemoveMech(int32_t partId) {
  if (interfaceHooks.isOurs != nullptr && interfaceHooks.isOurs(int16_t(partId)) != 0) {  // 0x6d0e30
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
          (numSelected < 12 ? selected[numSelected] : fielde8[numSelected - 12]) = 0;  // +0xb8 + 4 * count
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
            if (interfaceHooks.deselectLance) interfaceHooks.deselectLance(group);
            if (interfaceHooks.parserRemoveLance) interfaceHooks.parserRemoveLance(parser, group);
          }
        }
      }
    }
    if (parser != nullptr && interfaceHooks.parserRemovePart) interfaceHooks.parserRemovePart(parser, partId);  // 0x6d37b0
  }
  if (field114 != nullptr && field114->partId == partId) field114 = nullptr;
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
