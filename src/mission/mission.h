#pragma once
// mission\mission.cpp.
#include <cstdint>

#include "gui/abutton.h"
#include "gui/atextbox.h"
#include "gui/awindow.h"

extern int32_t gameOver;       // 0x00808794
extern uint32_t nextGameState;  // 0x00808790
extern int32_t isMPlayerGame;  // 0x007a9e0c
extern int32_t Solo;           // 0x0080865c (logmain.obj)
extern aCallback* interfaceUpdateCallback;  // 0x00808788
extern aCallback* scenarioCallback;         // 0x00808784

// Mission::EndScenario 0x0072bc20 (mission.cpp, not ported yet: MC1-187).
class TacticalMap;

struct MissionResultsHooks {
  void (*endScenario)() = nullptr;  // stands for Mission::EndScenario 0x72bc20 (MC1-187)
  aObject* (*mechIcon)(int32_t id) = nullptr;       // stands for InterfaceObject::GetMechIconFromID 0x6d34d0 (the class is not ported)
  aPort* (*mechIconPort)(aObject* icon) = nullptr;  // reads FriendlyMechIcon +0x52c
  void (*removeTacticalMapChild)(TacticalMap* map, aScrollTextObject* text) = nullptr;  // stands for aObject::removeChild 0x0060f2a0 (TacticalMap's vt +0x2c: the class is not an aObject here)
  void* (*playerFromNumber)(int32_t number) = nullptr;     // stands for SessionManager::GetPlayerNumber 0x754f20 (the player's name at +4)
  void (*sound)(int32_t betty, uint32_t sample) = nullptr;  // FIX (A): docs/fixes.md (MissionResultsScreen): sees each sample played, for the tests
  void (*leaveSession)(void* multiPlayer) = nullptr;       // stands for MultiPlayer::leaveSession 0x00608fc0
};

extern MissionResultsHooks missionResultsHooks;

class aOpeningSmackerWindow : public aSmackerWindow {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0072c360 ?init@aOpeningSmackerWindow@@QAEJPAUtagRECT@@PAUtagPOINT@@@Z
  int32_t init(const GuiRect* r, const GuiPoint* at);
  // MCX.EXE 2.99.7.2601 @ 0x0072c390 ?display@aOpeningSmackerWindow@@UAEXXZ (aOpeningSmackerWindow::display).
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x0072c420 ?endSmackerMovie@aOpeningSmackerWindow@@UAEXXZ
  void endSmackerMovie() override;
  // MCX.EXE 2.99.7.2601 @ 0x0072c460 ?escapeSmackerMovie@aOpeningSmackerWindow@@QAEXXZ
  void escapeSmackerMovie();

  int32_t slid = 0;  // +0x4c0
};

// PilotRecord (0x1c bytes).
struct PilotRecord {
  class MechWarrior* warrior;  // +0x00
  int32_t skills[4];           // +0x04
  int32_t rank;                // +0x14
  int32_t score;               // +0x18
};

// The qsort callbacks of the results window (0x72c4c0, 0x72c500) and its two button routines.
int32_t ComparePilots(const void* a, const void* b);
int32_t CompareCommanders(const void* a, const void* b);
void moveOnButtonHandleEvent(aObject* object, aEvent* event);
void PilotSwitchHandleEvent(aObject* object, aEvent* event);

// vtable 0x00784058
class MissionResultsScreen : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x55c); }
  // MCX.EXE 2.99.7.2601 @ 0x0072c5b0 ?init@MissionResultsScreen@@QAEJXZ (MissionResultsScreen::init)
  int32_t init();
  using aObject::init;
  // MCX.EXE 2.99.7.2601 @ 0x0072ca00 ?destroy@MissionResultsScreen@@UAEXXZ (MissionResultsScreen::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0072cc10 ?handleEvent@MissionResultsScreen@@UAEXPAVaEvent@@@Z
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0072cf00 ?display@MissionResultsScreen@@UAEXXZ (MissionResultsScreen::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x0072d140 ?drawRPs@MissionResultsScreen@@IAEXXZ (MissionResultsScreen::drawRPs)
  void drawRPs();
  // MCX.EXE 2.99.7.2601 @ 0x0072d280 ?drawStats@MissionResultsScreen@@IAEXXZ (MissionResultsScreen::drawStats)
  void drawStats();
  // MCX.EXE 2.99.7.2601 @ 0x0072d450 ?drawObjectives@MissionResultsScreen@@IAEXXZ
  void drawObjectives();
  // MCX.EXE 2.99.7.2601 @ 0x0072d900 ?drawPilots@MissionResultsScreen@@IAEXXZ (MissionResultsScreen::drawPilots)
  void drawPilots();
  // MCX.EXE 2.99.7.2601 @ 0x0072e190 ?drawMPPilots@MissionResultsScreen@@QAEXH@Z
  void drawMPPilots(int32_t team);
  // MCX.EXE 2.99.7.2601 @ 0x0072f800 ?drawMPObjectives@MissionResultsScreen@@QAEXXZ
  void drawMPObjectives();
  // MCX.EXE 2.99.7.2601 @ 0x0072e820 ?activate@MissionResultsScreen@@QAEJXZ (MissionResultsScreen::activate)
  int32_t activate();

  int32_t stage = 0;              // +0x4ac
  int32_t index = 0;              // +0x4b0
  int32_t cursorY = 0;            // +0x4b4
  aScrollTextObject* text = nullptr;  // +0x4b8
  aPort* donePort = nullptr;      // +0x4bc guimr08.tga
  aPort* failedPort = nullptr;    // +0x4c0 guimr07.tga
  aPort* port4c4 = nullptr;       // +0x4c4 mr_ms00.tga
  aButton* moveOn = nullptr;      // +0x4c8
  aToolButton* pilotSwitch = nullptr;  // +0x4cc
  PilotRecord* pilots = nullptr;  // +0x4d0
  int32_t pilotCount = 0;         // +0x4d4
  int32_t stats[5] = {};          // +0x4d8
  int32_t resourcePoints = 0;     // +0x4ec
  GuiRect scrollUp{}, scrollDown{}, scrollTab{};  // +0x4f0, +0x500, +0x510
  aObject* upArrow = nullptr;     // +0x520
  aObject* downArrow = nullptr;   // +0x524
  int32_t field528 = 0;           // +0x528
  int32_t field52c = 0;           // +0x52c
  int32_t field530[7] = {};       // +0x530
  uint32_t nextTick = 0;          // +0x54c
  int32_t objectiveHeader = 0;    // +0x550
  int32_t skip = 0;               // +0x554
  int32_t ended = 0;              // +0x558
};
static_assert(sizeof(GuiRect) == 0x10, "GuiRect");
