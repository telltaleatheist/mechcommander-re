// MC1-238's probe: the briefing screen's mech blocks and briefing boxes (logistics/logbri.cpp, mrblock.cpp).
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

#include "Lib/Heap.h"
#include "Object/cmponent.h"
#include "Vfx/vfx.h"
#include "gui/asystem.h"
#include "gui/atimer.h"
#include "gui/events.h"
#include "gui/winput.h"
#include "logistics/logbri.h"
#include "logistics/loggen.h"
#include "logistics/logistics.h"
#include "logistics/mrblock.h"
#include "logistics/ticker.h"
#include "mission/mission.h"
#include "Sound/soundsys.h"
#include <string>
#include "mission/scenario.h"

#define PROBE extern "C" __attribute__((visibility("default")))

namespace {
std::vector<int32_t> bsLog;
BriefingScreen* bsScreen = nullptr;
ScrollPane* bsPane = nullptr;
std::vector<BriefingBox*> bsBoxes;

LogMech* mechAt(int32_t i) {
  LogMech* m = logFields.mechsB != nullptr ? logFields.mechsB->head : nullptr;
  for (; i > 0 && m != nullptr; --i) m = m->next;
  return m;
}
LogVehicle* vehicleAt(int32_t i) {
  LogVehicle* v = logFields.vehiclesB != nullptr ? logFields.vehiclesB->head : nullptr;
  for (; i > 0 && v != nullptr; --i) v = v->next;
  return v;
}
int32_t mechNo(LogMech* m) {
  int32_t i = 0;
  for (LogMech* p = logFields.mechsB->head; p != nullptr; p = p->next, ++i)
    if (p == m) return i;
  return -1;
}
int32_t vehicleNo(LogVehicle* v) {
  int32_t i = 0;
  for (LogVehicle* p = logFields.vehiclesB->head; p != nullptr; p = p->next, ++i)
    if (p == v) return i;
  return -1;
}
int32_t parentKind(aObject* o) {
  if (o == nullptr) return 0;
  if (o == static_cast<aObject*>(bsScreen)) return 1;
  if (o == static_cast<aObject*>(bsPane)) return 2;
  return 3;
}
}  // namespace

// The screen (a 0x380 by 0x1e0 port; 0x5c8 bytes), its slot picture (0x34 by 0x2e, one color), the 12 slot rectangles
// (left, top, right, bottom), the mech pane; the hooks logged. The sounds are logged by the caller's hooks.
PROBE void probe_bs_setup(const int32_t* rects, int32_t slotColor) {
  bsLog.clear();
  bsBoxes.clear();
  void* mem = lObject::newBlock(sizeof(BriefingScreen), 0x5c8);
  bsScreen = ::new (mem) BriefingScreen();
  bsScreen->lObject::init(0, 0, 0x380, 0x1e0, nullptr, nullptr);
  auto* slot = new lPort;
  slot->init(0x34, 0x2e, -1);
  VFX_pane_wipe(slot->frame(), slotColor);
  bsScreen->slotPort = slot;
  for (int32_t i = 0; i < 12; ++i)
    bsScreen->slots[i] = GuiRect{rects[4 * i], rects[4 * i + 1], rects[4 * i + 2], rects[4 * i + 3]};
  bsPane = new ScrollPane;
  bsPane->init(0xd0, 0x100, 0x10, 0x20, static_cast<lPort*>(nullptr));
  bsScreen->addChild(bsPane);
  bsScreen->mechPane = bsPane;
  logFields.briefingScreen = bsScreen;
  briefingHooks.sendAddMech = [](LogMech* m, int32_t r, int32_t c) { bsLog.insert(bsLog.end(), {53, mechNo(m), r, c}); };
  briefingHooks.sendAddVehicle = [](LogVehicle* v, int32_t r, int32_t c) {
    bsLog.insert(bsLog.end(), {54, vehicleNo(v), r, c});
  };
  briefingHooks.sendRemoveForce = [](int32_t r, int32_t c) { bsLog.insert(bsLog.end(), {55, r, c}); };
  briefingBoxHooks.setInventory = [](void*, ScrollPane*) { bsLog.insert(bsLog.end(), {56}); };
  briefingBoxHooks.mechDrawBackground = [](void*, int32_t row, lPort*) { bsLog.insert(bsLog.end(), {57, row}); };
  briefingBoxHooks.vehicleDrawBackground = [](void*, int32_t row, lPort*) { bsLog.insert(bsLog.end(), {58, row}); };
  logGenHooks.playSample = [](uint32_t bite) {
    bsLog.insert(bsLog.end(), {7, int32_t(bite)});
    return int32_t(-1);
  };
  eventHooks.playBettySample = [](int32_t sample) { bsLog.insert(bsLog.end(), {59, sample}); };
}

