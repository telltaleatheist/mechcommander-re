#include "logistics/logbri.h"

#include <cstdio>

#include "Lib/aError.h"
#include "Object/cmponent.h"
#include "Vfx/vfx.h"
#include "crt/ftol.h"
#include "gui/afont.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/winput.h"
#include "logistics/logdlg.h"
#include "logistics/loggen.h"
#include "logistics/mrblock.h"
#include "logistics/ticker.h"
#include "main.h"
#include "mission/mission.h"
#include "mission/scenario.h"

BriefingHooks briefingHooks;
MechBriefDrag mechBriefDrag;

namespace {
// Windows' PtInRect 0x77a2ac: right and bottom outside. FIX (A): docs/fixes.md (InterfaceObject::handleEvent).
bool ptInRect(const GuiRect& r, int32_t x, int32_t y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }

LogMechList* mechList() { return logFields.mechsB; }
LogVehicleList* vehicleList() { return logFields.vehiclesB; }
LogWarriorList* warriorList() { return logFields.warriorsB; }

void setUpDeploy() {
  if (briefingHooks.setUpDeploy != nullptr) briefingHooks.setUpDeploy();
}
void calcTonnages() {
  if (briefingHooks.calcTonnages != nullptr) briefingHooks.calcTonnages();
}

// The dialog the refusals show (0x006de02f and 0x006de3eb on): its text, one button.
void fillDialog(char* text) {
  ReusableDialog* dialog = logFields.reusableDialog;
  dialog->setText(text);
  dialog->setTwoButton(0);
  dialog->callbackRoutine = nullptr;
  dialog->button1->setUpPicture("bh_okay.tga");
  dialog->button1->setDownPicture("bg_okay.tga");
  dialog->button1->disabled = 0;
  dialog->button1->draw();
  dialog->activate();
}

double tonnageAfter(float tonnage) { return double(curDeployTonnage) + double(tonnage); }
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006dd7c0 ?init@MechBriefBlock@@QAEXPAVLogMech@@PAVlObject@@JJ@Z
void MechBriefBlock::init(LogMech* newMech, lObject* owner, int32_t atX, int32_t atY) {
  lObject::init(atX, atY, 0x34, 0x2e, nullptr, owner->lport());
  mech = newMech;
  newMech->field24c = this;
  owner->addChild(this);
  drawBackground();
}

// MCX.EXE 2.99.7.2601 @ 0x006dd810 ?init@MechBriefBlock@@QAEXPAVLogVehicle@@PAVlObject@@JJ@Z
void MechBriefBlock::init(LogVehicle* newVehicle, lObject* owner, int32_t atX, int32_t atY) {
  lObject::init(atX, atY, 0x34, 0x2e, nullptr, owner->lport());
  vehicle = newVehicle;
  newVehicle->field0c8 = this;
  owner->addChild(this);
  drawBackground();
}

// MCX.EXE 2.99.7.2601 @ 0x006dd860 ?destroy@MechBriefBlock@@UAEXXZ
void MechBriefBlock::destroy() {
  mech = nullptr;
  vehicle = nullptr;
  lObject::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006deb90 ?drawBackground@MechBriefBlock@@QAEXXZ
void MechBriefBlock::drawBackground() {
  auto* art = new lPort;
  char text[0x100];
  Logistics log;
  if (mech == nullptr) {
    std::snprintf(text, sizeof text, "%slogart\\lscupv00.tga", artPath);
    art->init(text);
    std::snprintf(text, sizeof text, "%s", vehicle->name);
    const int32_t textWidth = guiFonts.greenFont->width(reinterpret_cast<uint8_t*>(text));
    aFont::writeString(guiFonts.greenFont, art->frame(), (width() - textWidth) / 2, 3, reinterpret_cast<uint8_t*>(text), -1);
    auto* body = new lPort;
    body->init(art->width(), art->height(), -1);
    VFX_pane_wipe(body->frame(), 0xff);
    for (int32_t location = 0; location < 5; ++location) log.drawVehicleBodyLoc(vehicle, location, body, 0xd, 0xe);
    body->copyTo(art->frame(), 0, 0, -1);
    delete body;
  } else {
    std::snprintf(text, sizeof text, "%slogart\\lscupm00.tga", artPath);
    art->init(text);
    LogWarrior* pilot = nullptr;
    if (mech->field84 == 0)
      pilot = mech->warrior;
    else
      warriorList()->getWarriorInfo(mech->pilot, pilot);
    // FIX (A): docs/fixes.md (MechBriefBlock): no warrior at all (the original reads address 0x1c).
    std::snprintf(text, sizeof text, "%s", pilot != nullptr ? pilot->callsign : "");
    const int32_t textWidth = guiFonts.greenFont->width(reinterpret_cast<uint8_t*>(text));
    aFont::writeString(guiFonts.greenFont, art->frame(), (width() - textWidth) / 2, 3, reinterpret_cast<uint8_t*>(text), -1);
    auto* body = new lPort;
    body->init(0x19, 0x1e, -1);
    VFX_pane_wipe(body->frame(), 0x10);
    for (int32_t location = 0; location < 8; ++location) log.drawMechBodyLoc(mech, location, body, 0, 0);
    body->copyTo(art->frame(), 2, 0xe, -1);
    if (pilot == nullptr)
      std::snprintf(text, sizeof text, "%spilot%02d.tga", artPath, mech->pilot);
    else
      std::snprintf(text, sizeof text, "%s%s", artPath, pilot->picture);
    auto* face = new lPort;
    face->init(text);
    face->copyTo(art->frame(), 0x1c, 0xe, -1);
    delete body;
    delete face;
    VFX_line_draw(art->frame(), 3, 0xb, 0x19, 0xb, 0, 0x12);
    VFX_line_draw(art->frame(), 3, 0xc, 0x19, 0xc, 0, 0x12);
    if (!(mech->condition == 0.0f) && mech->condition == mech->condition) {
      int32_t color;
      if (mech->condition < 0.5) {
        color = 0xf2;
        if (mech->condition <= 0.2) color = 0xef;
      } else {
        color = 0xb;
      }
      const int32_t end = crt_ftol(double(mech->condition) * 23.0) + 3;
      VFX_line_draw(art->frame(), 3, 0xb, end, 0xb, 0, color);
      VFX_line_draw(art->frame(), 3, 0xc, end, 0xc, 0, color);
    }
    if (pilot != nullptr && pilot->health < 6.0f) {
      VFX_line_draw(art->frame(), crt_ftol(double(pilot->health) * 3.0 + 31.0), 0xb, 0x2f, 0xb, 0, 0x10);
      VFX_line_draw(art->frame(), crt_ftol(double(pilot->health) * 3.0 + 31.0), 0xc, 0x2f, 0xc, 0, 0x10);
    }
  }
  if (events.MPlayer != nullptr) {
    const int32_t index = mech == nullptr ? vehicleList()->getVehicleIndex(vehicle) : mechList()->getMechIndex(mech);
    if (index < 0) log.darken(0, logisticFadeTable, art);
  }
  aObject* owner = parent;
  if (owner != nullptr) {
    if (static_cast<void*>(owner) == static_cast<void*>(logFields.briefingScreen)) {
      VFX_line_draw(art->frame(), 0, 0, width() - 1, 0, 0, 0x32);
      VFX_line_draw(art->frame(), 0, 1, 0, height() - 2, 0, 0x32);
      VFX_line_draw(art->frame(), 0, height() - 1, width() - 1, height() - 1, 0, 0x15);
      VFX_line_draw(art->frame(), width() - 1, 0, width() - 1, height() - 2, 0, 0x15);
    }
    art->copyTo(static_cast<lObject*>(owner)->lport()->frame(), x(), y(), -1);
  }
  delete art;
}

// MCX.EXE 2.99.7.2601 @ 0x006dd880 ?handleEvent@MechBriefBlock@@UAEXPAVaEvent@@@Z
void MechBriefBlock::handleEvent(aEvent* event) {
  MechBriefDrag& drag = mechBriefDrag;
  char text[0x100];
  if (drag.dragging == 0 && drag.pressed == 0) {
    if (event->x < globalX()) return;
    if (globalX() + 1 + width() < event->x) return;
    if (event->y < globalY()) return;
    if (globalY() + 1 + height() < event->y) return;
  }
  aObject* const owner = parent;
  if (owner != nullptr && drag.dragging == 0 && (event->type == 8 || event->type == 9)) {
    owner->handleEvent(event);
    return;
  }
  const int32_t type = event->type;
  const auto screen = [] { return logFields.briefingScreen; };
  const auto atScreen = [&](aObject* object) { return static_cast<void*>(object) == static_cast<void*>(screen()); };
  Logistics log;

  if (type == 4 || type == 6) {
    if (type == 6 && drag.dragging != 0) return;
    if (drag.pressed != 0 && type == 4) return;
    if (application->grabbedObject() == nullptr) {
      drag.pressed = 0;
      return;
    }
    application->release();
    drag.pressed = 0;
    drag.dragging = 0;
    if (logFields.dragIcon != nullptr) delete logFields.dragIcon;
    logFields.dragIcon = nullptr;

    int32_t row = 0, column = 0;
    int32_t dropX = 0, dropY = 0;  // FIX (A): the right button's scan reads stack the original never set
    bool placed = false;
    LogMech* const m = mech;
    LogVehicle* const v = vehicle;

    const auto finishPlacement = [&](int32_t r, int32_t c) {
      if (parent != nullptr) parent->removeChild(this);
      screen()->addChild(this);
      moveTo(screen()->slots[r * 4 + c].left, screen()->slots[r * 4 + c].top, 0);
      drawBackground();
      calcTonnages();
    };
    const auto tooHeavy = [&]() {
      cLoadString(thisInstance, 0x4c, text, 0xfe);
      fillDialog(text);
      eventHooks.playBettySample(0);
      if (briefingHooks.drawTonnageBar != nullptr) briefingHooks.drawTonnageBar();
    };
    const auto addMechTo = [&](int32_t r, int32_t c, bool setPilot) {
      if (briefingHooks.sendAddMech != nullptr) briefingHooks.sendAddMech(m, r, c);
      logGenHooks.playSample(0x34);
      logFields.deployedMech[r * 4 + c][0] = mechList()->getMechIndex(m);
      curDeployTonnage = crt_ftol(tonnageAfter(m->curTonnage));
      m->deployed = -1;
      if (setPilot) warriorList()->setDeployed(m->pilot, -1);
    };
    const auto addVehicleTo = [&](int32_t r, int32_t c, bool clearMech) {
      if (briefingHooks.sendAddVehicle != nullptr) briefingHooks.sendAddVehicle(v, r, c);
      logGenHooks.playSample(0x34);
      if (clearMech) logFields.deployedMech[r * 4 + c][0] = -1;
      logFields.deployedMech[r * 4 + c][1] = vehicleList()->getVehicleIndex(v);
      curDeployTonnage = crt_ftol(tonnageAfter(v->curTonnage));
      v->deployed = -1;
    };
    // The free slot's test (0x006de3a7): true when it took the block.
    const auto placeInFree = [&](int32_t r, int32_t c) {
      if (m != nullptr) {
        if (tonnageAfter(m->curTonnage) <= double(maxDeployTonnage) || logFields.noTonnageLimit != 0) {
          if (briefingHooks.sendAddMech != nullptr) briefingHooks.sendAddMech(m, r, c);
          logGenHooks.playSample(0x34);
          logFields.deployedMech[r * 4 + c][0] = mechList()->getMechIndex(m);
          curDeployTonnage = crt_ftol(tonnageAfter(m->curTonnage));
          m->deployed = -1;
          warriorList()->setDeployed(m->pilot, -1);
          return true;
        }
        return false;
      }
      if (tonnageAfter(v->curTonnage) <= double(maxDeployTonnage) || logFields.noTonnageLimit != 0) {
        addVehicleTo(r, c, false);
        return true;
      }
      return false;
    };

    if (type != 6) {
      dropX = event->x;
      dropY = event->y;
      row = 0;
    } else if (drag.fromSlot == 0) {
      int32_t choice = -1;
      if (winput::asyncKeyState(0x31) < 0)
        choice = 0;
      else if (winput::asyncKeyState(0x32) < 0)
        choice = 1;
      else if (winput::asyncKeyState(0x33) < 0)
        choice = 2;
      bool taken = false;
      if (choice < 0) {
        for (int32_t r = 0; r < 3 && !taken; ++r)
          for (int32_t c = 0; c < 4; ++c)
            if (logFields.deploySlot[r * 4 + c] != 0 && logFields.deployedMech[r * 4 + c][0] == -1 &&
                logFields.deployedMech[r * 4 + c][1] == -1) {
              row = r, column = c, taken = true;
              break;
            }
        if (!taken) row = 3;
      } else {
        row = choice;
      }
      if (!taken) {
        for (column = 0; column < 4; ++column) {
          if (logFields.deploySlot[row * 4 + column] == 0) break;
          if (logFields.deployedMech[row * 4 + column][0] == -1 && logFields.deployedMech[row * 4 + column][1] == -1) {
            taken = true;
            break;
          }
        }
      }
      if (taken) {
        if (placeInFree(row, column)) {
          finishPlacement(row, column);
          setUpDeploy();
          return;
        }
        tooHeavy();
        ++row;
      } else {
        row = 3;
      }
    } else {
      row = 3;
    }

    // The slots the block was dropped on (0x006de4d4): from `row` on, each row's four slots.
    for (; row < 3 && !placed; ++row) {
      for (column = 0; column < 4; ++column) {
        const int32_t slot = row * 4 + column;
        if (logFields.deploySlot[slot] == 0 || !ptInRect(screen()->slots[slot], dropX, dropY)) continue;
        auto* temp = new lPort;
        temp->init(0x34, 0x2e, -1);
        VFX_pane_wipe(temp->frame(), 0x10);
        screen()->slotPort->copyTo(temp->frame(), 0, 0, -1);
        temp->copyTo(screen()->lport()->frame(), screen()->slots[slot].left, screen()->slots[slot].top, 0);
        delete temp;
        if (logFields.deployedMech[slot][0] >= 0) {
          LogMech* old = nullptr;
          mechList()->getMechInfo(logFields.deployedMech[slot][0], &old);
          curDeployTonnage = crt_ftol(double(curDeployTonnage) - double(old->curTonnage));
          old->deployed = 0;
          if (old->field24c != nullptr) delete static_cast<MechBriefBlock*>(old->field24c);
          old->field24c = nullptr;
          logFields.deployedMech[slot][0] = -1;
          if (m != nullptr) {
            if (double(maxDeployTonnage) < tonnageAfter(m->curTonnage)) {
              tooHeavy();
              break;
            }
            addMechTo(row, column, false);
          } else {
            if (double(maxDeployTonnage) < tonnageAfter(v->curTonnage)) {
              tooHeavy();
              break;
            }
            addVehicleTo(row, column, true);
          }
          finishPlacement(row, column);
          placed = true;
          break;
        }
        if (logFields.deployedMech[slot][1] < 0) {
          if (placeInFree(row, column)) {
            finishPlacement(row, column);
            placed = true;
            break;
          }
          tooHeavy();
          break;
        }
        LogVehicle* oldVehicle = nullptr;
        vehicleList()->getVehicleInfo(logFields.deployedMech[slot][1], oldVehicle);
        curDeployTonnage = crt_ftol(double(curDeployTonnage) - double(oldVehicle->curTonnage));
        oldVehicle->deployed = 0;
        if (oldVehicle->field0c8 != nullptr) delete static_cast<MechBriefBlock*>(oldVehicle->field0c8);
        oldVehicle->field0c8 = nullptr;
        logFields.deployedMech[slot][1] = -1;
        if (m == nullptr) {
          if (tonnageAfter(v->curTonnage) <= double(maxDeployTonnage)) {
            addVehicleTo(row, column, false);
            finishPlacement(row, column);
            placed = true;
            break;
          }
          tooHeavy();
          break;
        }
        if (double(maxDeployTonnage) < tonnageAfter(m->curTonnage)) {
          tooHeavy();
          break;
        }
        if (briefingHooks.sendAddMech != nullptr) briefingHooks.sendAddMech(m, row, column);
        logGenHooks.playSample(0x34);
        logFields.deployedMech[slot][1] = -1;
        logFields.deployedMech[slot][0] = mechList()->getMechIndex(m);
        curDeployTonnage = crt_ftol(tonnageAfter(m->curTonnage));
        m->deployed = -1;
        warriorList()->setDeployed(m->pilot, -1);
        finishPlacement(row, column);
        placed = true;
        break;
      }
    }
    if (placed) {
      setUpDeploy();
      return;
    }

    uint32_t sample = 0x34;
    if (drag.fromSlot == 0) {
      ScrollPane* pane = screen()->mechPane;
      sample = 0x33;
      if (pane->globalX() < event->x && event->x < pane->globalX() + pane->width() && pane->globalY() < event->y &&
          event->y < pane->globalY() + pane->height())
        sample = 0x34;
    }
    logGenHooks.playSample(sample);
    if (mech == nullptr) {
      vehicle->deployed = 0;
    } else {
      mech->deployed = 0;
      warriorList()->setDeployed(mech->pilot, 0);
    }
    if (parent != nullptr) parent->removeChild(this);
    screen()->mechPane->addChild(this);
    setUpDeploy();
    return;
  }

  if (type == 7) {
    if (drag.dragging != 0) {
      drag.dragY = event->y - 0x17;
      drag.dragX = event->x - 0x1a;
      logFields.dragIcon->moveTo(drag.dragX, drag.dragY, 0);
      return;
    }
    if (application->grabbedObject() == nullptr && event->key == 0) {
      cLoadString(thisInstance, globalX() < 0xd1 ? 0x22 : 0x21, text, 0xfe);
      logFields.ticker->setString(text);
    }
    return;
  }

  if (type == 1) {
    if (drag.pressed != 0) return;
  } else if (type == 3) {
    if (drag.dragging != 0) return;
    drag.pressed = -1;
  } else {
    return;
  }

  BriefingBox* shown = screen()->shownBox;
  if (shown != nullptr && shown->parent != nullptr) shown->parent->removeChild(shown);
  int32_t stateFlag;
  if (mech == nullptr) {
    auto* box = static_cast<BriefingBox*>(vehicle->briefingBox);
    screen()->addChild(box);
    screen()->shownBox = box;
    box->drawBackground();
    stateFlag = vehicle->field84;
  } else {
    auto* box = static_cast<BriefingBox*>(mech->briefingBox);
    screen()->addChild(box);
    screen()->shownBox = box;
    box->drawBackground();
    stateFlag = mech->field84;
  }
  if (stateFlag == 0 || screen()->field4c8 != 0) return;

  drag.fromSlot = atScreen(owner) ? 1 : 0;
  auto* spare = new lPort;
  auto* portB = new lPort;
  spare->init(0x1ad, 0x70, -1);
  portB->init(0x72, 0x57, -1);
  VFX_pane_wipe(portB->frame(), 0x10);
  logGenHooks.playSample(0x35);
  application->grab(this);
  if (type == 1) drag.dragging = -1;
  drag.dragX = globalX();
  drag.dragY = globalY();
  auto* icon = new DragIcon;
  logFields.dragIcon = icon;
  icon->init(drag.dragX, drag.dragY, 0x34, 0x2e, nullptr, nullptr);
  int32_t scrollOffset = 0;
  if (!atScreen(owner)) scrollOffset = screen()->mechPane->getScrollOffset();
  VFX_pane_copy(static_cast<lObject*>(owner)->lport()->frame(), x(), y() + scrollOffset, logFields.dragIcon->lport()->frame(),
                0, 0, -1);
  VFX_line_draw(logFields.dragIcon->lport()->frame(), 0, 0, 0x33, 0, 0, 0xea);
  VFX_line_draw(logFields.dragIcon->lport()->frame(), 0, 1, 0, 0x2d, 0, 0xea);
  VFX_line_draw(logFields.dragIcon->lport()->frame(), 0, 0x2d, 0x33, 0x2d, 0, 0xea);
  VFX_line_draw(logFields.dragIcon->lport()->frame(), 0x33, 0, 0x33, 0x2d, 0, 0xea);
  spare->destroy();
  if (atScreen(owner)) {
    auto* temp = new lPort;
    temp->init(0x34, 0x2e, -1);
    VFX_pane_wipe(temp->frame(), 0x10);
    screen()->slotPort->copyTo(temp->frame(), 0, 0, -1);
    temp->copyTo(screen()->lport()->frame(), x(), y(), 0);
    delete temp;
  } else {
    spare->init(0x34, 0x2e, -1);
    VFX_pane_wipe(spare->frame(), 0x10);
    VFX_pane_copy(spare->frame(), 0, 0, static_cast<lObject*>(owner)->lport()->frame(), x(), y(), -1);
  }
  delete spare;
  delete portB;

  if (atScreen(owner)) {
    bool found = false;
    for (int32_t row = 0; row < 3; ++row) {
      for (int32_t column = 0; column < 4; ++column) {
        const int32_t slot = row * 4 + column;
        if (logFields.deploySlot[slot] == 0 || !ptInRect(screen()->slots[slot], event->x, event->y)) continue;
        if (mech != nullptr) {
          mech->deployed = 0;
          logFields.deployedMech[slot][0] = -1;
          curDeployTonnage = crt_ftol(double(curDeployTonnage) - double(mech->curTonnage));
          warriorList()->setDeployed(mech->pilot, 0);
        } else {
          vehicle->deployed = 0;
          logFields.deployedMech[slot][1] = -1;
          curDeployTonnage = crt_ftol(double(curDeployTonnage) - double(vehicle->curTonnage));
        }
        calcTonnages();
        if (briefingHooks.sendRemoveForce != nullptr) briefingHooks.sendRemoveForce(row, column);
        found = true;
        row = 3;
        break;
      }
    }
    Assert(found, 0, "Could not find the slot this item occupied", nullptr);
  } else if (mech != nullptr) {
    LogInventoryItem* item = mech->inventory->head;
    while (item != nullptr && MasterComponentList[item->masterId].form != 4) item = item->next;
    // FIX (A): docs/fixes.md (MechBriefBlock): a mech with no item of that form passes (the original reads address 0x38).
    const uint32_t refusal = item != nullptr && item->stats->hit != 0 ? 0x35d
                             : (mech->part[0x101 - 0xc8] == 0 || mech->part[0x103 - 0xc8] == 0 ||
                                mech->part[0x105 - 0xc8] == 0 || mech->part[0x107 - 0xc8] == 0 ||
                                mech->part[0x109 - 0xc8] == 0 || mech->part[0x10b - 0xc8] == 0 ||
                                mech->part[0x10d - 0xc8] == 0 || mech->part[0x10f - 0xc8] == 0)
                                   ? 0x364
                                   : 0;
    if (refusal != 0) {
      cLoadString(thisInstance, refusal, text, 0xfe);
      application->release();
      drag.dragging = 0;
      drag.pressed = 0;
      setUpDeploy();
      fillDialog(text);
      return;
    }
    mech->deployed = -1;
    warriorList()->setDeployed(mech->pilot, -1);
    setUpDeploy();
  } else {
    vehicle->deployed = -1;
    setUpDeploy();
  }
  screen()->addChild(logFields.dragIcon);
  logFields.dragIcon->ShowGUIWindow(-1);
  logFields.dragIcon->setDepth(100);
}
