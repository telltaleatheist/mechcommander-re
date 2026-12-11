#include "logistics/mrblock.h"

#include "Vfx/vfx.h"
#include "crt/ftol.h"
#include "gui/aport.h"
#include "logistics/logbri.h"
#include "logistics/loggen.h"

BriefingBoxHooks briefingBoxHooks;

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