// What is set before a call: 0 curDeployTonnage, 1 maxDeployTonnage, 2 noTonnageLimit, 3 a slot flag (i), 4 a slot's mech,
// 5 its vehicle, 6 field4c8, 7 the drag state (i: 0 dragging, 1 pressed, 2 fromSlot), 8 a key held (i: the vk).
PROBE void probe_bs_set(int32_t what, int32_t i, int32_t value) {
  switch (what) {
    case 0: curDeployTonnage = value; break;
    case 1: maxDeployTonnage = value; break;
    case 2: logFields.noTonnageLimit = value; break;
    case 3: logFields.deploySlot[i] = value; break;
    case 4: logFields.deployedMech[i][0] = value; break;
    case 5: logFields.deployedMech[i][1] = value; break;
    case 6: bsScreen->field4c8 = value; break;
    case 7:
      (&mechBriefDrag.dragging)[i] = value;
      break;
    case 8: winput::key(uint8_t(i), 0, false, value != 0); break;
    default: break;
  }
}

// A mech's (kind 0) or vehicle's (1) field by the original's offset (the port's structures are laid out for 64 bits).
PROBE void probe_bs_poke(int32_t kind, int32_t index, int32_t offset, int32_t value, int32_t) {
  float f;
  std::memcpy(&f, &value, 4);
  if (kind == 0) {
    LogMech* m = mechAt(index);
    switch (offset) {
      case 0x84: m->field84 = value; break;
      case 0xb4: m->pilot = value; break;
      case 0x24: m->curTonnage = f; break;
      case 0x240: m->condition = f; break;
      case 0xac: m->freeTonnage = f; break;
      case 0xb0: m->weaponTonnage = f; break;
      case 0x78: m->deployed = value; break;
      default: m->part[offset - 0xc8] = uint8_t(value); break;
    }
  } else {
    LogVehicle* v = vehicleAt(index);
    if (offset == 0x84) v->field84 = value;
    if (offset == 0x24) v->curTonnage = f;
    if (offset == 0x78) v->deployed = value;
  }
}

// A briefing box for a mech (index) or a vehicle (index), kept in the mech's or vehicle's +0x90.
PROBE void probe_bs_box(int32_t mech, int32_t vehicle) {
  auto* box = new BriefingBox;
  LogMech* m = mech >= 0 ? mechAt(mech) : nullptr;
  LogVehicle* v = vehicle >= 0 ? vehicleAt(vehicle) : nullptr;
  box->init(m, v);
  (m != nullptr ? m->briefingBox : v->briefingBox) = box;
  bsBoxes.push_back(box);
}

// A block for a mech or a vehicle in the screen (owner 0) or the mech pane (1) at (x, y).
PROBE void probe_bs_block(int32_t mech, int32_t vehicle, int32_t owner, int32_t x, int32_t y) {
  auto* block = new MechBriefBlock;
  lObject* parent = owner == 0 ? static_cast<lObject*>(bsScreen) : static_cast<lObject*>(bsPane);
  if (mech >= 0)
    block->init(mechAt(mech), parent, x, y);
  else
    block->init(vehicleAt(vehicle), parent, x, y);
}

// An event to the block of mech m (or vehicle v).
PROBE void probe_bs_event(int32_t mech, int32_t vehicle, int32_t type, int32_t x, int32_t y, int32_t key) {
  aEvent e;
  e.type = type, e.x = x, e.y = y, e.key = uint8_t(key);
  aObject* block = mech >= 0 ? static_cast<aObject*>(static_cast<MechBriefBlock*>(mechAt(mech)->field24c))
                             : static_cast<aObject*>(static_cast<MechBriefBlock*>(vehicleAt(vehicle)->field0c8));
  block->handleEvent(&e);
}

// The box of mech m (or vehicle v): 0 drawBackground, 1 draw, 2 handleEvent (type, x, y).
PROBE void probe_bs_boxcall(int32_t mech, int32_t vehicle, int32_t call, int32_t type, int32_t x, int32_t y) {
  auto* box = static_cast<BriefingBox*>(mech >= 0 ? mechAt(mech)->briefingBox : vehicleAt(vehicle)->briefingBox);
  if (call == 0) box->drawBackground();
  if (call == 1) box->draw();
  if (call == 2) {
    aEvent e;
    e.type = type, e.x = x, e.y = y;
    box->handleEvent(&e);
  }
}

PROBE int32_t probe_bs_log(int32_t* out, int32_t cap, int32_t clear) {
  const auto n = int32_t(bsLog.size());
  for (int32_t i = 0; i < n && i < cap; ++i) out[i] = bsLog[size_t(i)];
  if (clear) bsLog.clear();
  return n;
}

