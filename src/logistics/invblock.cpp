#include "logistics/invblock.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "Vfx/sprites.h"
#include "Vfx/vfx.h"
#include "crt/fixed.h"
#include "crt/ftol.h"
#include "gui/afont.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/scrlpane.h"
#include "Sound/soundsys.h"
#include "logistics/logdlg.h"
#include "logistics/ticker.h"
#include "mission/mission.h"
#include "logistics/loggen.h"
#include "main.h"
#include "mission/scenario.h"

InvBlockDrag invBlockDrag;

namespace {
// The exe's "%.0f %s" forms through Visual C++ 6's printf (crtFixed: halves round up). FIX (A): docs/fixes.md (InventoryBlock).
void crtTonFormat(char* out, size_t size, const char* format, double tons, const char* text) {
  std::string result;
  for (const char* c = format; *c != 0; ++c) {
    if (c[0] == '%' && c[1] == '.' && c[2] == '0' && c[3] == 'f') {
      result += crtFixed(tons, 0);
      c += 3;
    } else if (c[0] == '%' && c[1] == 's') {
      result += text;
      ++c;
    } else {
      result += *c;
    }
  }
  std::snprintf(out, size, "%s", result.c_str());
}
}

// MCX.EXE 2.99.7.2601 @ 0x006d4660 ?init@InventoryBlock@@QAEXJJPAVlPort@@@Z
void InventoryBlock::init(int32_t atX, int32_t atY, lPort* displayPort) {
  lObject::init(atX, atY, 0xad, 0x2b, nullptr, displayPort);
  enabled = 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006d46a0 ?destroy@InventoryBlock@@UAEXXZ
void InventoryBlock::destroy() { lObject::destroy(); }

// MCX.EXE 2.99.7.2601 @ 0x006d46b0 ?drawBackground@InventoryBlock@@QAEXPAVlPort@@@Z
void InventoryBlock::drawBackground(lPort* port) {
  VFX_pane_copy(logFields.inventoryPicture->frame(), 0, 0, port->frame(), 0, index * height(), -1);
}

// MCX.EXE 2.99.7.2601 @ 0x006d46f0 ?drawDisabled@InventoryBlock@@QAEXXZ (an empty routine)
void InventoryBlock::drawDisabled() {}

// MCX.EXE 2.99.7.2601 @ 0x006d4700 ?enableBlock@InventoryBlock@@QAEXH@Z
void InventoryBlock::enableBlock(int32_t enable) {
  enabled = enable;
  draw();
}

// MCX.EXE 2.99.7.2601 @ 0x006d4720 ?init@MechInventoryBlock@@QAEXPAVLogMech@@@Z
void MechInventoryBlock::init(LogMech* newMech) {
  diagram = nullptr;
  mech = newMech;
  InventoryBlock::init(0, 0, logFields.purchaseScreen != nullptr ? logFields.purchaseScreen->lport() : nullptr);  // FIX (A): no purchase screen yet
  index = mech->nameIndex;
}

// MCX.EXE 2.99.7.2601 @ 0x006d4770 ?destroy@MechInventoryBlock@@UAEXXZ
void MechInventoryBlock::destroy() {
  if (diagram != nullptr) {
    diagram->destroy();
    delete diagram;
    diagram = nullptr;
  }
  mech = nullptr;
  InventoryBlock::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006d47c0 ?draw@MechInventoryBlock@@UAEXXZ
void MechInventoryBlock::draw() {
  if (enabled == 0) drawDisabled();
}

// MCX.EXE 2.99.7.2601 @ 0x006d47d0 ?drawBackground@MechInventoryBlock@@QAEXXZ
void MechInventoryBlock::drawBackground() {
  lPort* port = logFields.inventoryPort[0];
  InventoryBlock::drawBackground(port);
  LogMech* m = mech;
  const int32_t top = index * height();
  aFont::writeString(guiFonts.yellowDropFont, port->frame(), 0x26, top + 7, reinterpret_cast<uint8_t*>(m->name), -1);
  char format[256];
  char text[256];
  cLoadString(thisInstance, 0x4e, format, 0xfe);
  crtTonFormat(text, sizeof text, format, double(m->curTonnage), m->weightClass);
  aFont::writeString(guiFonts.blueDropFont, port->frame(), 0x26, top + 0x15, reinterpret_cast<uint8_t*>(text), -1);
  lPort* body = diagram;
  if (body == nullptr) {
    body = new lPort;
    diagram = body;
    body->init(0x1c, 0x1e, 1);
    VFX_pane_wipe(body->frame(), 0x10);
    Logistics log;
    for (int32_t location = 0; location < 8; ++location) log.drawMechBodyLoc(m, location, body, 2, 0);
    static const uint64_t scaleBits = 0x3f0d1c6674f499a1ULL;  // 0x007811c0
    double scale;
    std::memcpy(&scale, &scaleBits, sizeof scale);
    const int32_t bar = 0x1b - crt_ftol(double(m->br) * scale * 26.0);
    VFX_line_draw(body->frame(), 0, 0x1b, 0, bar, 0, 0xe4);
    VFX_line_draw(body->frame(), 1, 0x1b, 1, bar, 0, 0xe4);
  }
  body->copyTo(port->frame(), 5, top + 2, 1);
}

// MCX.EXE 2.99.7.2601 @ 0x006d49a0 ?deleteDiagram@MechInventoryBlock@@QAEXXZ
void MechInventoryBlock::deleteDiagram() {
  if (diagram != nullptr) {
    diagram->destroy();
    delete diagram;
  }
  diagram = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006d5f60 ?init@PilotInventoryBlock@@QAEXPAVLogWarrior@@@Z
void PilotInventoryBlock::init(LogWarrior* newWarrior) {
  mech = nullptr;
  field4d4 = 0;
  warrior = newWarrior;
  InventoryBlock::init(0, 0, logFields.purchaseScreen != nullptr ? logFields.purchaseScreen->lport() : nullptr);  // FIX (A): no purchase screen yet
  index = invBlockDrag.pilotCounter++;
  char path[256];
  std::snprintf(path, sizeof path, "%slogart\\%s", artPath, warrior->picture);  // FIX (A): docs/fixes.md (InventoryBlock)
  picture = new lPort;
  picture->init(path);
}

// MCX.EXE 2.99.7.2601 @ 0x006d6020 ?destroy@PilotInventoryBlock@@UAEXXZ
void PilotInventoryBlock::destroy() {
  lPort* old = picture;
  warrior = nullptr;
  if (old != nullptr) {
    old->destroy();
    delete old;
    picture = nullptr;
  }
  InventoryBlock::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006d6070 ?draw@PilotInventoryBlock@@UAEXXZ
void PilotInventoryBlock::draw() {
  if (enabled == 0) drawDisabled();
}

// MCX.EXE 2.99.7.2601 @ 0x006d6080 ?drawBackground@PilotInventoryBlock@@QAEXXZ
void PilotInventoryBlock::drawBackground() {
  auto* art = new lPort;
  art->init(logFields.inventoryPicture->width(), logFields.inventoryPicture->height(), 1);
  VFX_pane_copy(logFields.inventoryPicture->frame(), 0, 0, art->frame(), 0, 0, -1);
  picture->copyTo(art->frame(), 3, 2, 1);
  LogWarrior* pilot = warrior;
  aFont::writeString(guiFonts.yellowDropFont, art->frame(), 0x26, 7, reinterpret_cast<uint8_t*>(pilot->callsign), -1);
  char rank[256] = {};  // FIX (A): docs/fixes.md (InventoryBlock)
  char extra[256];
  switch (pilot->rank) {
    case 0: cLoadString(thisInstance, 0x70, rank, 0xfe); break;
    case 1: cLoadString(thisInstance, 0x71, rank, 0xfe); break;
    case 2: cLoadString(thisInstance, 0x72, rank, 0xfe); break;
    case 3: cLoadString(thisInstance, 0x73, rank, 0xfe); break;
    default: break;
  }
  cLoadString(thisInstance, 0x287, extra, 0xfe);
  std::strcat(rank, " ");
  std::strcat(rank, extra);
  aFont::writeString(guiFonts.blueDropFont, art->frame(), 0x26, 0x15, reinterpret_cast<uint8_t*>(rank), -1);
  if (logFields.currentScreen == logFields.labScreen) {
    LogMech* selected = static_cast<LogInvScreen*>(logFields.labScreen)->selectedMech;
    assigned = 1;
    if (selected != nullptr && selected->pilot < 0) assigned = 0;
  } else {
    assigned = 0;
  }
  Logistics log;
  if (assigned != 0) log.darken(0, logisticFadeTable, art);
  moveTo(0, height() * index, 0);
  art->copyTo(logFields.inventoryPort[1]->frame(), 0, height() * index, 1);
  art->destroy();
  delete art;
}

InvBlockHooks invBlockHooks;


namespace {
LogInvScreen* invScreen() { return static_cast<LogInvScreen*>(logFields.currentScreen); }
PurchaseDlg* purchaseDialog() { return static_cast<PurchaseDlg*>(logFields.lobbyScreen); }

void speak(const char* audio, int32_t packet) {
  if (invBlockHooks.playPilotSpeech != nullptr)
    invBlockHooks.playPilotSpeech(audio, packet);
  else
    soundSystem->playPilotSpeech(audio, packet);
}

enum { kPurchaseInit = 1, kSetCallback, kSetPort, kActivate, kText, kTwoButton, kClearRoutine, kOkButton, kReusableActivate };
void dialog(int32_t what, int32_t a = 0, int32_t b = 0, int32_t c = 0, const char* s1 = nullptr, const char* s2 = nullptr,
            lPort* port = nullptr) {
  if (invBlockHooks.dialog != nullptr) {
    invBlockHooks.dialog(what, a, b, c, s1, s2, port);
    return;
  }
  PurchaseDlg* purchase = static_cast<PurchaseDlg*>(logFields.lobbyScreen);
  ReusableDialog* reusable = logFields.reusableDialog;
  switch (what) {
    case kPurchaseInit: purchase->init(a, b, c, s1, s2, port); break;
    case kSetCallback: purchase->setCallback(a == 1 ? MechSellCallback : PilotSellCallback); break;
    case kSetPort: purchase->setPort(invScreen()->lport()); break;
    case kActivate: purchase->activate(); break;
    case kText: reusable->setText(s1); break;
    case kTwoButton: reusable->setTwoButton(a); break;
    case kClearRoutine: reusable->callbackRoutine = nullptr; break;
    case kOkButton: {
      lButton* button = reusable->button1;
      button->setUpPicture("bh_okay.tga");
      button->setDownPicture("bg_okay.tga");
      button->disabled = 0;
      button->draw();
      break;
    }
    case kReusableActivate: reusable->activate(); break;
    default: break;
  }
}

void deletePort(lPort* port) {
  if (port != nullptr) {
    port->destroy();
    delete port;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006d4ba0 (inline in MechInventoryBlock::handleEvent, and 0x006d6340): the drag icon, 0x20 square
void makeDragIcon(lPort* source, int32_t x, int32_t y, LogInvScreen* screen) {
  auto* icon = new DragIcon;
  logFields.dragIcon = icon;
  icon->lObject::init(x, y, 0x20, 0x20, nullptr, nullptr);
  VFX_pane_copy(source->frame(), x, y, logFields.dragIcon->lport()->frame(), 0, 0, -1);
  VFX_line_draw(logFields.dragIcon->lport()->frame(), 0, 0, 0x1f, 0, 0, 0xea);
  VFX_line_draw(logFields.dragIcon->lport()->frame(), 0, 1, 0, 0x1f, 0, 0xea);
  VFX_line_draw(logFields.dragIcon->lport()->frame(), 0, 0x1f, 0x1f, 0x1f, 0, 0xea);
  VFX_line_draw(logFields.dragIcon->lport()->frame(), 0x1f, 0, 0x1f, 0x1e, 0, 0xea);
  screen->addChild(logFields.dragIcon);
}

void dropDragIcon() {
  if (logFields.dragIcon != nullptr) delete logFields.dragIcon;
  logFields.dragIcon = nullptr;
}

bool inside(aObject* pane, const aEvent* event, int32_t trim) {
  return pane->globalX() < event->x && event->x < pane->globalX() + pane->width() - trim && pane->globalY() < event->y &&
         event->y < pane->globalY() + pane->height();
}

void showMessage(int32_t id, bool okButton) {
  char text[256];
  cLoadString(thisInstance, uint32_t(id), text, 0xfe);
  dialog(kText, 0, 0, 0, text);
  dialog(kTwoButton, 0);
  dialog(kClearRoutine);
  if (okButton) dialog(kOkButton);
  dialog(kReusableActivate);
}

// MCX.EXE 2.99.7.2601 @ 0x006d4ba0 (inline in MechInventoryBlock::handleEvent): the sell dialog
void askSellMech(LogMech* mech, MechInventoryBlock* block) {
  uint32_t id = 0x4f;
  if (mech->curTonnage >= 40.0f) id = mech->curTonnage >= 60.0f ? (mech->curTonnage >= 80.0f ? 0x52 : 0x51) : 0x50;
  char kind[256];
  char text[256];
  cLoadString(thisInstance, id, kind, 0xfe);
  crtTonFormat(text, sizeof text, "%.0f Ton %s 'Mech", double(mech->curTonnage), kind);
  mech->calcMechCost(0);
  int32_t price = mech->cost;
  if (events.MPlayer == nullptr && Solo == 0) price /= 2;
  auto* art = new lPort;
  lPort* diagram = block->diagram;
  art->init(diagram->width(), diagram->height(), 1);
  VFX_pane_wipe(art->frame(), 0x10);
  diagram->copyTo(art->frame(), 2, 0, 1);
  dialog(kPurchaseInit, 1, -price, 1, mech->name, text, art);
  dialog(kSetCallback, 1);
  dialog(kSetPort);
  dialog(kActivate);
  deletePort(art);
}

void raiseDeployed() {
  for (int32_t i = 0; i < 12; ++i)
    if (logFields.deployedMech[i][0] > -1) ++logFields.deployedMech[i][0];
}

void showLabBackdrop(LogInvScreen* screen, lPort* art, const char* name) {
  char path[256];
  std::snprintf(path, sizeof path, "%slogart\\%s", artPath, name);
  art->init(path);
  VFX_pane_copy(art->frame(), 0, 0, screen->lport()->frame(), 2, 0x18a, -1);
  art->destroy();
}

void moveToLab(LogInvScreen* screen, LogMech* mech) {
  raiseDeployed();
  auto* lab = static_cast<LogInvScreen*>(logFields.labScreen);
  lab->pane->addChild(static_cast<aObject*>(mech->repairBlock));
  if (invBlockHooks.addMechToList != nullptr) invBlockHooks.addMechToList(lab, mech);
  if (logScreenHooks.selectMech != nullptr) logScreenHooks.selectMech(lab, mech);
  (void)screen;
}
}

// MCX.EXE 2.99.7.2601 @ 0x006d4ba0 ?handleEvent@MechInventoryBlock@@UAEXPAVaEvent@@@Z
void MechInventoryBlock::handleEvent(aEvent* event) {
  InvBlockDrag& drag = invBlockDrag;
  const int32_t dragging = drag.mechDragging;
  const int32_t selling = drag.mechSelling;
  if (parent != nullptr && dragging == 0 && selling == 0 && (event->type == 8 || event->type == 9)) {
    parent->handleEvent(event);
    return;
  }
  LogInvScreen* screen = invScreen();
  if (dragging == 0 && selling == 0) {
    ScrollPane* list = screen->inventoryPane;
    if (event->y < list->globalY() || list->globalY() + list->height() < event->y) {
      screen->drawBlankInvInfoBlock(-1);
      screen->handleEvent(event);
      return;
    }
    if (drag.mechDragging == 0 && drag.mechSelling == 0 && IsShowing() == 0) return;
  }
  auto* art = new lPort;
  if (drag.mechDragging == 0 && drag.mechSelling == 0) screen->drawBlankInvInfoBlock(-1);
  art->init(0x1e, 0x1e, 1);
  if (drag.mechDragging == 0 && drag.mechSelling == 0) {
    VFX_pane_copy(logFields.inventoryPort[0]->frame(), 3, height() * index + 2, art->frame(), 0, 0, -1);
    VFX_pane_copy(art->frame(), 0, 0, screen->lport()->frame(), 9, 0x191, -1);
    char kind[0x1e];
    char text[0x54];
    cLoadString(thisInstance, 0x6e, kind, 0x1e);
    LogMech* m = mech;
    crtTonFormat(text, sizeof text, "%.0f %s", double(m->curTonnage), kind);
    aFont::writeString(guiFonts.yellowDropFont, screen->lport()->frame(), 0x53, 0x193, reinterpret_cast<uint8_t*>(text), -1);
    aFont::writeString(guiFonts.yellowDropFont, screen->lport()->frame(), 0x53, 0x19c, reinterpret_cast<uint8_t*>(m->weightClass), -1);
    aFont::writeString(guiFonts.yellowDropFont, screen->lport()->frame(), 0xa8, 0x193, reinterpret_cast<uint8_t*>(m->armorClass), -1);
    aFont::writeString(guiFonts.yellowDropFont, screen->lport()->frame(), 0xa8, 0x19c, reinterpret_cast<uint8_t*>(m->armorText), -1);
    aFont::writeString(guiFonts.yellowDropFont, screen->lport()->frame(), 0xa8, 0x1a5, reinterpret_cast<uint8_t*>(m->ammoText), -1);
    std::snprintf(text, sizeof text, "%d m/s", int32_t(m->part[0]));
    aFont::writeString(guiFonts.yellowDropFont, screen->lport()->frame(), 0x53, 0x1a5, reinterpret_cast<uint8_t*>(text), -1);
    art->destroy();
    art->init(0xc3, 0x26, 1);
    VFX_pane_wipe(art->frame(), 0xff);
    if (uint8_t* description = reinterpret_cast<uint8_t*>(m->description)) {
      description[3] = 0x39;
      application->smuti.process(description, art, 0, 0);
      art->copyTo(screen->lport()->frame(), 8, 0x1b3, 1);
    }
    if (event->type == 1 && drag.mechSelling == 0) {
      logGenHooks.playSample(0x35);
      application->showCursor(0);
      application->grab(this);
      drag.mechDragging = 1;
      drag.mechX = 2;
      drag.mechY = height() * index + 1;
      makeDragIcon(logFields.inventoryPort[0], drag.mechX, drag.mechY, screen);
      logFields.dragIcon->moveTo(event->x - 0xf, event->y - 0xf, 0);
      mech->assigned = 1;
      Logistics log;
      log.reorderMechs();
      screen->createMechInvBlock();
      screen->setUpMechInv(0, 0);
      logFields.dragIcon->ShowGUIWindow(1);
      logFields.dragIcon->setDepth(100);
    }
  }
  switch (event->type) {
    case 3:
      if (drag.mechDragging == 0) {
        drag.mechSelling = 1;
        logGenHooks.playSample(0x35);
        application->showCursor(0);
        application->grab(this);
        drag.mechX = 2;
        drag.mechY = index * height() + 1;
        makeDragIcon(logFields.inventoryPort[0], drag.mechX, drag.mechY, screen);
        logFields.dragIcon->moveTo(event->x - 0xf, event->y - 0xf, 0);
        logFields.dragIcon->ShowGUIWindow(1);
        logFields.dragIcon->setDepth(100);
      }
      break;
    case 4: {
      if (drag.mechSelling != 0 || drag.mechDragging == 0) break;
      application->showCursor(1);
      application->release();
      drag.mechDragging = 0;
      dropDragIcon();
      uint32_t sound;
      Logistics log;
      if (logFields.currentScreen == logFields.labScreen) {
        showLabBackdrop(screen, art, "lsciim.tga");
        ScrollPane* list = screen->pane;
        if (list->globalX() < event->x && event->x < list->globalX() + list->width() - 0xd && list->globalY() < event->y &&
            event->y < list->globalY() + list->height()) {
          if (logFields.vehiclesB->count + logFields.mechsB->count < 0x10) {
            logGenHooks.playSample(0x34);
            moveToLab(screen, mech);
          } else {
            logGenHooks.playSample(0x33);
            mech->assigned = 0;
            log.reorderMechs();
            screen->createMechInvBlock();
            screen->setUpMechInv(0, 1);
            showMessage(0x285, false);
          }
          break;
        }
        ScrollPane* inv = screen->inventoryPane;
        sound = inside(inv, event, 0xd) ? 0x34 : 0x33;
      } else {
        ScrollPane* list = screen->pane;
        if (inside(list, event, 0xd)) {
          logGenHooks.playSample(0x34);
          LogMech* m = mech;
          drag.globalMech = m;
          if (m->required != 0) break;
          askSellMech(m, this);
          break;
        }
        ScrollPane* inv = screen->inventoryPane;
        sound = inside(inv, event, 0xd) ? 0x34 : 0x33;
      }
      logGenHooks.playSample(sound);
      mech->assigned = 0;
      log.reorderMechs();
      screen->createMechInvBlock();
      screen->setUpMechInv(0, 1);
      break;
    }
    case 6: {
      if (application->grabbedObject() == nullptr || drag.mechDragging != 0) break;
      logGenHooks.playSample(0x34);
      drag.mechSelling = 0;
      application->showCursor(1);
      application->release();
      dropDragIcon();
      LogMech* m = mech;
      m->assigned = 1;
      Logistics log;
      log.reorderMechs();
      screen->createMechInvBlock();
      screen->setUpMechInv(0, 1);
      if (logFields.currentScreen == logFields.labScreen) {
        if (logFields.vehiclesB->count + logFields.mechsB->count < 0x10) {
          showLabBackdrop(screen, art, "lsciim.tga");
          moveToLab(screen, m);
        } else {
          logGenHooks.playSample(0x33);
          m->assigned = 0;
          log.reorderMechs();
          screen->createMechInvBlock();
          screen->setUpMechInv(0, 1);
          showMessage(0x285, true);
        }
        break;
      }
      drag.globalMech = m;
      if (m->required != 0) break;
      askSellMech(m, this);
      break;
    }
    case 7:
      if (drag.mechDragging == 0) {
        if (event->key == 0) {
          char text[256];
          cLoadString(thisInstance, logFields.currentScreen == logFields.purchaseScreen ? 0x2d : 0x31, text, 0xfe);
          logFields.ticker->setString(text);
        }
      } else {
        drag.mechX = event->x - 0xf;
        drag.mechY = event->y - 0xf;
        logFields.dragIcon->moveTo(drag.mechX, drag.mechY, 0);
      }
      break;
    default: break;
  }
  deletePort(art);
}

namespace {
void askSellPilot(LogWarrior* pilot) {
  invBlockDrag.globalPilot = pilot;
  auto* art = new lPort;
  char text[256];
  std::snprintf(text, sizeof text, "%slogart\\%s", artPath, pilot->picture);
  art->init(text);
  int32_t price = logFields.pilotCost[pilot->rank];
  if (events.MPlayer == nullptr && Solo == 0) price /= 2;
  cLoadString(thisInstance, 0x5f, text, 0xfe);
  dialog(kPurchaseInit, 3, -price, 1, pilot->callsign, text, art);
  deletePort(art);
  dialog(kSetPort);
  dialog(kSetCallback, 2);
  dialog(kActivate);
}

int32_t repairBlockMechIndex(void* repairBlock) {
  int32_t v;
  std::memcpy(&v, static_cast<uint8_t*>(repairBlock) + 0x4bc, sizeof v);
  return v;
}

void unassignPilot(PilotInventoryBlock* block, LogInvScreen* screen, aEvent* event) {
  LogWarrior* pilot = block->warrior;
  pilot->assigned = 0;
  Logistics log;
  log.shiftPilots(static_cast<InventoryBlock*>(pilot->block)->index, -1);
  log.reorderWarriors();
  screen->createPilotInvBlock();
  screen->setUpPilotInv(0, 1);
  aObject* list = screen->inventoryPane;
  logGenHooks.playSample(inside(list, event, 0xd) ? 0x34 : 0x33);
}
}

// MCX.EXE 2.99.7.2601 @ 0x006d6340 ?handleEvent@PilotInventoryBlock@@UAEXPAVaEvent@@@Z
void PilotInventoryBlock::handleEvent(aEvent* event) {
  InvBlockDrag& drag = invBlockDrag;
  if (parent != nullptr && drag.pilotDragging == 0 && drag.pilotSelling == 0 && (event->type == 8 || event->type == 9)) {
    parent->handleEvent(event);
    return;
  }
  LogInvScreen* screen = invScreen();
  if (drag.pilotDragging == 0 && drag.pilotSelling == 0) {
    ScrollPane* list = screen->inventoryPane;
    if (event->y < list->globalY() || list->globalY() + list->height() < event->y) {
      screen->drawBlankInvInfoBlock(-1);
      screen->handleEvent(event);
      return;
    }
    if (drag.pilotDragging == 0 && drag.pilotSelling == 0 && IsShowing() == 0) return;
  }
  auto* art = new lPort;
  if (drag.pilotDragging == 0 && drag.pilotSelling == 0) screen->drawBlankInvInfoBlock(-1);
  art->init(0x1e, 0x1e, 1);
  Logistics log;
  if (drag.pilotDragging == 0 && drag.pilotSelling == 0) {
    LogWarrior* pilot = warrior;
    log.drawPilotSkillBar(pilot, 3, 0x56, 0x192, 0, 0x36, height(), screen->lport());
    log.drawPilotSkillBar(pilot, 0, 0x56, 0x19b, 0, 0x36, height(), screen->lport());
    log.drawPilotSkillBar(pilot, 1, 0x56, 0x1a4, 0, 0x36, height(), screen->lport());
    log.drawPilotSkillBar(pilot, 2, 0x56, 0x1ad, 0, 0x36, height(), screen->lport());
    picture->copyTo(screen->lport()->frame(), 9, 0x196, 1);
    char rank[256];
    switch (pilot->rank) {
      case 0: cLoadString(thisInstance, 0x70, rank, 0xfe); break;
      case 1: cLoadString(thisInstance, 0x71, rank, 0xfe); break;
      case 2: cLoadString(thisInstance, 0x72, rank, 0xfe); break;
      case 3: cLoadString(thisInstance, 0x73, rank, 0xfe); break;
      default: break;
    }
    aFont::writeString(guiFonts.yellowDropFont, screen->lport()->frame(), 0x9c, 0x19a, reinterpret_cast<uint8_t*>(rank), -1);
    int32_t x = 0xf;
    for (int32_t n = 0; 0.0f < pilot->health;) {
      AG_pixel_write(screen->lport()->frame(), x, 0x192, 0xcf);
      AG_pixel_write(screen->lport()->frame(), x + 1, 0x192, 0xcf);
      AG_pixel_write(screen->lport()->frame(), x + 1, 0x193, 0xee);
      AG_pixel_write(screen->lport()->frame(), x, 0x193, 0xcf);
      x += 3;
      ++n;
      if (!(float(n) < pilot->health)) break;
    }
    art->destroy();
    art->init(0xc3, 0x22, 1);
    VFX_pane_wipe(art->frame(), 0xff);
    if (auto* description = reinterpret_cast<uint8_t*>(pilot->description)) {
      description[3] = 0x39;
      application->smuti.process(description, art, 0, 0);
      art->copyTo(screen->lport()->frame(), 7, 0x1b8, 1);
    }
  }
  switch (event->type) {
    case 1:
      if (assigned != 0) return;
      if (drag.pilotSelling != 0) return;
      speak(warrior->audio, 10);
      application->showCursor(0);
      application->grab(this);
      drag.pilotY = index * height() + 1;
      drag.pilotDragging = 1;
      drag.pilotX = 2;
      makeDragIcon(logFields.inventoryPort[1], drag.pilotX, drag.pilotY, screen);
      logFields.dragIcon->moveTo(event->x - 0xf, event->y - 0xf, 0);
      warrior->assigned = 1;
      log.reorderWarriors();
      log.shiftPilots(static_cast<InventoryBlock*>(warrior->block)->index, 1);
      screen->createPilotInvBlock();
      screen->setUpPilotInv(0, 0);
      logFields.dragIcon->ShowGUIWindow(1);
      logFields.dragIcon->setDepth(100);
      break;
    case 3:
      if (assigned != 0) return;
      if (drag.pilotDragging != 0) return;
      drag.pilotSelling = 1;
      speak(warrior->audio, 10);
      application->showCursor(0);
      application->grab(this);
      drag.pilotY = index * height() + 1;
      drag.pilotX = 2;
      makeDragIcon(logFields.inventoryPort[1], drag.pilotX, drag.pilotY, screen);
      logFields.dragIcon->moveTo(event->x - 0xf, event->y - 0xf, 0);
      logFields.dragIcon->ShowGUIWindow(1);
      logFields.dragIcon->setDepth(100);
      break;
    case 4: {
      if (drag.pilotSelling != 0 || application->grabbedObject() == nullptr) break;
      application->showCursor(1);
      application->release();
      drag.pilotDragging = 0;
      dropDragIcon();
      showLabBackdrop(screen, art, "lsciip.tga");
      ScrollPane* list = screen->pane;
      if (inside(list, event, 0xd)) {
        if (logFields.currentScreen == logFields.purchaseScreen) {
          askSellPilot(warrior);
          break;
        }
        int32_t offset = (event->y - list->globalY()) + list->getScrollOffset();
        int32_t mechIndex = offset / 0x70;
        LogMech* target = nullptr;
        if (mechIndex < list->numberOfChildren() && mechIndex < logFields.mechsB->getMechCount() &&
            (logFields.mechsB->getMechInfo(mechIndex, &target), static_cast<LogInvScreen*>(logFields.labScreen)->selectedMech == target)) {
          LogWarrior* pilot = warrior;
          InventoryBlock* pilotBlock = pilot->block;
          static_cast<PilotInventoryBlock*>(pilotBlock)->mech = target;
          int32_t pilotIndex = pilotBlock->index;
          log.setPilot(mechIndex, pilotIndex);
          if (invBlockHooks.drawBR != nullptr) invBlockHooks.drawBR(target->repairBlock, nullptr);
          log.setPilot(mechIndex, pilotIndex);
          screen->createPilotInvBlock();
          screen->setUpPilotInv(0, 1);
          speak(pilot->audio, 2);
          break;
        }
      }
      unassignPilot(this, screen, event);
      break;
    }
    case 6: {
      if (drag.pilotDragging != 0) break;
      drag.pilotSelling = drag.pilotDragging;
      if (application->grabbedObject() == nullptr) break;
      application->showCursor(1);
      application->release();
      dropDragIcon();
      LogWarrior* pilot = warrior;
      pilot->assigned = 1;
      log.reorderWarriors();
      log.shiftPilots(static_cast<InventoryBlock*>(pilot->block)->index, 1);
      screen->createPilotInvBlock();
      screen->setUpPilotInv(0, 1);
      showLabBackdrop(screen, art, "lsciip.tga");
      if (logFields.currentScreen == logFields.purchaseScreen) {
        askSellPilot(pilot);
        break;
      }
      LogMech* target = static_cast<LogInvScreen*>(logFields.labScreen)->selectedMech;
      if (target != nullptr) {
        InventoryBlock* pilotBlock = pilot->block;
        static_cast<PilotInventoryBlock*>(pilotBlock)->mech = target;
        int32_t pilotIndex = pilotBlock->index;
        log.setPilot(repairBlockMechIndex(target->repairBlock), pilotIndex);
        void* repairBlock = target->repairBlock;
        if (invBlockHooks.drawBR != nullptr) invBlockHooks.drawBR(repairBlock, nullptr);
        log.setPilot(repairBlockMechIndex(repairBlock), pilotIndex);
        screen->createPilotInvBlock();
        screen->setUpPilotInv(0, 1);
        speak(pilot->audio, 2);
        break;
      }
      unassignPilot(this, screen, event);
      break;
    }
    case 7:
      if (drag.pilotDragging == 0) {
        if (event->key == 0) {
          char text[256];
          cLoadString(thisInstance, logFields.currentScreen == logFields.purchaseScreen ? 0x2e : 0x33, text, 0xfe);
          logFields.ticker->setString(text);
        }
      } else {
        drag.pilotX = event->x - 0xf;
        drag.pilotY = event->y - 0xf;
        logFields.dragIcon->moveTo(drag.pilotX, drag.pilotY, 0);
      }
      break;
    default: break;
  }
  deletePort(art);
}

// MCX.EXE 2.99.7.2601 @ 0x006d4150 ?MechSellCallback@@YAXHJ@Z
void MechSellCallback(int32_t sold, int32_t) {
  Logistics log;
  LogInvScreen* screen = logFields.purchaseScreen;
  if (sold != 0) {
    for (LogInventoryItem* item = invBlockDrag.globalMech->inventory->head; item != nullptr; item = item->next) {
      const uint8_t id = item->masterId;
      const int32_t form = MasterComponentList[id].form;
      if (form == 2 || form == 7 || form == 8 || form == 9 || form == 0x10 || form == 0x11 || form == 0x12) {
        for (LogInventoryStat* stat = item->stats; stat != nullptr; stat = stat->next) {
          if (stat->hit != 0) continue;
          InventoryList* own = logFields.inventory;
          LogInventoryItem* have = own->getItemInfo(own->getIndexFromMasterID(id));
          if (have == nullptr) {
            LogInventoryStat* made = own->createStat(id, 0, 0, 1, 0, 0, 0xff);
            own->addItem(id, made, -1);
            have = own->getItemInfo(own->getIndexFromMasterID(id));
            have->inventory = new CompInventoryBlock;
            if (inventoryHooks.initInventoryBlock != nullptr) inventoryHooks.initInventoryBlock(have->inventory, have);
            have->inventory->index = logFields.inventory->count - 1;
          }
          ++have->count;
        }
      }
    }
    screen->createCompInvBlock();
    const int32_t at = logFields.mechsB->getMechIndex(invBlockDrag.globalMech);
    logFields.mechsB->removeMech(uint8_t(at));
    log.reorderMechs();
    ResourcePoints -= purchaseDialog()->price;
    return;
  }
  invBlockDrag.globalMech->assigned = 0;
  log.reorderMechs();
  screen->createMechInvBlock();
  screen->setUpMechInv(0, 1);
}

// MCX.EXE 2.99.7.2601 @ 0x006d4440 ?PilotSellCallback@@YAXHJ@Z
void PilotSellCallback(int32_t sold, int32_t) {
  Logistics log;
  LogWarrior* pilot = invBlockDrag.globalPilot;
  if (sold != 0) {
    const int32_t at = static_cast<InventoryBlock*>(pilot->block)->index;
    speak(pilot->audio, 2);
    pilot = invBlockDrag.globalPilot;
    pilot->sold = 1;
    if (invBlockHooks.setPilotStatus != nullptr) invBlockHooks.setPilotStatus(logFields.purchasePilots, pilot->descIndex, 3);
    logFields.warriorsB->removeWarrior(uint8_t(pilot->id));
    log.shiftPilots(at, -1);
    log.reorderWarriors();
    ResourcePoints -= purchaseDialog()->price;
    return;
  }
  pilot->assigned = 0;
  log.shiftPilots(static_cast<InventoryBlock*>(pilot->block)->index, -1);
  log.reorderWarriors();
  logFields.purchaseScreen->createPilotInvBlock();
  logFields.purchaseScreen->setUpPilotInv(0, 1);
}

InventoryBlock* newMechInventoryBlock(LogMech* mech) {
  auto* block = new MechInventoryBlock;
  block->init(mech);
  return block;
}

InventoryBlock* newPilotInventoryBlock(LogWarrior* warrior) {
  auto* block = new PilotInventoryBlock;
  block->init(warrior);
  return block;
}
