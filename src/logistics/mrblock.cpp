#include "logistics/mrblock.h"

#include <cstdio>
#include <cstring>

#include "Object/cmponent.h"
#include "Vfx/vfx.h"
#include "crt/ftol.h"
#include "gui/afont.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "logistics/invblock.h"
#include "logistics/loggen.h"
#include "main.h"
#include "mission/scenario.h"
#include "logistics/logbri.h"
#include "logistics/loggen.h"

BriefingBoxHooks briefingBoxHooks;
MechRepairHooks mechRepairHooks;
MechRepairBlock* globalMechPurchaseBlock = nullptr;

// MCX.EXE 2.99.7.2601 @ 0x0071e6c0 ?init@BriefingBox@@QAEXPAVLogMech@@PAVLogVehicle@@@Z
void BriefingBox::init(LogMech* newMech, LogVehicle* newVehicle) {
  mech = newMech;
  vehicle = newVehicle;
  lObject::init(0xd3, 0x16f, 0x1ab, 0x6f, nullptr, logFields.labScreen->lport());
  if (newMech == nullptr) {
    pane = nullptr;
    return;
  }
  auto* scroll = new ScrollPane;
  pane = scroll;
  scroll->init(0x62, 0x58, 0x143, 0x11, static_cast<const char*>(nullptr));
  if (briefingBoxHooks.setInventory != nullptr) briefingBoxHooks.setInventory(newMech->repairBlock, scroll);
  addChild(scroll);
}