// The state: the drag globals, the tonnages, the slots, the drag icon, the screen's and pane's children; per mech and
// vehicle the flags and where its blocks are; per pilot the deployed flag.
PROBE int32_t probe_bs_dump(int32_t* out, int32_t cap) {
  std::vector<int32_t> v;
  for (int32_t x : {mechBriefDrag.dragging, mechBriefDrag.pressed, mechBriefDrag.dragX, mechBriefDrag.dragY,
                    mechBriefDrag.fromSlot, curDeployTonnage, maxDeployTonnage})
    v.push_back(x);
  for (int32_t i = 0; i < 12; ++i) v.push_back(logFields.deployedMech[i][0]), v.push_back(logFields.deployedMech[i][1]);
  v.push_back(logFields.dragIcon != nullptr);
  if (logFields.dragIcon != nullptr) {
    v.push_back(logFields.dragIcon->x()), v.push_back(logFields.dragIcon->y());
    v.push_back(parentKind(logFields.dragIcon->parent));
  }
  v.push_back(bsScreen->shownBox != nullptr);
  v.push_back(bsScreen->numberOfChildren());
  v.push_back(bsPane->numberOfChildren());
  auto block = [&](aObject* b) {
    v.push_back(b != nullptr);
    if (b != nullptr) v.push_back(parentKind(b->parent)), v.push_back(b->x()), v.push_back(b->y());
  };
  for (LogMech* m = logFields.mechsB->head; m != nullptr; m = m->next) {
    v.push_back(m->deployed), v.push_back(m->briefingBox != nullptr);
    block(static_cast<MechBriefBlock*>(m->field24c));
  }
  for (LogVehicle* x = logFields.vehiclesB->head; x != nullptr; x = x->next) {
    v.push_back(x->deployed), v.push_back(x->briefingBox != nullptr);
    block(static_cast<MechBriefBlock*>(x->field0c8));
  }
  for (LogWarrior* w = logFields.warriorsB->head; w != nullptr; w = w->next) v.push_back(w->deployed);
  const auto n = int32_t(v.size());
  for (int32_t i = 0; i < n && i < cap; ++i) out[i] = v[size_t(i)];
  return n;
}

// The screen's pixels (0), the drag icon's (1); how many bytes (-1: none).
PROBE int32_t probe_bs_pixels(int32_t which, uint8_t* out) {
  aPort* port = which == 0 ? static_cast<aPort*>(bsScreen->lport())
                           : logFields.dragIcon != nullptr ? static_cast<aPort*>(logFields.dragIcon->lport()) : nullptr;
  if (port == nullptr || port->bitmap() == nullptr || port->bitmap()->buffer == nullptr) return -1;
  const int32_t n = port->width() * port->height();
  std::memcpy(out, port->bitmap()->buffer, size_t(n));
  return n;
}

// Whether a drag of mech i from the pane is refused (the dialog's cases) or runs past what the original can do: 0 no, 1 an
// item of form 4 is hit, 2 a part byte is 0, 3 no item of form 4 (the original reads address 0x38).
PROBE int32_t probe_bs_refusal(int32_t mech) {
  LogMech* m = mechAt(mech);
  LogInventoryItem* item = m->inventory->head;
  while (item != nullptr && MasterComponentList[item->masterId].form != 4) item = item->next;
  if (item == nullptr) return 3;
  if (item->stats->hit != 0) return 1;
  for (int32_t off : {0x101, 0x103, 0x105, 0x107, 0x109, 0x10b, 0x10d, 0x10f})
    if (m->part[off - 0xc8] == 0) return 2;
  return 0;
}

LogWarrior* warriorAtIndex(int32_t i) {
  LogWarrior* w = logFields.warriorsB != nullptr ? logFields.warriorsB->head : nullptr;
  for (; i > 0 && w != nullptr; --i) w = w->next;
  return w;
}

// Warrior i's health (what 0: the float's bits), picture (1: pane0.tga) and callsign (2: value picks the text); a mech's
// warrior (3: mech i, warrior value; -1 none) and name (4: vehicle i's name, value picks the text).
PROBE void probe_bs_warrior(int32_t what, int32_t i, int32_t value) {
  static const char* texts[] = {"Ace", "Bear", "Cat", "Zed", "Fox", "Z"};
  if (what == 0) std::memcpy(&warriorAtIndex(i)->health, &value, 4);
  if (what == 1) warriorAtIndex(i)->picture = const_cast<char*>("pane0.tga");
  if (what == 2) warriorAtIndex(i)->callsign = const_cast<char*>(texts[value % 6]);
  if (what == 3) mechAt(i)->warrior = value < 0 ? nullptr : warriorAtIndex(value);
  if (what == 4) vehicleAt(i)->name = const_cast<char*>(texts[value % 6]);
}

PROBE void probe_bs_call(int32_t which) {
  if (which == 0) bsScreen->setUpDeploy();
  if (which == 1) bsScreen->calcTonnages();
  if (which == 2) bsScreen->drawTonnageBar();
}

