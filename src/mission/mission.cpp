// mission\mission.cpp (L:\mcx\mission\mission.cpp).
#include "mission/mission.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Color/Color.h"
#include "crt/qsort.h"
#include "Camera/camera.h"
#include "Lib/aError.h"
#include "Object/mover.h"
#include "Object/team.h"
#include "Object/warrior.h"
#include "Vfx/sprites.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "Terrain/terrmap.h"
#include "Smacker/smacker.h"
#include "Vfx/vfx.h"
#include "Vfx/vfx3d.h"
#include "gui/afont.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/mouse.h"
#include "main.h"
#include "mission/scenario.h"
#include "network/multplyr.h"

int32_t gameOver = 0;
uint32_t nextGameState = 0;
aCallback* interfaceUpdateCallback = nullptr;  // 0x00808788
aCallback* scenarioCallback = nullptr;         // 0x00808784
int32_t Solo = 0;
int32_t isMPlayerGame = 0;
MissionResultsHooks missionResultsHooks;

namespace {
// The seven kill counts of a warrior (the original's +0xb0, an int every eight bytes in field6c).
int32_t warriorKills(const MechWarrior* w) {
  int32_t kills = 0;
  for (int32_t i = 0; i < 7; ++i) {
    int32_t v;
    std::memcpy(&v, w->field6c + 0x44 + 8 * i, sizeof v);
    kills += v;
  }
  return kills;
}
bool ptInRect(const GuiRect& r, int32_t x, int32_t y) {
  return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}
void playSample(uint32_t bite) {  // 0x73a6f0
  if (missionResultsHooks.sound) missionResultsHooks.sound(0, bite);
  if (soundSystem != nullptr) soundSystem->playDigitalSample(bite, 1, nullptr, 0, 0);  // FIX (A): docs/fixes.md (MissionResultsScreen)
}
void playBetty(uint32_t sample) {  // 0x73a5d0
  if (missionResultsHooks.sound) missionResultsHooks.sound(1, sample);
  if (soundSystem != nullptr) soundSystem->playBettySample(sample);
}
// theInterface +0xae: the screen's scroll rate (read as a signed word).
int32_t interfaceScrollRate() {
  if (events.theInterface == nullptr) return 0;  // FIX (A): docs/fixes.md (MissionResultsScreen).
  return *reinterpret_cast<const int16_t*>(static_cast<const char*>(events.theInterface) + 0xae);
}
}

int32_t aOpeningSmackerWindow::init(const GuiRect* r, const GuiPoint* at) {
  slid = 0;
  application->openingMovie = this;
  return aSmackerWindow::init(r, at);
}

void aOpeningSmackerWindow::display() {
  if (showing == 0) return;
  if (IsHidden() != 0 && slide == 0) return;
  if (slid < 1) {
    aSmackerWindow::display();
  } else {
    VFX_pane_copy(moviePane, 0, 0, frame(), 0, slid, -1);
    slid += 0x14;
  }
  if (height() + 0x14 <= slid) {
    destroy();
    delete this;
  }
}

void aOpeningSmackerWindow::endSmackerMovie() {
  SmackClose(smack);
  smack = nullptr;
  ++slid;
  application->openingMovie = nullptr;
}