// MCX.EXE 2.99.7.2601 @ 0x0071e780 ?destroy@BriefingBox@@UAEXXZ
void BriefingBox::destroy() {
  if (pane != nullptr) {
    delete pane;
    pane = nullptr;
  }
  lObject::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x0071e7b0 ?drawBackground@BriefingBox@@QAEXXZ
void BriefingBox::drawBackground() {
  auto* art = new lPort;
  art->init(0x1ab, 0x6f, -1);
  if (mech == nullptr) {
    if (briefingBoxHooks.vehicleDrawBackground != nullptr)
      briefingBoxHooks.vehicleDrawBackground(vehicle->repairBlock, -1, art);
  } else {
    void* repair = mech->repairBlock;
    if (briefingBoxHooks.mechDrawBackground != nullptr) briefingBoxHooks.mechDrawBackground(repair, -1, art);
    else static_cast<MechRepairBlock*>(repair)->drawBackground(-1, art);
    ScrollPane* scroll = pane;
    if (briefingBoxHooks.setInventory != nullptr) briefingBoxHooks.setInventory(repair, scroll);
    auto* view = new lPort;
    view->init(0x62, 0x58, -1);
    VFX_pane_copy(scroll->fullPort->frame(), 0, crt_ftol(double(scroll->scrollPos) * double(scroll->scale)), view->frame(), 0,
                  0, -1);
    VFX_pane_copy(view->frame(), 0, 0, art->frame(), 0x143, 0x11, -1);
    VFX_pane_copy(scroll->barPort->frame(), 0, 0, art->frame(), scroll->width() + 0x136, 0x11, -1);
    const int32_t bar = crt_ftol(double(mech->weaponTonnage) / double(mech->freeTonnage) * 55.0);
    PANE* frame = art->frame();
    VFX_line_draw(frame, 0x16d, 9, 0x1a1, 9, 0, 0xed);
    VFX_line_draw(art->frame(), 0x16c, 10, 0x1a1, 10, 0, 0xce);
    VFX_line_draw(art->frame(), 0x16c, 11, 0x1a1, 11, 0, 0xce);
    VFX_line_draw(art->frame(), 0x16d, 12, 0x1a1, 12, 0, 0xae);
    VFX_line_draw(art->frame(), 0x1a2, 10, 0x1a2, 11, 0, 0xae);
    if (bar != 0) {
      const int32_t end = bar + 0x16c;
      VFX_line_draw(art->frame(), 0x16d, 9, end, 9, 0, 0xe3);
      VFX_line_draw(art->frame(), 0x16c, 10, 0x16c, 11, 0, 0xe3);
      VFX_line_draw(art->frame(), 0x16d, 12, end, 12, 0, 0xe5);
      VFX_line_draw(art->frame(), end + 1, 10, end + 1, 11, 0, 0xe5);
      VFX_line_draw(art->frame(), 0x16d, 10, end, 10, 0, 0xe4);
      VFX_line_draw(art->frame(), 0x16d, 11, end, 11, 0, 0xe4);
      VFX_line_draw(art->frame(), end + 2, 10, end + 2, 11, 0, 0x10);
      VFX_pixel_write(art->frame(), end + 1, 9, 0x10);
      VFX_pixel_write(art->frame(), end + 1, 0xc, 0x10);
    }
    delete view;
  }
  Logistics log;
  log.darken(0, logisticFadeTable, art);
  VFX_pane_copy(art->frame(), 0, 0, logFields.briefingScreen->lport()->frame(), 0xd3, 0x16f, -1);
  delete art;
}

// MCX.EXE 2.99.7.2601 @ 0x0071eba0 ?drawVehicleBackground@BriefingBox@@QAEXXZ (never called; preserved)
void BriefingBox::drawVehicleBackground() {}

// MCX.EXE 2.99.7.2601 @ 0x0071ebb0 ?display@BriefingBox@@UAEXXZ
void BriefingBox::display() {}

// MCX.EXE 2.99.7.2601 @ 0x0071ebc0 ?handleEvent@BriefingBox@@UAEXPAVaEvent@@@Z
void BriefingBox::handleEvent(aEvent* event) {
  aObject* first = child(0);
  if (parent != nullptr && (event->type == 8 || event->type == 9)) {
    parent->handleEvent(event);
    return;
  }
  if (first != nullptr) first->handleEvent(event);
}

// MCX.EXE 2.99.7.2601 @ 0x0071ec10 ?draw@BriefingBox@@UAEXXZ
void BriefingBox::draw() {
  if (mech == nullptr) return;
  auto* view = new lPort;
  view->init(0x62, 0x58, -1);
  ScrollPane* scroll = pane;
  VFX_pane_copy(scroll->fullPort->frame(), 0, crt_ftol(double(scroll->scrollPos) * double(scroll->scale)), view->frame(), 0, 0,
                -1);
  VFX_pane_copy(scroll->barPort->frame(), 0, 0, view->frame(), scroll->width() - 0xd, 0, -1);
  Logistics log;
  log.darken(0, logisticFadeTable, view);
  VFX_pane_copy(view->frame(), 0, 0, logFields.briefingScreen->lport()->frame(), 0x216, 0x180, -1);
  delete view;
}

namespace {
uint8_t partByte(const LogMech* m, int32_t offset) { return m->part[offset - 0xc8]; }

LogInvScreen* labScreen() { return static_cast<LogInvScreen*>(logFields.labScreen); }

lPort* newPort() { return new lPort; }

void freePort(lPort* port) { delete port; }

int32_t damageCode(int32_t current, int32_t maximum) {
  // FIX (A): docs/fixes.md (MechRepairBlock)
  const int32_t percent = maximum == 0 ? 0 : current * 100 / maximum;
  if (percent > 0x32) return percent <= 0x4b ? 2 : 1;
  if (percent > 0x19) return 3;
  return percent != 0 ? 4 : 0;
}

void line(lPort* port, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color) {
  VFX_line_draw(port->frame(), x0, y0, x1, y1, 0, color);
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00715f20 ?init@MechRepairBlock@@QAEXPAVLogMech@@@Z
void MechRepairBlock::init(LogMech* newMech) {
  mech = newMech;
  std::memset(field4cc, 0, sizeof field4cc);
  lPort* display = nullptr;
  labScreen()->pane->getDisplayPort(display);
  lObject::init(0, 0, 0x19a, 0x70, nullptr, display);
  nameIndex = mech->nameIndex;
  auto* scroll = new ScrollPane;
  pane = scroll;
  scroll->init(0x62, 0x58, 0x135, 0x11, static_cast<const char*>(nullptr));
  addChild(scroll);
  char path[0x104];
  field4f8 = -1;
  std::snprintf(path, sizeof path, "%slogart\\lsrupm05.tga", artPath);
  spare = newPort();
  spare->init(path);
  int32_t sum = 0;
  for (int32_t at = 0; at < 0x16; at += 2) {
    sum += partByte(mech, 0xc9 + at);
    internalCur[at / 2] = partByte(mech, 0xca + at);
  }
  internalScale = float(61.0 / double(sum));
  sum = 0;
  for (int32_t at = 0; at < 0x10; at += 2) {
    sum += partByte(mech, 0x100 + at);
    armorCur[at / 2] = partByte(mech, 0x101 + at);
  }
  armorScale = float(61.0 / double(sum));
  if (mechRepairHooks.setEngineSlider != nullptr) mechRepairHooks.setEngineSlider(this, -1);
  if (mechRepairHooks.setArmorSlider != nullptr) mechRepairHooks.setArmorSlider(this, -1);
  if (mechRepairHooks.setInternalSlider != nullptr) mechRepairHooks.setInternalSlider(this, -1);
  LogInventoryItem* item = mech->inventory->head;
  // FIX (A): docs/fixes.md (MechRepairBlock)
  while (item != nullptr && MasterComponentList[item->masterId].form != 4) item = item->next;
  engineStats = item != nullptr ? item->stats : nullptr;
  field53c = field508;
  field574 = field540;
  field57c = field578;
}

// MCX.EXE 2.99.7.2601 @ 0x007191b0 ?drawBackground@MechRepairBlock@@QAEXJPAVlPort@@@Z
void MechRepairBlock::drawBackground(int32_t atRow, lPort* port) {
  lPort* art = newPort();
  int32_t standalone = 0;
  lPort* work = newPort();
  lportValue = work;
  char text[0x50] = {};
  int32_t rowForCopy = 0;
  if (atRow < 0) {
    std::snprintf(text, sizeof text, "%slogart\\lsbbkm00.tga", artPath);
    work->init(text);
    rowForCopy = 0;
    standalone = 1;
  } else {
    lPort* backdrop = logFields.unnamedPorts[P10e8];
    work->init(backdrop->width(), backdrop->height(), -1);
    backdrop->copyTo(work->frame(), 0, 0, -1);
    rowForCopy = atRow;
  }
  LogMech* m = mech;
  switch (m->nameVariant) {
    case 0: std::snprintf(text, sizeof text, "%slogart\\lscflma%02d.tga", artPath, m->nameIndex); break;
    case 1: std::snprintf(text, sizeof text, "%slogart\\lscflmw%02d.tga", artPath, m->nameIndex); break;
    case 2: std::snprintf(text, sizeof text, "%slogart\\lscflmj%02d.tga", artPath, m->nameIndex); break;
    default: break;
  }
  art->init(text);
  art->copyTo(work->frame(), 5, 4, -1);
  art->destroy();
  std::snprintf(text, sizeof text, "%slogart\\lscdsm%02d.tga", artPath, m->nameIndex);
  art->init(text);
  art->copyTo(work->frame(), standalone != 0 ? 0xdc : 0xd6, 8, -1);
  freePort(art);
  char format[0x100];
  char label[0x100];
  cLoadString(thisInstance, 0x4e, format, 0xfe);
  crtTonFormat(label, sizeof label, format, double(m->curTonnage), m->weightClass);
  aFont::writeString(guiFonts.blueDropFont, work->frame(), 6, 0x12, reinterpret_cast<uint8_t*>(label), -1);
  LogInvScreen* lab = labScreen();
  if (logFields.currentScreen == lab && lab->selectedMech == m) {
    line(work, 1, 0, width() + 1, 0, 0xf2);
    line(work, 1, 0, 1, height() - 2, 0xf2);
    line(work, 1, height() - 2, width() + 1, height() - 2, 0xf2);
    line(work, width() + 1, 0, width() + 1, height() - 2, 0xf2);
  }
  lPort* target = port;
  lPort* finished = work;
  if (atRow >= 0) {
    labScreen()->pane->getDisplayPort(target);
  }
  VFX_pane_copy(finished->frame(), 0, 0, target->frame(), 0, height() * rowForCopy, -1);
  freePort(finished);
  lportValue = nullptr;
  if (m->pilot >= 0 || m->warrior != nullptr) {
    if (logisticsHooks.setPilotStats != nullptr) logisticsHooks.setPilotStats(this, port);
    if (logisticsHooks.setPilotHealth != nullptr) logisticsHooks.setPilotHealth(this, port);
  }
  drawButtons(port);
  drawDamageDiagram(port);
  drawBR(port);
  drawArmorSlider(port);
  drawInternalSlider(port);
  drawEngineSlider(port);
  if (port == nullptr) {
    if (invBlockHooks.setInventory != nullptr) invBlockHooks.setInventory(this, nullptr);
    drawInventory(nullptr);
    if (labScreen()->selectedMech != mech) {
      Logistics log;
      log.darken(atRow, logisticFadeTable, nullptr);
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00719630 ?drawButtons@MechRepairBlock@@QAEXPAVlPort@@@Z
void MechRepairBlock::drawButtons(lPort* port) {
  int32_t rowIndex = 0;
  int32_t standalone = 0;
  if (port == nullptr) {
    labScreen()->pane->getDisplayPort(port);
    rowIndex = row;
  } else {
    standalone = 1;
  }
  lPort* work = newPort();
  lportValue = work;
  work->init(width(), height(), -1);
  VFX_pane_wipe(work->frame(), 0xff);
  LogMech* m = mech;
  hurt = 0;
  LogInventoryItem* item = m->inventory->head;
  if (standalone == 0) {
    while (item != nullptr) {
      if (hurt != 0) break;
      const int32_t form = MasterComponentList[item->masterId].form;
      if (form == 2 || form == 7 || form == 8 || form == 9 || form == 0x10 || form == 0x11 || form == 0x12) {
        for (LogInventoryStat* stat = item->stats; stat != nullptr; stat = stat->next) {
          if (stat->hit != 0) {
            hurt = 1;
            break;
          }
        }
      }
      item = item->next;
    }
  }
  if (hurt != 0) {
    logFields.unnamedPorts[P110c]->copyTo(work->frame(), 0xea, 3, -1);
  } else {
    logFields.unnamedPorts[P1118]->copyTo(work->frame(), standalone != 0 ? 0xf8 : 0xea, 3, -1);
  }
  refit = 0;
  if (standalone == 0) {
    // FIX (A): docs/fixes.md (MechRepairBlock)
    if (engineStats != nullptr && engineStats->hit != 0) {
      refit = 1;
    } else {
      int32_t odd = 0;
      int32_t even = 0;
      for (int32_t at = 0x101; at <= 0x10f; at += 2) odd += partByte(m, at);
      for (int32_t at = 0x100; at <= 0x10e; at += 2) even += partByte(m, at);
      if (odd != even) {
        refit = 1;
      } else {
        int32_t evenInternal = 0;
        int32_t oddInternal = 0;
        for (int32_t at = 0xca; at <= 0xde; at += 2) evenInternal += partByte(m, at);
        for (int32_t at = 0xc9; at <= 0xdd; at += 2) oddInternal += partByte(m, at);
        if (evenInternal != oddInternal) refit = 1;
      }
    }
  }
  if (refit != 0) {
    logFields.unnamedPorts[P1114]->copyTo(work->frame(), 0xea, 0x17, -1);
  } else {
    logFields.unnamedPorts[P111c]->copyTo(work->frame(), standalone != 0 ? 0xf8 : 0xea, 0x17, -1);
  }
  lPort* finished = lportValue;
  finished->copyTo(port->frame(), 0, height() * rowIndex, -1);
  freePort(finished);
  lportValue = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00719a50 ?drawDamageDiagram@MechRepairBlock@@QAEXPAVlPort@@@Z
void MechRepairBlock::drawDamageDiagram(lPort* port) {
  int32_t rowIndex = 0;
  int32_t atX;
  if (port == nullptr) {
    labScreen()->pane->getDisplayPort(port);
    atX = 0x88;
    rowIndex = row;
  } else {
    atX = 0x8e;
  }
  lPort* backdrop = newPort();
  backdrop->init(0x4b, 0x64, -1);
  VFX_pane_wipe(backdrop->frame(), 0x10);
  backdrop->copyTo(port->frame(), atX, rowIndex * 0x70 + 8, -1);
  freePort(backdrop);
  LogMech* m = mech;
  int32_t code[8];
  for (int32_t i = 0; i < 8; ++i) code[i] = damageCode(partByte(m, 0x101 + 2 * i), partByte(m, 0x100 + 2 * i));
  for (int32_t category = 0; category < 5; ++category) {
    VFX_shape_lookaside(logFields.lookasideArmor[(category + 4) % 5]);
    for (int32_t i = 0; i < 8; ++i) {
      if (code[i] == category)
        VFX_shape_translate_draw(port->frame(), static_cast<const uint8_t*>(logFields.shapes510[m->nameIndex]), i + 0xb, atX,
                                 height() * rowIndex + 8);
    }
  }
  for (int32_t i = 0; i < 8; ++i) code[i] = damageCode(partByte(m, 0xca + 2 * i), partByte(m, 0xc9 + 2 * i));
  for (int32_t category = 0; category < 5; ++category) {
    VFX_shape_lookaside(logFields.lookasideInternal[(category + 4) % 5]);
    for (int32_t i = 0; i < 8; ++i) {
      if (code[i] == category)
        VFX_shape_translate_draw(port->frame(), static_cast<const uint8_t*>(logFields.shapes510[m->nameIndex]), i, atX,
                                 height() * rowIndex + 8);
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00719db0 ?drawBR@MechRepairBlock@@QAEXPAVlPort@@@Z
void MechRepairBlock::drawBR(lPort* port) {
  mech->calcBR();
  int32_t rowIndex = 0;
  if (port == nullptr) {
    labScreen()->pane->getDisplayPort(port);
    rowIndex = row;
  }
  lPort* work = newPort();
  lportValue = work;
  work->init(width(), height(), -1);
  VFX_pane_wipe(work->frame(), 0xff);
  LogMech* m = mech;
  double rating = double(m->br);
  if (!(rating <= 18010.0)) rating = 18010.0;
  const int32_t capped = crt_ftol(rating);
  const int32_t bar = crt_ftol(double(capped) * 5.55247084952804e-05 * 80.0);
  lPort* art = newPort();
  char path[0x110];
  std::snprintf(path, sizeof path, "%slogart\\lsrupm09.tga", artPath);
  art->init(path);
  art->copyTo(work->frame(), 0x72, 5, 0);
  freePort(art);
  line(work, 0x74, 0x58, 0x78, 0x58, 0xe5);
  const int32_t top = 0x57 - bar;
  line(work, 0x74, top, 0x78, top, 0xe3);
  int32_t bottom = 0x58 - bar;
  line(work, 0x73, 0x57, 0x73, bottom, 0xe3);
  line(work, 0x79, 0x57, 0x79, bottom, 0xe5);
  for (int32_t x = 0x74; x <= 0x78; ++x) line(work, x, 0x57, x, bottom, 0xe4);
  line(work, 0x74, 0x56 - bar, 0x78, 0x56 - bar, 0x10);
  VFX_pixel_write(work->frame(), 0x73, top, 0x10);
  VFX_pixel_write(work->frame(), 0x79, top, 0x10);
  const int32_t modifier = m->pilotModifier;
  if (modifier != 0) {
    if (modifier > 0) {
      const double base = double(modifier + capped) <= 18010.0 ? double(modifier) : 18010.0 - double(capped);
      const int32_t clipped = crt_ftol(base);
      const int32_t grown = crt_ftol(double(clipped) * 5.55247084952804e-05 * 80.0);
      bottom = 0x58 - grown - bar;
      if (bottom < 7) bottom = 0x52 - bar;
      if (bottom != 0) {
        line(work, 0x73, top, 0x73, bottom, 0xec);
        for (int32_t x = 0x74; x <= 0x78; ++x) line(work, x, top, x, bottom, 0xc);
        line(work, 0x79, top, 0x79, bottom, 0x54);
        --bottom;
        line(work, 0x74, bottom, 0x78, bottom, 0xec);
      }
    } else {
      int32_t shrunk = ~crt_ftol(double(modifier) * 5.55247084952804e-05 * 80.0);
      if (shrunk > bar) shrunk = bar;
      if (shrunk != 0) {
        line(work, 0x74, top, 0x78, top, 0xae);
        const int32_t reach = shrunk - bar + 0x58;
        line(work, 0x73, bottom, 0x73, reach, 0xae);
        for (int32_t x = 0x74; x <= 0x78; ++x) line(work, x, bottom, x, reach, 0xce);
        line(work, 0x79, bottom, 0x79, reach, 0xed);
      }
    }
  }
  lPort* finished = lportValue;
  finished->copyTo(port->frame(), 0, height() * rowIndex, -1);
  freePort(finished);
  lportValue = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0071a370 ?drawArmorSlider@MechRepairBlock@@QAEXPAVlPort@@@Z
void MechRepairBlock::drawArmorSlider(lPort* port) { drawSlider(port, 0); }

// MCX.EXE 2.99.7.2601 @ 0x0071a840 ?drawInternalSlider@MechRepairBlock@@QAEXPAVlPort@@@Z
void MechRepairBlock::drawInternalSlider(lPort* port) { drawSlider(port, 1); }

// MCX.EXE 2.99.7.2601 @ 0x0071a860 ?drawEngineSlider@MechRepairBlock@@QAEXPAVlPort@@@Z
void MechRepairBlock::drawEngineSlider(lPort* port) { drawSlider(port, 2); }

// MCX.EXE 2.99.7.2601 @ 0x0071a390 ?drawSlider@MechRepairBlock@@QAEXPAVlPort@@J@Z
void MechRepairBlock::drawSlider(lPort* port, int32_t which) {
  int32_t current;
  int32_t base;
  int32_t y;
  switch (which) {
    case 0: current = field53c; base = field508; y = 0x37; break;
    case 1: current = field574; base = field540; y = 0x4c; break;
    case 2: current = field57c; base = field578; y = 0x61; break;
    default: return;  // FIX (A): docs/fixes.md (MechRepairBlock)
  }
  int32_t rowIndex = 0;
  int32_t standalone = 0;
  if (port == nullptr) {
    labScreen()->pane->getDisplayPort(port);
    rowIndex = row;
  } else {
    standalone = 1;
  }
  lPort* work = newPort();
  lportValue = work;
  work->init(width(), height(), -1);
  VFX_pane_wipe(work->frame(), 0xff);
  lPort* art = newPort();
  char path[0x118];
  std::snprintf(path, sizeof path, "%slogart\\lsrupm%d.tga", artPath, which + 0xb);
  art->init(path);
  art->copyTo(work->frame(), standalone != 0 ? 0xf8 : 0xea, y, -1);
  freePort(art);
  const int32_t off = standalone != 0 ? 0xe : 0;
  if (base > 0xec) {
    int32_t left = off + 0xec;
    int32_t reach = current + off;
    if (left < reach - 1) {
      line(work, left, y + 1, reach - 1, y + 1, 0xe3);
      for (int32_t k = 2; k <= 6; ++k) line(work, left, y + k, reach - 1, y + k, 0xe4);
      line(work, left, y + 7, reach - 1, y + 7, 0xe5);
      --left;
      line(work, left, y + 2, left, y + 6, 0xe3);
    }
    if (base > current) {
      int32_t start = reach;
      const int32_t end = off + base - 1;
      if (start < 0xec) start = 0xec;
      line(work, start, y + 1, end, y + 1, 0xec);
      for (int32_t k = 2; k <= 6; ++k) line(work, start, y + k, end, y + k, 0xc);
      line(work, start, y + 7, end, y + 7, 0x87);
      --start;
      line(work, start, y + 2, start, y + 6, 0xec);
    }
  }
  VFX_pane_copy(spare->frame(), 0, 0, work->frame(), off + base, y, -1);
  lPort* finished = lportValue;
  finished->copyTo(port->frame(), 0, height() * rowIndex, -1);
  freePort(finished);
  lportValue = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0071a8b0 ?drawInventory@MechRepairBlock@@QAEXPAVlPort@@@Z
void MechRepairBlock::drawInventory(lPort* port) {
  int32_t rowIndex = 0;
  if (port == nullptr) {
    labScreen()->pane->getDisplayPort(port);
    rowIndex = row;
  }
  if (mech->assigned != 0) {
    lPort* view = newPort();
    view->init(0x62, 0x58, -1);
    auto* scroll = static_cast<ScrollPane*>(child(0));
    VFX_pane_copy(scroll->fullPort->frame(), 0, crt_ftol(double(scroll->scrollPos) * double(scroll->scale)), view->frame(), 0, 0,
                  -1);
    VFX_pane_copy(view->frame(), 0, 0, port->frame(), 0x135, height() * rowIndex + 0x11, -1);
    VFX_pane_copy(scroll->barPort->frame(), 0, 0, port->frame(), scroll->width() + 0x128, height() * rowIndex + 0x11, -1);
    freePort(view);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00715d80 ?RefitItemCallback@@YAXXZ
void RefitItemCallback() {
  LogMech* m = globalMechPurchaseBlock->mech;
  LogInventoryItem* item = m->inventory->head;
  while (item != nullptr) {
    const int32_t form = MasterComponentList[item->masterId].form;
    LogInventoryStat* stat = nullptr;
    if (form == 2 || form == 7 || form == 8 || form == 9 || form == 0x10 || form == 0x11) stat = item->stats;
    bool finished = false;
    while (stat != nullptr) {
      if (stat->hit == 0) {
        stat = stat->next;
        continue;
      }
      const uint8_t id = item->masterId;
      const uint8_t statId = stat->id;
      const int32_t count = item->count;
      if (count == 1) item = item->next;
      const MasterComponent& entry = MasterComponentList[id];
      float tons = entry.tonnage;
      if (entry.form == 8 || entry.form == 9) {
        const uint8_t partner = reinterpret_cast<const uint8_t*>(&entry)[0x65];
        tons = float(double(MasterComponentList[partner].tonnage) + double(tons));
        m->inventory->removeItem(partner, -1);
      }
      m->weight = float(double(m->weight) - double(tons));
      m->weaponTonnage = float(double(m->weaponTonnage) - double(tons));
      m->inventory->removeItem(id, statId);
      if (item == nullptr) {
        finished = true;
        break;
      }
      stat = item->stats;
    }
    if (finished) break;
    item = item->next;
  }
  globalMechPurchaseBlock->drawBackground(globalMechPurchaseBlock->row, nullptr);
  logFields.purchaseScreen->createCompInvBlock();
  labScreen()->setUpCompInv(0, -1);
  globalMechPurchaseBlock = nullptr;
}