PROBE void probe_bs_free() {
  auto drop = [](aObject* o) {
    if (o == nullptr) return;
    if (o->parent != nullptr) o->parent->removeChild(o);
    delete o;
  };
  for (LogMech* m = logFields.mechsB->head; m != nullptr; m = m->next) {
    drop(static_cast<MechBriefBlock*>(m->field24c));
    m->field24c = nullptr;
    drop(static_cast<BriefingBox*>(m->briefingBox));
    m->briefingBox = nullptr;
  }
  for (LogVehicle* v = logFields.vehiclesB->head; v != nullptr; v = v->next) {
    drop(static_cast<MechBriefBlock*>(v->field0c8));
    v->field0c8 = nullptr;
    drop(static_cast<BriefingBox*>(v->briefingBox));
    v->briefingBox = nullptr;
  }
  bsScreen->shownBox = nullptr;
}

PROBE int32_t probe_bs_kids() { return bsScreen->numberOfChildren() * 100 + bsPane->numberOfChildren(); }

// A new content port for the scroll pane of mech i's briefing box (the repair block's setInventory makes it in the game).
PROBE void probe_bs_content(int32_t mech, int32_t w, int32_t h, const uint8_t* pixels) {
  auto* box = static_cast<BriefingBox*>(mechAt(mech)->briefingBox);
  auto* port = new lPort;
  port->init(w, h, -1);
  std::memcpy(port->bitmap()->buffer, pixels, size_t(w) * size_t(h));
  box->pane->setDisplayPort(port, 1, 0);
}

// Logistics::init's fade table (0x00794738): 256 bytes the shading maps the colors through.
PROBE void probe_bs_fade(const uint8_t* table) {
  static uint8_t kept[256];
  std::memcpy(kept, table, 256);
  logisticFadeTable = kept;
}

// The mech pane's full port (width, height) and its children.
PROBE void probe_bs_paneinfo(int32_t* out) {
  lPort* full = bsPane->fullPort;
  out[0] = full != nullptr ? full->width() : -1;
  out[1] = full != nullptr ? full->height() : -1;
  out[2] = bsPane->numberOfChildren();
  out[3] = int32_t(bsPane->scrollPos * 1000);
}

// ---- MC1-239: the whole briefing screen (test_logistics_briefscreen.py) ----

namespace {
BriefingScreen* fsScreen = nullptr;
lObject* fsWindow = nullptr;
std::vector<int32_t> fsLog;
char fsMp[0x400];
aObject* fsSaved = nullptr;
int32_t fsChannel = 0, fsTeam = 0, fsHome = 0, fsSlot = 0;
std::string fsMission, fsName;

void fsPush(std::initializer_list<int32_t> v) { fsLog.insert(fsLog.end(), v); }
}  // namespace