void aOpeningSmackerWindow::escapeSmackerMovie() {
  slid += height();
  endSmackerMovie();
  application->smackerWindow->destroy();
  if (application->smackerWindow) delete application->smackerWindow;
  application->smackerWindow = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0072c4c0 ?ComparePilots@@YAHPBX0@Z (ComparePilots)
int32_t ComparePilots(const void* a, const void* b) {
  const int32_t x = static_cast<const PilotRecord*>(a)->score;
  const int32_t y = static_cast<const PilotRecord*>(b)->score;
  return x == y ? 0 : (x < y ? -1 : 1);
}

// MCX.EXE 2.99.7.2601 @ 0x0072c500 ?CompareCommanders@@YAHPBX0@Z (CompareCommanders)
int32_t CompareCommanders(const void* a, const void* b) {
  const int32_t x = *reinterpret_cast<const int32_t*>(static_cast<const char*>(a) + 0x4);
  const int32_t y = *reinterpret_cast<const int32_t*>(static_cast<const char*>(b) + 0x4);
  return x == y ? 0 : (x < y ? 1 : -1);
}

namespace {
void closeResultsScreen() {
  MissionStandIn* const mission = events.mission;
  if (mission == nullptr) return;  // FIX (A): docs/fixes.md (MissionResultsScreen).
  if (aObject* screen = mission->resultsScreen) {
    screen->destroy();
    delete screen;
    mission->resultsScreen = nullptr;
  }
}
}

// MCX.EXE 2.99.7.2601 @ 0x0072c540 ?moveOnButtonHandleEvent@@YAXPAVaObject@@PAVaEvent@@@Z (moveOnButtonHandleEvent)
void moveOnButtonHandleEvent(aObject*, aEvent* event) {
  if (event->type == EVENT_LEFT_UP) closeResultsScreen();
}

// MCX.EXE 2.99.7.2601 @ 0x0072c580 ?PilotSwitchHandleEvent@@YAXPAVaObject@@PAVaEvent@@@Z (PilotSwitchHandleEvent)
void PilotSwitchHandleEvent(aObject* object, aEvent* event) {
  if (event->type != EVENT_LEFT_DOWN) return;
  if (events.mission == nullptr || events.mission->resultsScreen == nullptr) return;  // FIX (A): docs/fixes.md.
  static_cast<MissionResultsScreen*>(events.mission->resultsScreen)
      ->drawMPPilots(static_cast<aToolButton*>(object)->pushed == 0);  // 0x72c590
}

namespace {
// grab 0x614910, AddTimer 0x615530, ReceiveClick 0x6179f0.
void startScroll(MissionResultsScreen* screen, aObject* arrow, int32_t direction) {
  application->grab(screen);  // 0x614910
  arrow->ShowGUIWindow(1);
  application->AddTimer(screen, 4, interfaceScrollRate(), 0, 0, 0);  // 0x615530
  screen->text->ReceiveClick(direction, 0);                         // 0x6179f0
}
}

// MCX.EXE 2.99.7.2601 @ 0x0072c5b0 ?init@MissionResultsScreen@@QAEJXZ (MissionResultsScreen::init)
int32_t MissionResultsScreen::init() {
  const int32_t error = aObject::init(0x28, 0xf, 0x230, 0x1bc, nullptr);  // 0x72c5c9
  Assert(error == 0, uint32_t(error), " error initializing mission results screen ", nullptr);
  const int32_t portError =
      port()->init(events.MPlayer != nullptr ? "mrm_bkgd.tga" : "mr_bkgd.tga");  // +0xe8, 0x60c6e0
  const bool portOk = portError == 0;
  Assert(portOk, uint32_t(portError), " error initializing mission results screen port ", nullptr);
  port4c4 = new aPort;
  Assert(port4c4 != nullptr, uint32_t(portError), " not enough memory to init mission results screen ", nullptr);
  port4c4->init("mr_ms00.tga");
  Assert(portOk, uint32_t(portError), " error initializing mission results screen display ", nullptr);
  moveOn = new aButton;
  Assert(moveOn != nullptr, uint32_t(portError), " not enough memory to init mission results screen ", nullptr);
  moveOn->init(0x1bc, 6, 0x6b, 0x12, nullptr);
  moveOn->setUpPicture("mr_ms01.tga");
  moveOn->setDownPicture("mr_ms02.tga");
  addChild(moveOn);
  moveOn->setEventRoutine(moveOnButtonHandleEvent);
  moveOn->SetTransparent(1);
  if (events.MPlayer != nullptr) {
    pilotSwitch = new aToolButton;
    Assert(pilotSwitch != nullptr, uint32_t(portError), " not enough memory to init mission results screen ", nullptr);
    pilotSwitch->init(0xe4, 0x1e, 0x148, 0xb, nullptr);
    pilotSwitch->setUpPicture("mrm_bkgd00.tga");
    pilotSwitch->setDownPicture("mrm_bkgd01.tga");
    pilotSwitch->framed = 0;
    pilotSwitch->draw();
    pilotSwitch->draw();
    addChild(pilotSwitch);
    pilotSwitch->setEventRoutine(PilotSwitchHandleEvent);
  }
  donePort = new aPort;
  Assert(donePort != nullptr, uint32_t(portError), " not enough memory to init mission results screen ", nullptr);
  failedPort = new aPort;
  Assert(failedPort != nullptr, uint32_t(portError), " not enough memory to init mission results screen ", nullptr);
  const int32_t doneError = donePort->init("guimr08.tga");
  Assert(doneError == 0, uint32_t(doneError), " error initializing mission results screen display elements ", nullptr);
  const int32_t failedError = failedPort->init("guimr07.tga");
  Assert(failedError == 0, uint32_t(failedError), " error initializing mission results screen display elements ", nullptr);
  nextTick = 0;
  if (events.MPlayer == nullptr) {
    upArrow = new aObject;
    upArrow->init(0, 0, 0xb, 0xb, nullptr);
    upArrow->port()->init("mfddbg04.tga");
    upArrow->ShowGUIWindow(0);
    addChild(upArrow);
    downArrow = new aObject;
    downArrow->init(0, 0, 0xb, 0xb, nullptr);
    downArrow->port()->init("mfddbg05.tga");
    downArrow->ShowGUIWindow(0);
    addChild(downArrow);
    upArrow->moveTo(0xcf, 0x15b, 0);
    scrollUp = GuiRect{0xcf, 0x15b, 0xda, 0x166};
    downArrow->moveTo(0xcf, 0x1a7, 0);
    scrollDown = GuiRect{0xcf, 0x1a7, 0xda, 0x1b2};
    scrollTab = GuiRect{0xcf, 0x169, 0xda, 0x1a4};
  }
  return failedError;
}

// MCX.EXE 2.99.7.2601 @ 0x0072ca00 ?destroy@MissionResultsScreen@@UAEXXZ (MissionResultsScreen::destroy)
void MissionResultsScreen::destroy() {
  events.EventsToMissionResultsScreen = 0;
  ::operator delete(pilots);  // 0x7602b2
  pilots = nullptr;
  for (aPort** slot : {&donePort, &failedPort}) {
    if (aPort* p = *slot) {
      p->destroy();  // +4
      delete p;      // 0x60c460, 0x60c420
      *slot = nullptr;
    }
  }
  for (aObject** slot : {reinterpret_cast<aObject**>(&moveOn), &upArrow, &downArrow,
                         reinterpret_cast<aObject**>(&pilotSwitch)}) {
    if (aObject* child = *slot) {
      removeChild(child);  // +0x2c
      child->destroy();    // +8
      delete child;
      *slot = nullptr;
    }
  }
  removeChild(text);  // +0x2c
  aObject::destroy();  // 0x60e6b0
  application->fieldae0 = 0;
  if (ended != 0 || events.scenario == nullptr) return;
  ended = 1;
  if (missionResultsHooks.endScenario) missionResultsHooks.endScenario();  // 0x72bc20
  MissionStandIn* const mission = events.mission;
  if (shell.globalGameSegment != 0) {
    events.gamePaused = 0;
    return;
  }
  if (gameOver == 0) {
    events.gamePaused = 0;
    if (mission) mission->state = 3;
    return;
  }
  if (InDemo != 0) {
    events.gamePaused = 0;
    if (mission) mission->field14 = 2, mission->state = 0x14;
    nextGameState = 0x14;
    return;
  }
  if (mission) mission->field14 = 3, mission->state = 0xa;
  nextGameState = 0xa;
  events.gamePaused = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0072cc10 ?handleEvent@MissionResultsScreen@@UAEXPAVaEvent@@@Z
void MissionResultsScreen::handleEvent(aEvent* event) {
  aObject::handleEvent(event);  // 0x60f950
  switch (event->type) {
    case EVENT_TIMER: {
      if (event->wParam == 4) {
        application->RemoveTimer(this, 4);  // 0x6155f0
        application->AddTimer(this, 5, interfaceScrollRate() / 5, 0, 0, 0);
      } else if (event->wParam != 5) {
        if (event->wParam == 10) closeResultsScreen();  // 0x72cc50
        return;
      }
      const int32_t px = event->x - globalX(), py = event->y - globalY();  // 0x72ccc2
      if (ptInRect(scrollUp, px, py)) {
        text->ReceiveClick(-1, 0);
      } else if (ptInRect(scrollDown, px, py)) {
        text->ReceiveClick(1, 0);
      }
      return;
    }
    case EVENT_LEFT_UP:
      application->RemoveTimer(this, 4);
      application->RemoveTimer(this, 5);
      application->release();  // 0x6149e0
      if (upArrow) upArrow->ShowGUIWindow(0);
      if (downArrow) downArrow->ShowGUIWindow(0);
      return;
    case EVENT_CHAR:
      if (event->key == 0x1b) skip = 1;  // 0x72cd30
      return;
    case EVENT_LEFT_DOWN: {
      if (events.MPlayer != nullptr) return;
      const int32_t px = event->x - globalX(), py = event->y - globalY();  // 0x72cd4b
      if (ptInRect(scrollUp, px, py)) {
        startScroll(this, upArrow, -1);
      } else if (ptInRect(scrollDown, px, py)) {
        startScroll(this, downArrow, 1);
      } else if (ptInRect(scrollTab, px, py)) {
        text->ReceiveClick(0, py - scrollTab.top);  // 0x72ce53
      }
      return;
    }
    default:
      return;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0072cf00 ?display@MissionResultsScreen@@UAEXXZ (MissionResultsScreen::display)
void MissionResultsScreen::display() {
  uint8_t* const haze = gamePalette->getHazePalette(-7);  // 0x6b2400
  SCRNVERTEX corners[4] = {};
  const uint32_t w = uint32_t(application->width() - 1), h = uint32_t(application->height() - 1);
  corners[1].vx = w;
  corners[2].vx = w, corners[2].vy = h;
  corners[3].vy = h;
  VFX_translate_polygon(screenPort->frame(), 4, corners, haze);  // 0x773c30
  if (events.MPlayer == nullptr) {
    while (nextTick != 0 && (nextTick <= mouse.MouseTicks || skip != 0)) {  // 0x72cfcd
      switch (stage) {
        case 0:
          if (events.scenarioResult > 3 && Solo == 0) {
            drawRPs();
          } else {
            stage = 1;
          }
          break;
        case 1: drawStats(); break;
        case 2:
        case 3: drawObjectives(); break;
        case 4: drawPilots(); break;
        case 5: {
          text->ShowGUIWindow(1);
          if (text->textBuffer == nullptr || *text->textBuffer == 0) {
            char line[0x100];
            cLoadString(thisInstance, 0x361, line, 0xfe);
            text->fontSize = 1;
            text->Print(line, 0x1f);  // +0x134
          }
          text->draw();
          nextTick = 0;
          stage = 6;
          if (skip == 0) playSample(0x32);
          break;
        }
        default: break;
      }
    }
  }
  if (portValue != nullptr) portValue->copyTo(frameValue, 0, 0, 0);  // 0x60cb40
  for (int32_t i = 0; i < numChildren; ++i) childList[i]->display();
}

// MCX.EXE 2.99.7.2601 @ 0x0072d140 ?drawRPs@MissionResultsScreen@@IAEXXZ (MissionResultsScreen::drawRPs)
void MissionResultsScreen::drawRPs() {
  char line[0x100];
  FillBox(0x149, 9, 0x185, 0x14, 0x10);  // 0x60eec0
  const int32_t count = index;
  const int32_t shown = count * 1000;
  if (shown > resourcePoints) {
    std::snprintf(line, sizeof line, "%i", resourcePoints);  // 0x75f973 with 0x78d65c
    ++stage;
    index = 0;
    nextTick = uint32_t(MOUSE_REFRESH_RATE) + mouse.MouseTicks;
    if (skip == 0) playSample(0x43);
  } else {
    std::snprintf(line, sizeof line, "%i", shown);
    nextTick = uint32_t(MOUSE_REFRESH_RATE / 20) + mouse.MouseTicks;
    if (skip == 0) playSample(0x42);
    index = count + 1;
  }
  aFont::writeString(guiFonts.lgWhiteFont, port()->frame(), 0x14a, 10, reinterpret_cast<uint8_t*>(line), -1);
}

// MCX.EXE 2.99.7.2601 @ 0x0072d280 ?drawStats@MissionResultsScreen@@IAEXXZ (MissionResultsScreen::drawStats)
void MissionResultsScreen::drawStats() {
  char line[0x100];
  nextTick = uint32_t(MOUSE_REFRESH_RATE / 2) + mouse.MouseTicks;
  static const int32_t rows[5] = {0x33, 0x40, 0x4d, 0x5a, 0x67};
  if (index >= 0 && index <= 4) {  // 0x72d2a7
    std::snprintf(line, sizeof line, "%i", stats[index]);
    aFont::writeString(guiFonts.lgWhiteFont, port()->frame(), 0xcc, rows[index], reinterpret_cast<uint8_t*>(line), -1);
    if (index != 4) {
      ++index;
    } else {
      ++stage;
      index = 0;
      nextTick = uint32_t(MOUSE_REFRESH_RATE) + mouse.MouseTicks;
    }
  }
  if (skip == 0) playSample(0x47);
}

// MCX.EXE 2.99.7.2601 @ 0x0072d450 ?drawObjectives@MissionResultsScreen@@IAEXXZ
// FIX (A): docs/fixes.md (MissionResultsScreen): no scenario or objective table draws nothing.
void MissionResultsScreen::drawObjectives() {
  char bonus[0x200], header[0x200], section[0x200], line[0x100];
  const int32_t wantType = stage != 2 ? 1 : 0;  // 0x72d46e
  bool drew = false;
  cLoadString(thisInstance, 0x363, bonus, 0xfe);
  cLoadString(thisInstance, 0x360, header, 0xfe);
  cLoadString(thisInstance, 0x362, section, 0xfe);
  Scenario* const scenario = events.scenario;
  ScenarioObjective* const table = scenario != nullptr ? scenario->objectives : nullptr;
  const int32_t count = scenario != nullptr ? scenario->numObjectives : 0;
  if (table != nullptr && index >= 0 && index <= count) {
    ScenarioObjective* const objective = &table[index];
    if (int32_t(objective->type) == wantType) {  // 0x72d4ec
      drew = true;
      if (wantType == 1 && objectiveHeader == 0) {
        aFont::writeString(guiFonts.medBlueFont, port()->frame(), 0xf, cursorY, reinterpret_cast<uint8_t*>(section), -1);
        objectiveHeader = 1;
        cursorY += 0xe;
      }
      aFont* font = nullptr;
      switch (objective->status) {  // 0x72d56d
        case 0: font = guiFonts.greyFont; break;
        case 1:
          font = guiFonts.greenFont;
          donePort->copyTo(port()->frame(), 0xb, cursorY - 1, 0);
          break;
        case 2:
          font = guiFonts.redFont;
          failedPort->copyTo(port()->frame(), 0xb, cursorY - 1, 0);
          break;
        default: break;
      }
      if (font != nullptr) {
        const int32_t top = cursorY;
        aFont::writeString(font, port()->frame(), 0x17, top, reinterpret_cast<uint8_t*>(objective->name), -1);
        cursorY += 0xa;
        if (events.MPlayer == nullptr && objective->resource != 0) {
          std::snprintf(line, sizeof line, "%i %s", objective->resource, bonus);  // 0x7a1b98
          aFont::writeString(font, port()->frame(), 0x1d, cursorY, reinterpret_cast<uint8_t*>(line), -1);
          cursorY += 0xa;
        } else {
          cursorY += 3;
        }
      }
    }
    if (index == count) {  // 0x72d6e1
      if (events.MPlayer == nullptr && stage == 3 && objective->type == 3 && objective->resource > 0 &&
          events.scenarioResult > 3 && Solo == 0) {
        playBetty(0xa);
        aFont::writeString(guiFonts.blueFont, port()->frame(), 0xf, cursorY, reinterpret_cast<uint8_t*>(header), -1);
        cursorY += 0xb;
        donePort->copyTo(port()->frame(), 0xb, cursorY - 1, 0);
        aFont::writeString(guiFonts.greenFont, port()->frame(), 0x17, cursorY, reinterpret_cast<uint8_t*>(objective->name), -1);
        cursorY += 0xa;
        std::snprintf(line, sizeof line, "%i %s", objective->resource, bonus);
        aFont::writeString(guiFonts.greenFont, port()->frame(), 0x1d, cursorY, reinterpret_cast<uint8_t*>(line), -1);
        drew = true;
        cursorY += 0xb;
      }
      ++stage;
      index = 0;
    } else {
      index = index + 1;
    }
  } else {
    ++stage;  // FIX (A): docs/fixes.md (MissionResultsScreen).
    index = 0;
  }
  if (drew && events.MPlayer == nullptr) {  // 0x72d8b4
    if (skip == 0) playSample(0x47);
    nextTick = uint32_t(MOUSE_REFRESH_RATE) + mouse.MouseTicks;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0072d900 ?drawPilots@MissionResultsScreen@@IAEXXZ (MissionResultsScreen::drawPilots)
// FIX (A): docs/fixes.md (MissionResultsScreen): no pilot table draws nothing; no interface skips the icon.
void MissionResultsScreen::drawPilots() {
  char line[0x100];
  nextTick = uint32_t(MOUSE_REFRESH_RATE) + mouse.MouseTicks;
  const int32_t row = index;
  if (row == pilotCount) {
    index = 0;
    ++stage;
    return;
  }
  const PilotRecord* const record = pilots ? &pilots[row] : nullptr;
  MechWarrior* const pilot = record ? record->warrior : nullptr;
  if (pilot != nullptr) {  // 0x72d963
    const int32_t x = row < 6 ? 0xe8 : 0x18a;
    const int32_t y = row < 6 ? row * 0x42 + 0x2c : row * 0x42 - 0x160;
    const int32_t status = pilot->field34;
    const uint32_t statusText = status == 4 ? 0x356 : (pilot->wounds <= 0.0f ? 0x358 : 0x357);
    cLoadString(thisInstance, statusText, line, 0xfe);
    const int32_t textY = y + 3;
    aFont::writeString(guiFonts.whiteFont, port()->frame(), x + 3, textY, reinterpret_cast<uint8_t*>(line), -1);
    const int32_t rank = pilot->rank;
    if (rank >= 0 && rank <= 3) cLoadString(thisInstance, uint32_t(0x70 + rank), line, 0xfe);
    aFont* const rankFont = record->rank < rank ? guiFonts.yellowFont : guiFonts.whiteFont;
    aFont::writeString(rankFont, port()->frame(), x + 0x39, textY, reinterpret_cast<uint8_t*>(line), -1);
    std::snprintf(line, sizeof line, "%i", warriorKills(pilot));
    aFont::writeString(guiFonts.whiteFont, port()->frame(), x + 0x8c, textY, reinterpret_cast<uint8_t*>(line), -1);
    static const int32_t skillOrder[4] = {3, 0, 1, 2};  // StevesOrderLUT 0x7a166c
    const double range = double(MaxPilotSkill) - double(MinPilotSkill);
    int32_t barY = y + 0x18;
    for (const int32_t skill : skillOrder) {
      const int32_t start = record->skills[skill];
      const int32_t scaledStart = int32_t(double(int32_t(double(start) - double(MinPilotSkill)) * 0x37) / range);
      const int32_t now = int32_t(double(pilot->skillLevel[skill]));
      const int32_t scaledNow = int32_t(double(int32_t(double(now) - double(MinPilotSkill)) * 0x37) / range);
      PANE* pane = port()->frame();
      const int32_t right = x + 0x62;
      VFX_line_draw(pane, right, barY - 1, right, barY, 0, 0xe3);
      if (scaledStart == scaledNow) {
        const int32_t end = scaledStart + right, stop = end - 2;
        VFX_line_draw(port()->frame(), x + 99, barY - 2, stop, barY - 2, 0, 0xe3);
        AG_pixel_write(port()->frame(), end - 1, barY - 2, 0x10);
        VFX_line_draw(port()->frame(), end, barY - 2, end, barY + 1, 0, 0x10);
        AG_pixel_write(port()->frame(), end - 1, barY + 1, 0x10);
        VFX_line_draw(port()->frame(), end - 1, barY - 1, end - 1, barY, 0, 0xe3);
        VFX_line_draw(port()->frame(), x + 99, barY + 1, stop, barY + 1, 0, 0xe5);
        VFX_line_draw(port()->frame(), x + 99, barY - 1, stop, barY - 1, 0, 0xe4);
        VFX_line_draw(port()->frame(), x + 99, barY, stop, barY, 0, 0xe4);
      } else {
        const int32_t startEnd = scaledStart + right;
        const int32_t y2 = barY - 2;
        VFX_line_draw(port()->frame(), x + 99, y2, startEnd, y2, 0, 0xe3);
        VFX_line_draw(port()->frame(), x + 99, barY - 1, startEnd, barY - 1, 0, 0xe4);
        VFX_line_draw(port()->frame(), x + 99, barY, startEnd, barY, 0, 0xe4);
        VFX_line_draw(port()->frame(), x + 99, barY + 1, startEnd, barY + 1, 0, 0xe5);
        const int32_t nowEnd = right + scaledNow, from = startEnd + 1, to = nowEnd - 2;
        VFX_line_draw(port()->frame(), from, y2, to, y2, 0, 0xa3);
        VFX_line_draw(port()->frame(), from, barY - 1, to, barY - 1, 0, 0xf2);
        VFX_line_draw(port()->frame(), from, barY, to, barY, 0, 0xf2);
        VFX_line_draw(port()->frame(), from, barY + 1, to, barY + 1, 0, 0xf1);
        AG_pixel_write(port()->frame(), nowEnd - 1, y2, 0x10);
        VFX_line_draw(port()->frame(), nowEnd, y2, nowEnd, barY + 1, 0, 0x10);
        AG_pixel_write(port()->frame(), nowEnd - 1, barY + 1, 0x10);
        VFX_line_draw(port()->frame(), nowEnd - 1, y2, nowEnd - 1, barY + 1, 0, 0xf1);
      }
      barY += 9;
    }
    aObject* const icon = missionResultsHooks.mechIcon && pilot->vehicle ? missionResultsHooks.mechIcon(pilot->vehicle->partId) : nullptr;
    if (icon != nullptr) {  // 0x72dd91
      aPort* const iconPort = missionResultsHooks.mechIconPort(icon);
      if (status == 3) iconPort->init(pilot->picture);  // 0x60c6e0
      icon->draw();  // +0x40
      PANE* const f = icon->port()->frame();
      f->x0 += 2, f->y0 += 2, f->x1 -= 2, f->y1 -= 2;
      icon->port()->copyTo(port()->frame(), x + 4, y + 0x10, 0);  // 0x60cb40
      PANE* const g = icon->port()->frame();
      g->x0 -= 2, g->y0 -= 2, g->x1 += 2, g->y1 += 2;
      if (status == 3) {
        iconPort->init(4);  // 0x60c580
        icon->draw();
      }
    }
    index = row + 1;
  }
  if (skip == 0) playSample(0x10);  // 0x72e14d
}

// MCX.EXE 2.99.7.2601 @ 0x0072e190 ?drawMPPilots@MissionResultsScreen@@QAEXH@Z
// FIX (A): docs/fixes.md (MissionResultsScreen): no home team, pilot table or interface draws what it can.
void MissionResultsScreen::drawMPPilots(int32_t team) {
  char line[0x100];
  for (int32_t slot = 0; slot < 12; ++slot) {  // 0x72e190
    const int32_t raw = -0x160 + 0x42 * slot;
    const int32_t x = raw < 0x2c ? 0xe8 : 0x18a;
    const int32_t y = raw < 0x2c ? raw + 0x18c : raw;
    FillBox(int16_t(x + 1), int16_t(y + 1), int16_t(x + 0x70), int16_t(y + 10), 0x12);
    FillBox(int16_t(x + 0x8c), int16_t(y + 1), int16_t(x + 0x9a), int16_t(y + 10), 0x12);
    FillBox(int16_t(x + 4), int16_t(y + 0x10), int16_t(x + 0x33), int16_t(y + 0x39), 0x10);
    for (int32_t j = 0; j < 4; ++j) {
      const int32_t yy = y + 0x18 + 9 * j;
      VFX_line_draw(port()->frame(), x + 99, yy - 2, x + 0x97, yy - 2, 0, 0x32);
      VFX_line_draw(port()->frame(), x + 99, yy - 1, x + 0x97, yy - 1, 0, 0x12);
      VFX_line_draw(port()->frame(), x + 99, yy, x + 0x97, yy, 0, 0x12);
      VFX_line_draw(port()->frame(), x + 99, yy + 1, x + 0x97, yy + 1, 0, 0x14);
      VFX_line_draw(port()->frame(), x + 0x62, yy - 1, x + 0x62, yy, 0, 0x32);
      VFX_line_draw(port()->frame(), x + 0x98, yy - 1, x + 0x98, yy, 0, 0x14);
    }
  }
  if (pilots == nullptr || homeTeam == nullptr) return;
  int32_t slot = 0;
  for (int32_t i = 0; i < pilotCount; ++i) {  // 0x72e2a5
    MechWarrior* const pilot = pilots[i].warrior;
    if (pilot == nullptr) continue;
    const bool home = pilot->alignment == homeTeam->alignment;
    if (team == 0 ? home : !home) continue;
    const int32_t raw = -0x160 + 0x42 * slot;
    const int32_t x = raw < 0x2c ? 0xe8 : 0x18a;
    const int32_t y = raw < 0x2c ? raw + 0x18c : raw;
    Mover* const vehicle = pilot->vehicle;
    uint8_t* const name = vehicle ? reinterpret_cast<uint8_t*>(vehicle->netPlayerName) : nullptr;
    if (name != nullptr) aFont::writeString(guiFonts.whiteFont, port()->frame(), x + 3, y + 2, name, -1);
    std::snprintf(line, sizeof line, "%i", warriorKills(pilot));
    aFont::writeString(guiFonts.whiteFont, port()->frame(), x + 0x8c, y + 3, reinterpret_cast<uint8_t*>(line), -1);
    static const int32_t skillOrder[4] = {3, 0, 1, 2};  // StevesOrderLUT 0x7a166c
    const double range = double(MaxPilotSkill) - double(MinPilotSkill);
    int32_t barY = y + 0x17;
    for (const int32_t skill : skillOrder) {
      const int32_t now = int32_t(double(pilot->skillLevel[skill]));
      const int32_t scaled = int32_t(double(int32_t(double(now) - double(MinPilotSkill)) * 0x37) / range);
      const int32_t end = x + 0x62 + scaled, stop = end - 2;
      VFX_line_draw(port()->frame(), x + 0x62, barY, x + 0x62, barY + 1, 0, 0xe3);
      VFX_line_draw(port()->frame(), x + 99, barY - 1, stop, barY - 1, 0, 0xe3);
      AG_pixel_write(port()->frame(), end - 1, barY - 1, 0x10);
      VFX_line_draw(port()->frame(), end, barY - 1, end, barY + 2, 0, 0x10);
      AG_pixel_write(port()->frame(), end - 1, barY + 2, 0x10);
      VFX_line_draw(port()->frame(), end - 1, barY, end - 1, barY + 1, 0, 0xe3);
      VFX_line_draw(port()->frame(), x + 99, barY + 2, stop, barY + 2, 0, 0xe5);
      VFX_line_draw(port()->frame(), x + 99, barY, stop, barY, 0, 0xe4);
      VFX_line_draw(port()->frame(), x + 99, barY + 1, stop, barY + 1, 0, 0xe4);
      barY += 9;
    }
    aObject* const icon = missionResultsHooks.mechIcon && vehicle ? missionResultsHooks.mechIcon(vehicle->partId) : nullptr;
    if (icon != nullptr) {  // 0x72e5ba
      aPort* const iconPort = missionResultsHooks.mechIconPort(icon);
      const int32_t status = pilot->field34;
      if (status == 3) {
        if (team == 0) icon->draw();  // +0x40
        iconPort->init(pilot->picture);
      }
      icon->draw();
      PANE* const f = icon->port()->frame();
      f->x0 += 2, f->y0 += 2, f->x1 -= 2, f->y1 -= 2;
      icon->port()->copyTo(port()->frame(), x + 4, y + 0x10, 0);
      PANE* const g = icon->port()->frame();
      g->x0 -= 2, g->y0 -= 2, g->x1 += 2, g->y1 += 2;
      if (status == 3) {
        iconPort->init(4);
        icon->draw();
      }
    }
    ++slot;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0072f800 ?drawMPObjectives@MissionResultsScreen@@QAEXXZ
// FIX (A): docs/fixes.md (MissionResultsScreen): no scenario, objective table or home team draws nothing.
void MissionResultsScreen::drawMPObjectives() {
  char bonus[0x100], header[0x100], section[0x100];
  cLoadString(thisInstance, 0x363, bonus, 0xfe);
  cLoadString(thisInstance, 0x360, header, 0xfe);
  cLoadString(thisInstance, 0x362, section, 0xfe);
  Scenario* const scenario = events.scenario;
  if (scenario == nullptr || scenario->objectives == nullptr || homeTeam == nullptr) return;
  // The loop over types runs for type 0 only (0x72f9f0: cmp edx, 1; jb).
  const int32_t first = homeTeam->field14;
  for (int32_t n = 0; n < homeTeam->field18; ++n) {  // 0x72f895
    ScenarioObjective* const objective = &scenario->objectives[first + n];
    if (int32_t(objective->type) != 0) continue;
    aFont* font = guiFonts.greyFont;
    if (objective->status != 0) {
      if (objective->status == 1) {
        donePort->copyTo(port()->frame(), 0xb, cursorY - 1, 0);
        font = guiFonts.greenFont;
      } else if (objective->status == 2) {
        failedPort->copyTo(port()->frame(), 0xb, cursorY - 1, 0);
        font = guiFonts.redFont;
      } else {
        continue;
      }
    }
    aFont::writeString(font, port()->frame(), 0x17, cursorY, reinterpret_cast<uint8_t*>(objective->name), -1);
    cursorY += 0xd;
  }
}

namespace {
struct Commander {
  int32_t id;
  int32_t score;
};

// The points a pilot's record takes (0x72f099 to 0x72f1a8): the kills and what the mover lost.
void scoreMultiplayerPilot(PilotRecord* record, MechWarrior* pilot, Mover* mover, Commander* commanders) {
  for (int32_t k = 0; k < 7; ++k) {  // 0x72f099
    int32_t value;
    std::memcpy(&value, pilot->field6c + 0x44 + 8 * k, sizeof value);
    const int32_t commander = mover->getCommanderId();  // +0xd0
    if (commanders[commander].score == -1) commanders[commander].score = 0;
    commanders[commander].score += value;
    record->score += value * -10000;
    record->rank += value;
  }
  const MoverArmorLocation* const armor = static_cast<const MoverArmorLocation*>(mover->armor);
  for (int32_t i = 0; i < int8_t(mover->numArmorLocations); ++i)  // 0x72f109
    record->score = int32_t(double(armor[i].max) - double(armor[i].cur) + double(record->score));
  for (int32_t i = 0; i < mover->numBodyLocations; ++i) {  // 0x72f14d
    const MoverBodyLocation& b = mover->body[i];
    record->score = int32_t((double(b.maxStructure) - double(b.curStructure)) * 2.0 + double(record->score));
  }
}
}

// MCX.EXE 2.99.7.2601 @ 0x0072e820 ?activate@MissionResultsScreen@@QAEJXZ (MissionResultsScreen::activate)
// FIX (A): docs/fixes.md (MissionResultsScreen): the pilot table takes the pilots it counted and no more; no pilot,
// no scenario, no interface or no tactical map draws what it can.
int32_t MissionResultsScreen::activate() {
  events.EventsToMissionResultsScreen = 1;
  skip = 0;
  application->removeCallback(interfaceUpdateCallback);  // 0x614840
  freeCallback(interfaceUpdateCallback);                 // 0x6157e0, 0x6157a0
  interfaceUpdateCallback = nullptr;
  if (cameraHooks.hideTags) cameraHooks.hideTags();  // 0x72e85b
  application->removeCallback(scenarioCallback);
  freeCallback(scenarioCallback);
  scenarioCallback = nullptr;
  application->fieldae0 = 0;
  application->SetCurrentCursor(0);  // 0x615690
  application->fieldae0 = 1;
  application->release();
  cursorY = 0x92;
  index = 0;
  stage = 0;
  nextTick = mouse.MouseTicks;
  events.screenWindow->addChild(this);
  setDepth(0x5f);
  const int32_t homeAlignment = homeTeam != nullptr ? homeTeam->alignment : 0;
  if (events.MPlayer == nullptr) {  // 0x72e91f
    if (events.scenarioResult < 3) {
      port4c4->destroy();
      port4c4->init("mr_mf00.tga");
      moveOn->setUpPicture("mr_mf01.tga");
      moveOn->setDownPicture("mr_mf02.tga");
    }
  } else if (events.scenarioResult == 3 || (events.scenarioResult == 1 && homeAlignment == -1) ||
             (events.scenarioResult == 2 && homeAlignment == 1)) {
    port4c4->destroy();
    port4c4->init("mr_mf00.tga");
  } else {
    port4c4->destroy();
    port4c4->init("mrm_ms00.tga");
  }
  moveOn->draw();
  port4c4->copyTo(port()->frame(), 4, 4, 1);
  port4c4->destroy();
  delete port4c4;
  port4c4 = nullptr;
  Scenario* scenario = events.scenario;
  const int32_t warriorCount = scenario != nullptr ? scenario->numWarriors : 0;
  auto warrior = [&](int32_t i) -> MechWarrior* {
    return (i > 0 && i <= warriorCount && scenario->warriors != nullptr) ? scenario->warriors[i] : nullptr;
  };
  auto allocate = [&](int32_t count) {
    pilots = static_cast<PilotRecord*>(::operator new(size_t(count) * sizeof(PilotRecord)));  // 0x7602a4
    std::memset(pilots, 0, size_t(count) * sizeof(PilotRecord));
  };
  if (events.MPlayer == nullptr) {
    pilots = nullptr;
    stats[0] = stats[1] = stats[2] = stats[3] = stats[4] = 0;
    for (BaseObject* o = clanMechList ? clanMechList->head : nullptr; o != nullptr; o = o->queueNext) {  // 0x72e9e7
      GameObject* const m = static_cast<GameObject*>(o);
      if ((m->isDestroyed() != 0 || m->isDisabled() != 0) && m->isMarine() == 0) {
        ++stats[0];
        if (m->objectClass == 2) ++stats[1];
      }
    }
    for (BaseObject* o = innerSphereMechList ? innerSphereMechList->head : nullptr; o != nullptr; o = o->queueNext) {
      GameObject* const m = static_cast<GameObject*>(o);
      if ((m->isDestroyed() != 0 || m->isDisabled() != 0) && m->isMarine() == 0) {
        ++stats[3];
        if (m->objectClass == 2 && static_cast<Mover*>(m)->localMoverId != -1) ++stats[4];
      }
    }
    pilotCount = 0;
    for (int32_t i = 1; i <= warriorCount; ++i) {  // 0x72eb36
      MechWarrior* const w = warrior(i);
      Mover* const m = w ? w->vehicle : nullptr;
      if (m != nullptr && m->getAwake() != 0 && m->objectClass == 2 && w->alignment == homeAlignment &&
          m->localMoverId != -1)
        ++pilotCount;
    }
    allocate(pilotCount);
    int32_t filled = 0;
    for (int32_t i = 1; i <= warriorCount; ++i) {  // 0x72ebf7
      MechWarrior* const w = warrior(i);
      Mover* const m = w ? w->vehicle : nullptr;
      if (m == nullptr || m->objectClass != 2 || m->getAwake() == 0) continue;
      if (w->onHomeTeam() == 0) {
        if (w->field34 == 4 && w->alignment != homeAlignment) ++stats[2];
        continue;
      }
      if (filled >= pilotCount) continue;  // FIX (A): docs/fixes.md (MissionResultsScreen)
      PilotRecord* const record = &pilots[filled];
      ++filled;
      record->warrior = w;
      if (m->sensor != nullptr) w->skillPoints[2] = float(double(m->sensor->totalContacts) * double(SensorSkill));  // 0x72ec6c
      w->skillPoints[0] = w->skillPoints[0] + w->skillLevel[0];
      record->rank = w->rank;
      for (int32_t k = 0; k < 4; ++k) {  // 0x72ecad
        float& level = w->skillLevel[k];
        float& points = w->skillPoints[k];
        record->skills[k] = int32_t(level);
        if (events.scenarioResult > 3) {
          int32_t raised = 0;
          while (level != 0.0f && !(points < level)) {
            points = points - level;
            if (level < MaxPilotSkill && raised < 3) {
              ++raised;
              level = level + 1.0f;
            }
          }
        }
      }
      w->calcRank();
      Assert(record->rank <= w->rank, 0, " Hey, how'd we drop in rank??? ", nullptr);
      record->score = (3 - w->rank) * 10000;
      const char* const callsign = w->callsign;
      for (int32_t k = 0, n = 2; k < 3 && callsign != nullptr; ++k, --n) record->score += (callsign[k] * 10) ^ n;  // 0x72ed8b
    }
    crt_qsort(pilots, size_t(pilotCount), sizeof(PilotRecord), ComparePilots);  // 0x761a7b
    resourcePoints = 0;
    if (scenario != nullptr && scenario->objectives != nullptr) {
      for (int32_t i = 0; i < 9; ++i)  // 0x72ee1a
        if (scenario->objectives[i].status == 1) resourcePoints += scenario->objectives[i].resource;
    }
    text = nullptr;
    if (TacticalMap* const map = Terrain::terrainTacticalMap) {  // FIX (A): docs/fixes.md (MissionResultsScreen)
      if (missionResultsHooks.removeTacticalMapChild) missionResultsHooks.removeTacticalMapChild(map, map->text);  // vt +0x2c 0x72ee4d
      text = map->text;  // +0x73c 0x72ee42
    }
    if (text != nullptr) {
      addChild(text);
      text->moveTo(10, 0x15b, 0);
      text->resize(0xc4, 0x59);
      text->ShowGUIWindow(0);
    }
    playBetty(events.scenarioResult < 4 ? 0xb : 0x12);
  } else {
    if (isMPlayerGame != 0) application->AddTimer(this, 10, 90000, 0, 0, 0);
    Commander commanders[6];
    for (int32_t i = 0; i < 6; ++i) commanders[i] = Commander{i, -1};
    stats[0] = stats[1] = stats[2] = stats[3] = stats[4] = 0;
    pilotCount = 0;
    for (int32_t i = 1; i <= warriorCount; ++i) {  // 0x72ef2c
      MechWarrior* const w = warrior(i);
      Mover* const m = w ? w->vehicle : nullptr;
      if (m != nullptr && m->getAwake() != 0) ++pilotCount;
    }
    allocate(pilotCount);
    int32_t filled = 0;
    for (int32_t i = 1; i <= warriorCount; ++i) {  // 0x72efcb
      MechWarrior* const w = warrior(i);
      Mover* const m = w ? w->vehicle : nullptr;
      if (m == nullptr || m->getAwake() == 0) continue;
      if (m->isDisabled() != 0) {
        if (w->team == homeTeam) {
          ++stats[3];
          if (m->objectClass == 2) ++stats[4];
        } else {
          ++stats[0];
          if (m->objectClass == 2) ++stats[1];
        }
      }
      if (filled >= pilotCount) continue;  // FIX (A): docs/fixes.md (MissionResultsScreen)
      PilotRecord* const record = &pilots[filled];
      ++filled;
      record->warrior = w;
      if (w->field34 == 4 && w->team != homeTeam) ++stats[2];
      scoreMultiplayerPilot(record, w, m, commanders);
    }
    crt_qsort(commanders, 6, 8, CompareCommanders);  // 0x761a7b
    Assert(pilotCount == filled, uint32_t(pilotCount), " warriorcount != warriorcount2! ", nullptr);
    crt_qsort(pilots, size_t(pilotCount), sizeof(PilotRecord), ComparePilots);  // 0x761a7b
    char line[0x100];
    MechWarrior* const top = pilotCount > 0 ? pilots[0].warrior : nullptr;
    if (top != nullptr) {  // 0x72f217
      uint8_t* const name = top->vehicle ? reinterpret_cast<uint8_t*>(top->vehicle->netPlayerName) : nullptr;
      aFont::writeString(guiFonts.medWhiteFont, port()->frame(), 0x70, 0x40, name, 0x68);
      cLoadString(thisInstance, top->alignment == homeAlignment ? 0xb6 : 0xb7, line, 0xfe);
      aFont::writeString(guiFonts.medWhiteFont, port()->frame(), 0x70, 0x4d, reinterpret_cast<uint8_t*>(line), -1);
      std::snprintf(line, sizeof line, "%i", pilots[0].rank);
      aFont::writeString(guiFonts.medWhiteFont, port()->frame(), 0xca, 0x4d, reinterpret_cast<uint8_t*>(line), -1);
      aObject* const icon =
          missionResultsHooks.mechIcon && top->vehicle ? missionResultsHooks.mechIcon(top->vehicle->partId) : nullptr;
      if (icon != nullptr) {  // 0x72f2e1
        aPort* const iconPort = missionResultsHooks.mechIconPort(icon);
        const int32_t status = top->field34;
        if (status == 3) iconPort->init(top->picture);
        icon->draw();
        PANE* const f = icon->port()->frame();
        f->x0 += 2, f->y0 += 2, f->x1 -= 2, f->y1 -= 2;
        icon->port()->copyTo(port()->frame(), 0xb, 0x2f, 0);
        if (status == 3) {
          iconPort->init(4);
          icon->draw();
        }
        PANE* const g = icon->port()->frame();
        g->x0 -= 2, g->y0 -= 2, g->x1 += 2, g->y1 += 2;
      }
    }
    static const int32_t statRows[5][2] = {{100, 0}, {0x70, 1}, {0x7c, 2}, {0x88, 3}, {0x94, 4}};
    for (const auto& row : statRows) {  // 0x72f464
      char line2[0x100];
      std::snprintf(line2, sizeof line2, "%i", stats[row[1]]);
      aFont::writeString(guiFonts.medWhiteFont, port()->frame(), 0xcc, row[0], reinterpret_cast<uint8_t*>(line2), -1);
    }
    const double seconds = std::fmod(double(events.actualTime), 60.0);  // 0x72f5d1
    std::snprintf(line, sizeof line, "%02i:%02i", int32_t(double(events.actualTime)) / 60, int32_t(seconds));
    aFont::writeString(guiFonts.medWhiteFont, port()->frame(), 0xb8, 0xa0, reinterpret_cast<uint8_t*>(line), -1);
    int16_t shown = 0;
    for (int32_t k = 0; k < 6; ++k) {  // 0x72f65a
      if (commanders[k].score < 0) continue;
      void* const player = missionResultsHooks.playerFromNumber ? missionResultsHooks.playerFromNumber(commanders[k].id) : nullptr;
      if (player == nullptr) continue;
      std::snprintf(line, sizeof line, "%i.", k + 1);
      const int32_t y = shown * 0xc + 0xbe;
      aFont::writeString(guiFonts.medBlueFont, port()->frame(), 0x1a, y, reinterpret_cast<uint8_t*>(line), -1);
      aFont::writeString(guiFonts.medWhiteFont, port()->frame(), 0x28, y, static_cast<uint8_t*>(player) + 4, 0x68);
      std::snprintf(line, sizeof line, "%i", commanders[k].score);
      aFont::writeString(guiFonts.medWhiteFont, port()->frame(), 0xcc, y, reinterpret_cast<uint8_t*>(line), -1);
      ++shown;
    }
    drawMPPilots(1);
    cursorY = 0x11d;
    drawMPObjectives();
    const bool won = events.scenarioResult == 3 || (events.scenarioResult == 1 && homeAlignment == -1) ||
                     (events.scenarioResult == 2 && homeAlignment == 1);
    playBetty(won ? 0xb : 0x12);
  }
  if (MultiPlayer* const network = static_cast<MultiPlayer*>(events.MPlayer)) {  // 0x72f7b0
    if (network->sessionManager != nullptr && events.mission != nullptr && events.mission->over != 0) {
      if (missionResultsHooks.leaveSession) missionResultsHooks.leaveSession(network);
      network->held = 1;  // +0x3d0
    }
  }
  somethingOnFire = 0;
  ended = 0;
  return 0;
}