PROBE void probe_s12_world(const char* terrain, const char* mission, int32_t skip) {
  if (application == nullptr && (skip & 8) == 0) application = new aSystem;
  std::strncpy(terrainPath, terrain, sizeof terrainPath - 1);
  fsMission = mission;
  logFields.missionName = fsMission.c_str();
  logFields.movieName = nullptr;
  if (fsWindow == nullptr && (skip & 1) == 0) {
    fsWindow = new lObject;
  }
  events.screenWindow = fsWindow;
  if (logFields.ticker == nullptr && (skip & 2) == 0) {
    logFields.ticker = new Ticker;
    logFields.ticker->setFont(guiFonts.redFont);
  }
  static char* scenarioList[1] = {const_cast<char*>("scenario")};
  static Mission fsMissionObject;
  if (events.mission == nullptr) events.mission = &fsMissionObject;
  events.mission->scenarios = scenarioList;
  events.mission->scenarioId = 0;
  auto& h = briefingScreenHooks;
  h.drawScreenButtons = []() { fsPush({60}); };
  h.setUpPurchaseScreen = [](int32_t a) { fsPush({61, a}); };
  h.setUpRepairScreen = [](int32_t a) { fsPush({62, a}); };
  h.setUpMainScreen = [](int32_t a) { fsPush({63, a}); };
  h.processCheatCode = [](int16_t a) { fsPush({64, a}); };
  h.checkExit = []() { fsPush({65}); };
  h.startScenario = [](char*) { fsPush({66}); };
  h.isChannelPlaying = [](int32_t c) {
    fsPush({67, c});
    return fsChannel;
  };
  h.showSessionScreen = [](int32_t s) { fsPush({75, s}); };
  h.removeLobbyTimers = []() { fsPush({76, 7, 76, 8}); };
  h.homeTeamCount = []() {
    fsPush({71});
    return fsHome;
  };
  h.team = []() { return fsTeam; };
  h.sendReadyForBattle = []() { fsPush({69}); };
  h.sendChat = [](uint32_t to, const char* text) {
    fsPush({70, int32_t(to), int32_t(std::strlen(text))});
    for (const char* c = text; *c != 0; ++c) fsPush({uint8_t(*c)});
  };
  h.localPlayerName = []() { return fsName.c_str(); };
  logGenHooks.updateDisplay = []() {
    fsPush({68});
    return int32_t(0);
  };
}
PROBE void probe_s12_hover(int32_t k, const char* pixels) {
  auto* port = new lPort;
  port->init(40, 12, -1);
  std::memcpy(port->bitmap()->buffer, pixels, 40 * 12);
  lPort** slot[4] = {&logFields.mainHover, &logFields.mainHoverMP, &logFields.purchaseHover, &logFields.repairHover};
  *slot[k] = port;
}
PROBE void probe_s12_mp(int32_t on, int32_t team, int32_t home, const char* name, int32_t channel) {
  events.MPlayer = on != 0 ? static_cast<void*>(fsMp) : nullptr;
  fsTeam = team, fsHome = home, fsName = name, fsChannel = channel;
}
PROBE void probe_s12_pos(int32_t i, uint32_t bits) {
  float f;
  std::memcpy(&f, &bits, sizeof f);
  if (i < 4)
    std::memcpy(&logFields.deploySlot[12 + i], &f, sizeof f);
  else
    logFields.mpPositionTail[i - 4] = f;
}
PROBE void probe_s12_make() {
  fsScreen = new BriefingScreen;
  fsScreen->init();
  fsSaved = logFields.currentScreen;
  logFields.currentScreen = fsScreen;
  fsLog.clear();
}
PROBE void probe_s12_call(int32_t which, int32_t arg) {
  switch (which) {
    case 0: fsScreen->drawBackground(); break;
    case 1: fsScreen->display(); break;
    case 2: fsScreen->destroy(); break;
    case 3: fsScreen->mpCalcTonnages(); break;
    case 4: fsScreen->setUpMission(); break;
    case 5: fsScreen->setUpOperation(); break;
    case 6: fsScreen->StopSmackerMovies(); break;
    case 7: fsScreen->ShowGUIWindow(arg); break;
    case 8: fsScreen->calcTonnages(); break;
    case 9: fsScreen->drawTonnageBar(); break;
    default: break;
  }
}
PROBE void probe_s12_event(int32_t type, int32_t x, int32_t y, int32_t key, int32_t wParam, int32_t scan) {
  aEvent e;
  e.type = type, e.x = x, e.y = y, e.key = uint8_t(key), e.wParam = uint32_t(wParam), e.scanCode = int16_t(scan);
  fsScreen->handleEvent(&e);
}
PROBE void probe_s12_misc(int32_t what, int32_t value) {
  switch (what) {
    case 0: events.cheatsOn = value; break;
    case 1: shell.movieOver = value; break;
    case 2: InDemo = value; break;
    case 3: fsScreen->field4c8 = value; break;
    case 4: ResourcePoints = value; break;
    case 5: logFields.movieRequested = value; break;
    case 6: fsScreen->field5c8 = value; break;
    case 7: fsScreen->movieSeen = value; break;
    case 8: fsScreen->chatTimer = value; break;
    case 9: (void)winput::asyncKeyState(value); break;
    default: break;
  }
}
PROBE int32_t probe_s12_dump(int32_t* out) {
  const BriefingScreen* s = fsScreen;
  int32_t n = 0;
  for (int32_t v : {s->state, s->mechCount, s->movieSeen, s->field4c8, s->chatTimer, s->chatBlinking, s->field4d4, s->field5c8,
                    s->showing, curDeployTonnage, ResourcePoints, shell.movieOver, logFields.movieRequested,
                    int32_t(s->missionPort != nullptr), int32_t(s->movieEndPort != nullptr), int32_t(s->slotPort != nullptr),
                    int32_t(s->chatBlinkPort != nullptr), int32_t(s->chatRegularPort != nullptr), int32_t(s->mechIndex != nullptr),
                    int32_t(s->smack != nullptr), int32_t(s->movieWindow != nullptr), int32_t(s->shownBox != nullptr)})
    out[n++] = v;
  return n;
}
PROBE int32_t probe_s12_pixels(uint8_t* out) {
  aPort* port = fsScreen->lport();
  if (port == nullptr || port->bitmap() == nullptr || port->bitmap()->buffer == nullptr) return -1;
  const int32_t n = port->width() * port->height();
  std::memcpy(out, port->bitmap()->buffer, size_t(n));
  return n;
}
PROBE int32_t probe_s12_timers(int32_t* out) {
  int32_t n = 0;
  aTimerManager* m = application->timerManager;
  for (int32_t i = 0; i < m->count; ++i)
    if (m->timers[i] != nullptr && m->timers[i]->object == fsScreen) out[n++] = m->timers[i]->id;
  return n;
}
PROBE int32_t probe_s12_ticker(char* out) {
  std::strcpy(out, logFields.ticker->text);
  return int32_t(std::strlen(out));
}
PROBE int32_t probe_s12_log(int32_t* out, int32_t cap) {
  int32_t n = int32_t(std::min<size_t>(fsLog.size(), size_t(cap)));
  for (int32_t i = 0; i < n; ++i) out[i] = fsLog[size_t(i)];
  fsLog.clear();
  return n;
}
PROBE void probe_s12_free() {
  logFields.currentScreen = fsSaved;
  if (fsScreen != nullptr) {
    delete fsScreen;
    fsScreen = nullptr;
  }
}

// L13 (docs/logistics.md): Logistics' screen switching, on the L12 world: the screens it switches between, the ports it slides
// and the calls its unported callees get, logged as the original's stand-ins log them.
namespace {
struct SessionStub : aObject {
  void ShowGUIWindow(int32_t show) override { fsPush({75, show}); }
};
lObject* s13Main = nullptr;
LogInvScreen* s13Purchase = nullptr;
LogInvScreen* s13Lab = nullptr;
lObject* s13Chat = nullptr;
lObject* s13NetWin = nullptr;
SessionStub* s13SessionPtr = nullptr;
#define s13Session (*s13SessionPtr)
lPort* s13From = nullptr;
lPort* s13To = nullptr;
uint32_t s13Clock = 0, s13Step = 100;
std::string s13NetName;
struct S13Saved {
  BriefingScreen* briefing;
  aObject* session;
  aObject* lobby;
  aObject* main;
  LogInvScreen* purchase;
  lObject* lab;
  LogChatWindow* chat;
  aObject* network;
  lPort* from;
  lPort* to;
} s13Saved;

uint32_t s13Hash(aObject* screen) {
  const int32_t n = screen->numberOfChildren();
  if (n == 0) return 0;
  auto* layer = static_cast<lObject*>(screen->child(n - 1));
  aPort* port = layer->lport();
  uint32_t h = 2166136261u;
  const int32_t count = port->width() * port->height();
  for (int32_t i = 0; i < count; ++i) h = (h ^ port->bitmap()->buffer[i]) * 16777619u;
  return h;
}
aObject* s13Screen(int32_t which) {
  aObject* all[] = {fsScreen, s13Purchase, s13Lab, s13Main, &s13Session};
  return all[which];
}
int32_t s13Kind(aObject* a) {
  if (a == nullptr) return 0;
  for (int32_t i = 0; i < 5; ++i)
    if (a == s13Screen(i)) return i + 1;
  return 6;
}
}  // namespace

PROBE void probe_s13_hooks() {
  auto& h = logScreenHooks;
  h.activateTgaPalette = [](const char* name) {
    fsPush({80, int32_t(std::strlen(name))});
    for (const char* c = name; *c != 0; ++c) fsPush({uint8_t(*c)});
  };
  h.counter = []() {
    const uint32_t c = s13Clock;
    s13Clock += s13Step;
    return c;
  };
  h.frequency = []() { return 1000u; };
  h.destroyMultiplayer = []() { fsPush({88}); };
  h.activateSession = [](aObject*, int32_t a) { fsPush({81, a}); };
  h.drawPurchaseBackground = [](LogInvScreen*) { fsPush({82}); };
  h.drawRepairBackground = [](LogInvScreen*) { fsPush({83}); };
  h.setUpInventory = [](LogInvScreen*, int32_t mode) { fsPush({84, mode}); };
  h.setUpPurchase = [](LogInvScreen*, int32_t mode) { fsPush({85, mode}); };
  h.selectMech = [](LogInvScreen*, LogMech* m) { fsPush({86, int32_t(m != nullptr)}); };
  h.selectVehicle = [](LogInvScreen*, LogVehicle* v) { fsPush({87, int32_t(v != nullptr)}); };
  missionHooks.deleteMultiPlayer = [](void*) { fsPush({89}); };
  briefingScreenHooks.showSessionScreen = [](int32_t show) { logFields.chatWindow->ShowGUIWindow(show); };
  briefingScreenHooks.removeLobbyTimers = []() {
    if (s13Purchase->timerOn != 0) {
      application->RemoveTimer(s13Purchase, 7);
      s13Purchase->timerOn = 0;
    }
    if (s13Lab->timerOn != 0) {
      application->RemoveTimer(s13Lab, 8);
      s13Lab->timerOn = 0;
    }
  };
  logGenHooks.updateDisplay = []() {
    fsPush({68, int32_t(s13Hash(logFields.currentScreen))});
    return int32_t(0);
  };
}

PROBE void probe_s13_ticker() {
  auto* port = new lPort;
  port->init(0x10, 0x10, -1);
  logFields.ticker->init(3, 3, 0xcd, 1, port);
}
PROBE void probe_s13_missionpath(const char* path) { std::strncpy(missionPath, path, sizeof missionPath - 1); }

// The screens (the briefing's is the L12 screen's), the two slide ports and the picture ports, as the original's.
PROBE void probe_s13_make() {
  if (s13SessionPtr == nullptr) s13SessionPtr = new SessionStub;
  s13Saved = {logFields.briefingScreen, logFields.sessionScreen, logFields.lobbyScreen, logFields.mainScreen,
              logFields.purchaseScreen, logFields.labScreen, logFields.chatWindow, logFields.networkWindow,
              logFields.transitionFrom, logFields.transitionTo};
  s13Main = new lObject;
  s13Main->lObject::init(0, 0, 0x100, 0x80, nullptr, nullptr);
  s13Purchase = new LogInvScreen;
  s13Purchase->lObject::init(0, 0, 0x100, 0x80, nullptr, nullptr);
  s13Lab = new LogInvScreen;
  s13Lab->lObject::init(0, 0, 0x100, 0x80, nullptr, nullptr);
  s13Chat = new lObject;
  s13Chat->lObject::init(0, 0, 0xe7, 0x40, nullptr, nullptr);
  s13NetWin = new lObject;
  s13NetWin->lObject::init(0, 0, 0x40, 0x20, nullptr, nullptr);
  s13Main->addChild(s13NetWin);
  s13From = new lPort;
  s13From->init(0x1ab, 0x16c, -1);
  s13To = new lPort;
  s13To->init(0x1ab, 0x16c, -1);
  s13Purchase->pane = s13Lab->pane = fsScreen->missionPane;
  logFields.briefingScreen = fsScreen;
  logFields.mainScreen = s13Main;
  logFields.purchaseScreen = s13Purchase;
  logFields.labScreen = s13Lab;
  logFields.sessionScreen = &s13Session;
  logFields.lobbyScreen = &s13Session;
  logFields.chatWindow = reinterpret_cast<LogChatWindow*>(s13Chat);
  logFields.networkWindow = s13NetWin;
  logFields.transitionFrom = s13From;
  logFields.transitionTo = s13To;
  fsLog.clear();
}

PROBE void probe_s13_pic(int32_t k, const char* pixels) {
  auto* port = new lPort;
  port->init(40, 12, -1);
  std::memcpy(port->bitmap()->buffer, pixels, 40 * 12);
  lPort** slot[] = {&logFields.mainPicture,     &logFields.mainPictureMP,  &logFields.briefingPicture, &logFields.briefingCurrent,
                    &logFields.purchasePicture, &logFields.purchaseCurrent, &logFields.repairPicture,  &logFields.repairCurrent};
  *slot[k] = port;
}
PROBE void probe_s13_ports(const char* from, const char* to) {
  std::memcpy(s13From->bitmap()->buffer, from, 0x1ab * 0x16c);
  std::memcpy(s13To->bitmap()->buffer, to, 0x1ab * 0x16c);
}
PROBE void probe_s13_missionname(const char* text) {
  if (text == nullptr || text[0] == 0) {
    logFields.missionName = nullptr;
    return;
  }
  const size_t n = std::strlen(text) + 1;
  char* copy = static_cast<char*>(logisticsHeap->malloc(uint32_t(n)));
  std::memcpy(copy, text, n);
  logFields.missionName = copy;
}
PROBE void probe_s13_set(int32_t what, int32_t value) {
  switch (what) {
    case 0: logFields.currentScreen = value < 0 ? nullptr : s13Screen(value); break;
    case 1: logFields.screenState = value; break;
    case 2: logFields.previousScreenState = value; break;
    case 3: logFields.inventoryMode = value; break;
    case 4: s13Purchase->timerOn = value; break;
    case 5: s13Lab->timerOn = value; break;
    case 6: s13Lab->field4cc = value; break;
    case 7: s13Lab->field4d0 = value; break;
    case 8: s13Step = uint32_t(value); s13Clock = 0; break;
    case 9: maxDeployTonnage = value; break;
    case 10: fsScreen->chatTimer = value; break;
    case 11: fsScreen->field4d4 = value; break;
    case 12: logFields.requiredAssigned = value; break;
    case 13: s13NetName = "scenario"; logFields.networkMission = value != 0 ? s13NetName.data() : nullptr; break;
    case 14: logFields.chatWindow = value != 0 ? reinterpret_cast<LogChatWindow*>(s13Chat) : nullptr; break;
    case 15:
      if (s13Chat->parent != nullptr) s13Chat->parent->removeChild(s13Chat);
      if (value != 0) fsScreen->addChild(s13Chat);
      break;
    default: break;
  }
}
PROBE void probe_s13_call(int32_t which, int32_t a, int32_t b) {
  Logistics log;
  switch (which) {
    case 0: log.showLogScreen(a, b); break;
    case 1: log.setUpMainScreen(a); break;
    case 2: log.setUpPurchaseScreen(a); break;
    case 3: log.drawScreenButtons(); break;
    case 4: log.setUpBriefingScreen(a); break;
    case 5: log.setUpSessionScreen(); break;
    case 6: log.setUpRepairScreen(a); break;
    case 7: log.getCurrentMission(); break;
    case 8: log.transition(s13From, s13To, a); break;
    default: break;
  }
}
PROBE int32_t probe_s13_dump(int32_t* out) {
  int32_t n = 0;
  const auto bits = [](float f) {
    int32_t v;
    std::memcpy(&v, &f, 4);
    return v;
  };
  for (int32_t v : {s13Kind(logFields.currentScreen), logFields.screenState, logFields.previousScreenState, s13Purchase->timerOn,
                    s13Lab->timerOn, fsScreen->chatTimer, fsScreen->field4d4, int32_t(fsScreen->shownBox != nullptr),
                    fsScreen->field5c8, maxDeployTonnage, fsScreen->showing, s13Purchase->showing, s13Lab->showing, s13Main->showing,
                    s13Chat->showing, s13Session.showing, int32_t(fsScreen->missionPort != nullptr),
                    fsScreen->missionPort != nullptr ? fsScreen->missionPort->width() : 0,
                    fsScreen->missionPort != nullptr ? fsScreen->missionPort->height() : 0})
    out[n++] = v;
  for (int32_t i = 0; i < 16; ++i) out[n++] = logFields.deploySlot[i];
  for (int32_t i = 0; i < 8; ++i) out[n++] = bits(logFields.mpPositionTail[i]);
  for (int32_t i = 0; i < 24; ++i)
    for (int32_t k = 0; k < 3; ++k) out[n++] = bits(logFields.dropOffset[i][k]);
  const char* name = logFields.missionName != nullptr ? logFields.missionName : "";
  for (int32_t i = 0; i < 40 && (i == 0 || name[i - 1] != 0); ++i) out[n++] = uint8_t(name[i]);
  out[n++] = int32_t(events.MPlayer != nullptr);
  out[n++] = s13Chat->parent == nullptr ? 0 : s13Kind(s13Chat->parent);
  out[n++] = s13NetWin->parent == nullptr ? 0 : s13Kind(s13NetWin->parent);
  out[n++] = logFields.ticker->parent == nullptr ? 0 : s13Kind(logFields.ticker->parent);
  return n;
}
PROBE int32_t probe_s13_pixels(int32_t which, uint8_t* out) {
  aPort* port = nullptr;
  if (which == 4) port = s13From;
  if (which == 5) port = s13To;
  if (which < 4) port = static_cast<lObject*>(s13Screen(which))->lport();
  if (port == nullptr || port->bitmap() == nullptr || port->bitmap()->buffer == nullptr) return -1;
  const int32_t n = port->width() * port->height();
  std::memcpy(out, port->bitmap()->buffer, size_t(n));
  return n;
}
PROBE int32_t probe_s13_timers(int32_t which, int32_t* out) {
  int32_t n = 0;
  aTimerManager* m = application->timerManager;
  for (int32_t i = 0; i < m->count; ++i)
    if (m->timers[i] != nullptr && m->timers[i]->object == s13Screen(which)) out[n++] = m->timers[i]->id;
  return n;
}
PROBE void probe_s13_detach() {
  for (aObject* a : {static_cast<aObject*>(logFields.ticker), static_cast<aObject*>(s13Chat), static_cast<aObject*>(s13NetWin)})
    if (a->parent != nullptr) a->parent->removeChild(a);
}
PROBE void probe_s13_free(int32_t which) {
  switch (which) {
    case 0:
      application->RemoveTimer(s13Purchase, 7);
      application->RemoveTimer(s13Lab, 8);
      delete s13Main;
      s13Main = nullptr;
      logFields.mainScreen = s13Saved.main;
      break;
    case 1: delete s13Purchase; s13Purchase = nullptr; logFields.purchaseScreen = s13Saved.purchase; break;
    case 2: delete s13Lab; s13Lab = nullptr; logFields.labScreen = s13Saved.lab; break;
    case 3: delete s13Chat; s13Chat = nullptr; logFields.chatWindow = s13Saved.chat; break;
    case 4: delete s13NetWin; s13NetWin = nullptr; logFields.networkWindow = s13Saved.network; break;
    case 5: s13From->destroy(); delete s13From; s13From = nullptr; logFields.transitionFrom = s13Saved.from; break;
    default:
      s13To->destroy();
      delete s13To;
      s13To = nullptr;
      logFields.transitionTo = s13Saved.to;
      logFields.lobbyScreen = s13Saved.lobby;
      logFields.sessionScreen = s13Saved.session;
      logFields.briefingScreen = s13Saved.briefing;
      logFields.networkMission = nullptr;
      logFields.requiredAssigned = 0;
      break;
  }
}
