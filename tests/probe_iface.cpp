// The interface (src/iface/iface.cpp, parser.cpp; MC1-190, MC1-214) for tests/differential/test_iface.py:
// InterfaceObject on a block of its own, the control bar, its buttons and lances, the selection and the parser, on
// test_gui.py's screen (probe_aobj_reset makes it), over 40 scripted units (parts 0x200 on) in MoverRoster.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

#include "Color/Color.h"
#include "Lib/Packet.h"
#include "Object/comndr.h"
#include "Object/mover.h"
#include "Object/objtype.h"
#include "Object/objevnt.h"
#include "Object/team.h"
#include "Object/warrior.h"
#include "gui/afont.h"
#include "gui/aport.h"
#include "gui/display.h"
#include "iface/parser.h"
#include "Object/gameobj.h"
#include "Object/group.h"
#include "Object/objque.h"
#include "Sound/soundsys.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/ahelp.h"
#include "iface/iface.h"

#if defined(_WIN32)
#define PROBE extern "C" __declspec(dllexport)
#else
#define PROBE extern "C" __attribute__((visibility("default")))
#endif

namespace {
alignas(InterfaceObject) unsigned char ifStore[sizeof(InterfaceObject)];
InterfaceObject* ifo = nullptr;
std::vector<int32_t> ifLog;
uint32_t ifTick = 0;

void note(std::initializer_list<int32_t> entry) { ifLog.insert(ifLog.end(), entry); }

// A unit whose virtuals answer as the test scripts them (the same on the original's side); orders and events logged.
struct IfUnit : Mover {
  ObjectType kind;
  int32_t disabled = 0, visible = 0, refit = 0, jump = 0;
  float refitPoints = 0, effect = 0;
  const char* name = nullptr;
  vector_3d where{};
  ObjectType* getObjectType() override { return &kind; }
  int32_t isDisabled() override { return disabled; }
  int32_t getWindowsVisible() override { return visible; }
  float getRefitPoints() override { return refitPoints; }
  float getTotalEffectiveness() override { return effect; }
  int32_t needsRefit(int32_t) override { return refit; }
  int32_t canJump() override { return jump; }
  const char* getIfaceName() override { return name; }
  vector_3d getPosition() override { return where; }
  int32_t handleEvent(ObjectEvent* e) override {
    note({0x24, partId, e->value, e->field54});
    return 0;
  }
  int32_t handleTacticalOrder(TacticalOrder order, int32_t priority, int32_t pack) override {
    int32_t w[4];
    std::memcpy(w, &order.wayPoints[0], 12);
    note({0x1e8, partId, order.code, order.target != nullptr ? order.target->partId : -1, order.attackKind,
          order.attackRange, order.field108, int32_t(order.fieldd8), order.fieldec, order.field124, w[0], w[1], w[2],
          priority, pack});
    order.destroy();
    return 0;
  }
};
constexpr int32_t kUnits = 40;
alignas(IfUnit) unsigned char ifUnitStore[kUnits][sizeof(IfUnit)];
alignas(MechWarrior) unsigned char ifPilotStore[kUnits][sizeof(MechWarrior)];
IfUnit* ifUnits[kUnits] = {};
MechWarrior* ifPilots[kUnits] = {};
char ifNames[4][16] = {"Alpha", "Bravo Two", "", "Hunchback IIC"};
char ifPictures[20][16];
alignas(ObjectQueue) unsigned char ifQueueStore[sizeof(ObjectQueue)];
Commander ifCommander;
MoverGroup ifGroups[4];
SoundSystem ifSound;
alignas(Palette) unsigned char ifPaletteStore[sizeof(Palette)];
aFont ifFont;
ObjectQueueNode ifLists[2] = {ObjectQueueNode("clan"), ObjectQueueNode("is")};  // the Clans', the Inner Sphere's
Team* ifTeam = nullptr;
std::vector<uint8_t> ifFades, ifFontData;

int32_t iconIndex(const aObject* o) {
  aMechBar* bar = ifo->mechBar;
  for (int32_t i = 0; i < 12; i++)
    if (bar->buttons[i] != nullptr && bar->buttons[i] == o) return i;
  return -1;
}
int32_t childKind(const aObject* o) {
  aMechBar* bar = ifo->mechBar;
  for (int32_t i = 0; i < 4; i++)
    if (bar->lances[i] != nullptr && bar->lances[i] == o) return 100 + i;
  const auto* icon = dynamic_cast<const FriendlyMechIcon*>(o);
  return icon != nullptr ? icon->partId : -1;
}
// A port's pixels: their CRC-32 (zlib's), -1 with none.
int32_t portSum(aPort* port) {
  if (port == nullptr || port->bitmap() == nullptr || port->bitmap()->buffer == nullptr) return -1;
  uint32_t crc = 0xffffffffu;
  const int32_t n = port->width() * port->height();
  for (int32_t i = 0; i < n; i++) {
    crc ^= port->bitmap()->buffer[i];
    for (int32_t b = 0; b < 8; b++) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return int32_t(~crc);
}
void objectState(aObject* o, std::vector<int32_t>& out) {
  out.push_back(o->x());
  out.push_back(o->y());
  out.push_back(o->width());
  out.push_back(o->height());
  out.push_back(o->depthValue);
  out.push_back(o->showing);
  out.push_back(o->numChildren);
  for (int32_t k = 0; k < o->numChildren; k++) out.push_back(childKind(o->childList[k]));
}
}  // namespace

// What the icons draw with: art.pak (its packets 10, 3 and 4), the white font, the palette's haze levels and fade
// tables (copied), the clock.
PROBE void probe_if_art(PacketFile* art, const uint8_t* font, int32_t fontSize, int32_t haze, const uint8_t* fades,
                        int32_t fadeSize) {
  artFile = art;
  ifFontData.assign(font, font + fontSize);
  ifFontData.resize(size_t(fontSize) + 0x10000);
  ifFont.data = ifFontData.data();
  for (int32_t i = 0; i < 0x100; i++) ifFont.colors[i] = uint8_t(i);
  guiFonts.whiteFont = &ifFont;
  auto* palette = ::new (ifPaletteStore) Palette;
  ifFades.assign(fades, fades + fadeSize);
  palette->numBitmapHazeLevels = haze;
  palette->fadeTables = ifFades.data();
  gamePalette = palette;
  display.tickCount = [] { return ifTick; };
}
PROBE void probe_if_tick(uint32_t tick) { ifTick = tick; }

// Unit k (part 0x200 + k), as test_iface.py's unit() lays it out; v[0] 0 leaves the part with no object.
PROBE void probe_if_unit(int32_t k, const int32_t* v) {
  auto f = [](int32_t bits) {
    float x;
    std::memcpy(&x, &bits, 4);
    return x;
  };
  if (ifUnits[k] == nullptr) {
    ifUnits[k] = ::new (ifUnitStore[k]) IfUnit;
    ifPilots[k] = ::new (ifPilotStore[k]) MechWarrior;
    ifUnits[k]->body = new MoverBodyLocation[8];
    ifUnits[k]->armor = new MoverArmorLocation[16];
  }
  for (int32_t n = 0; n < 20; n++) std::snprintf(ifPictures[n], sizeof ifPictures[n], "PILOT%02d.tga", n);
  IfUnit* u = ifUnits[k];
  MoverRoster[k] = v[0] != 0 ? u : nullptr;
  u->partId = 0x200 + k;
  u->objectClass = v[1];
  u->kind.iconNumber = v[2];
  u->numBodyLocations = int8_t(v[3]);
  u->status = v[4];
  u->numWeapons = uint8_t(v[5]);
  u->localMoverId = v[6];
  u->disabled = v[7], u->visible = v[8], u->refit = v[9], u->jump = v[10];
  u->refitPoints = f(v[11]), u->effect = f(v[12]);
  u->name = v[13] >= 0 ? ifNames[v[13]] : nullptr;
  MechWarrior* pilot = ifPilots[k];
  u->pilot = v[14] != 0 ? pilot : nullptr;
  pilot->wounds = f(v[15]);
  pilot->field34 = v[16];
  pilot->callsign = v[17] >= 0 ? ifNames[v[17]] : nullptr;
  pilot->picture = ifPictures[v[77]];
  u->where = vector_3d{f(v[18]), f(v[19]), f(v[20])};
  u->group = nullptr;
  u->field18c = -1;
  for (int32_t i = 0; i < 8; i++) {
    u->body[i].curStructure = f(v[21 + 3 * i]);
    u->body[i].maxStructure = uint8_t(v[22 + 3 * i]);
    u->body[i].state = uint8_t(v[23 + 3 * i]);
  }
  auto* armor = static_cast<MoverArmorLocation*>(u->armor);
  for (int32_t i = 0; i < 16; i++) {
    armor[i].cur = f(v[45 + 2 * i]);
    armor[i].max = uint8_t(v[46 + 2 * i]);
  }
}

// The mech lists SelectVisibleMechs reads (units ks[0..n) in that order, all in the Clans' list when clan, else
// the Inner Sphere's; the other empty) and homeTeam's alignment.
PROBE void probe_if_lists(const int32_t* ks, int32_t n, int32_t clan, int32_t alignment) {
  if (ifTeam == nullptr) ifTeam = new Team;
  ifTeam->alignment = alignment;
  homeTeam = ifTeam;
  ifLists[0].head = ifLists[1].head = nullptr;
  BaseObject** at = &ifLists[clan != 0 ? 0 : 1].head;
  for (int32_t i = 0; i < n; i++) {
    *at = ifUnits[ks[i]];
    at = &ifUnits[ks[i]]->queueNext;
  }
  *at = nullptr;
  clanMechList = &ifLists[0];
  innerSphereMechList = &ifLists[1];
}

// The world: HomeCommander with four groups (ids given) of up to four units (group g's unit m is 4g + m; its +0x188
// set), the object list (MoverRoster's parts only), no parser.
PROBE void probe_if_world(const int32_t* ids, const int32_t* counts) {
  ifCommander = Commander{};
  for (int32_t g = 0; g < 4; g++) {
    ifGroups[g] = MoverGroup{};
    ifGroups[g].id = ids[g];
    ifGroups[g].numMovers = counts[g];
    for (int32_t m = 0; m < 4; m++) {
      IfUnit* u = ifUnits[4 * g + m];
      ifGroups[g].movers[m] = m < counts[g] ? u : nullptr;
      if (m < counts[g]) u->group = &ifGroups[g];
    }
    ifGroups[g].point = counts[g] > 0 ? ifUnits[4 * g] : nullptr;
    ifCommander.groups[g] = &ifGroups[g];
  }
  HomeCommander = &ifCommander;
  objectList = reinterpret_cast<ObjectQueue*>(ifQueueStore);
  soundSystem = &ifSound;
  useSound = 0;  // (the test's original side stands in for its samples)
  moveCallback = scrollCallback = nullptr;
  danceStep = 0, danceFrames = 0;
  ifLog.clear();
  interfaceHooks = InterfaceHooks{};
}

// The interface made (the constructor only) and set as theInterface.
PROBE void probe_if_make() {
  ifo = ::new (ifStore) InterfaceObject;
  events.theInterface = ifo;
}
PROBE int32_t probe_if_init(const char* path) {
  std::strncpy(interfacePath, path, sizeof interfacePath - 1);
  return ifo->init();
}

// InterfaceObject's fields in the original's order; pointers as 0 or 1.
PROBE int32_t probe_if_fields(int32_t* out) {
  const InterfaceObject& f = *ifo;
  int32_t n = 0;
  auto put = [&](int32_t v) { out[n++] = v; };
  for (int32_t v : {f.field00, f.field04, f.field08, int32_t(f.numSelected), int32_t(f.field0e), f.viewDirection,
                    f.mapDirection, f.field18, int32_t(f.shuffleFrames), f.field20, f.field24, f.cursorBase})
    put(v);
  put(f.parser != nullptr);
  put(f.mechBar != nullptr);
  for (FriendlyMechIcon* r : f.reserve) put(r != nullptr ? r->partId : -1);
  for (int32_t v : {f.numReserve, f.field98}) put(v);
  put(f.tacMap != nullptr);
  for (int32_t v : {f.order, f.fielda4, int32_t(f.dragDistance), int32_t(f.scrollSpeed), int32_t(f.tacScrollSpeed),
                    int32_t(f.scrollStart), f.fieldb0, f.fieldb4})
    put(v);
  for (int32_t v : f.selected) put(v);
  for (MoverGroup* g : f.selectedLances) put(g != nullptr ? g->id : -1);
  put(f.numSelectedLances);
  int32_t bits;
  std::memcpy(&bits, &f.fieldfc, 4);
  put(bits);
  std::memcpy(&bits, &f.field100, 4);
  put(bits);
  for (int32_t v : {f.field104, f.field108, f.field10c, f.field110}) put(v);
  put(f.selectedEnemy != nullptr ? f.selectedEnemy->partId : -1);
  for (uint32_t k : f.keys) put(int32_t(k));
  put(f.field24c);
  put(f.salvageIcon != nullptr);
  for (aFloatHelp* t : f.tags) put(t != nullptr);
  put(f.field284);
  put(f.field288);
  // The parser: its subjects, its groups' ids, the counts, a path or none.
  if (const Parser* q = f.parser) {
    for (int32_t s : q->subjects) put(s);
    for (MoverGroup* g : q->groups) put(g != nullptr ? g->id : -1);
    put(q->numSubjects);
    put(q->numGroups);
    put(q->path != nullptr);
  }
  return n;
}

// The bar: its aBaseBar, dancing, its own object state; each button (part id, lance, active, placeX, step,
// field528, its object state); each lance (id, group, mover count, field4cc, its object state); the globals.
PROBE int32_t probe_if_bar(int32_t* out) {
  aMechBar* bar = ifo->mechBar;
  std::vector<int32_t> v;
  for (int32_t x : {int32_t(bar->maxButtons), bar->numButtons, bar->highlightId, bar->pressedId, bar->field10,
                    bar->buttonWidth, bar->buttonHeight, bar->field1c, bar->dancing})
    v.push_back(x);
  objectState(bar, v);
  for (FriendlyMechIcon* icon : bar->buttons) {
    if (icon == nullptr) {
      v.push_back(-1);
      continue;
    }
    for (int32_t x : {icon->partId, icon->lance, icon->active, icon->placeX, icon->step, icon->field528}) v.push_back(x);
    objectState(icon, v);
    v.push_back(icon->object != nullptr ? icon->object->partId : -1);
    for (int32_t x : {icon->flash, icon->numParts, icon->shapeX, icon->shapeY, int32_t(icon->lastDraw), icon->field530,
                      icon->field534})
      v.push_back(x);
    for (int32_t i = 0; i < 8; i++) v.push_back(icon->colors[i] | icon->changed[i] << 8 | icon->dirty[i] << 16);
    for (aPort* port : {icon->portValue, icon->savePort, icon->picture}) v.push_back(portSum(port));
  }
  for (LanceIcon* lance : bar->lances) {
    if (lance == nullptr) {
      v.push_back(-1);
      continue;
    }
    for (int32_t x : {lance->id, lance->group != nullptr ? lance->group->id : -1, lance->moverCount, lance->field4cc})
      v.push_back(x);
    objectState(lance, v);
  }
  for (int32_t x : {int32_t(danceStep), int32_t(danceFrames), int32_t(moveCallback != nullptr)}) v.push_back(x);
  std::memcpy(out, v.data(), v.size() * 4);
  return int32_t(v.size());
}

PROBE int32_t probe_if_log(int32_t* out) {
  std::memcpy(out, ifLog.data(), ifLog.size() * 4);
  const int32_t n = int32_t(ifLog.size());
  ifLog.clear();
  return n;
}

// One call (test_iface.py's OPS, in order); its result.
PROBE int32_t probe_if_op(int32_t op, int32_t a, int32_t b, int32_t c, int32_t d) {
  aMechBar* bar = ifo->mechBar;
  auto partOf = [](FriendlyMechIcon* icon) { return icon != nullptr ? icon->partId : -1; };
  switch (op) {
    case 0: return ifo->AddMech(a, b, c, d);
    case 1: ifo->ActivateMech(a); return 0;
    case 2: ifo->RemoveMech(a); return 0;
    case 3: return partOf(ifo->GetMechIconFromID(a));
    case 4: bar->PlaceButtons(a); return 0;
    case 5: DancingButtons(); return 0;
    case 6: return bar->RemoveButton(int16_t(a));
    case 7: return bar->RemoveButton(uint32_t(a));
    case 8: return partOf(bar->GetButtonFromID(a));
    case 9:
      if (FriendlyMechIcon* icon = bar->GetButtonFromID(a)) icon->field528 = b;
      return 0;
    case 10: bar->highlightId = a, bar->pressedId = b; return 0;
    case 11: bar->display(); return 0;
    case 12: return bar->InitLances();
    case 13: return bar->lances[a] != nullptr ? bar->lances[a]->getNumActiveMovers() : -9;
    case 14:
      if (bar->lances[a] != nullptr) bar->lances[a]->ShowTest();
      return 0;
    case 15: ifo->UpdateInterface(); return 0;
    case 16: ifUnits[4 * a + b]->disabled = c; return 0;
    case 17:
      if (a == 0) bar->cleanUp();
      else bar->DestroyLances();
      return 0;
    case 18: {
      LanceIcon* lance = bar->GetLanceIconFromID(a);
      for (int32_t i = 0; i < 4; i++)
        if (lance != nullptr && bar->lances[i] == lance) return i;
      return -1;
    }
    case 19: bar->resize(a, b); return 0;
    case 20: return ifo->IsSelected(a);
    case 21: return iconIndex(bar->GetButtonFromIndex(int16_t(a)));
    case 22:
      delete ifo->parser;
      ifo->parser = nullptr;
      if (a != 0) {
        ifo->parser = new Parser;
        ifo->parser->init();
      }
      return 0;
    case 23:
      ifo->selected[a] = b;
      ifo->numSelected = int16_t(c);
      return 0;
    case 24: ifo->SelectMech(a); return 0;
    case 25: ifo->DeselectMech(a); return 0;
    case 26: ifo->SelectEnemy(a); return 0;
    case 27:
      ifo->selectedEnemy = static_cast<GameObject*>(a != 0 ? MoverRoster[a - 0x200] : nullptr);
      ifo->DeselectEnemy();
      return 0;
    case 28: ifo->SelectLance(&ifGroups[a]); return 0;
    case 29: ifo->DeselectLance(&ifGroups[a]); return 0;
    case 30: ifo->ClearMechSelection(); return 0;
    case 31: return ifo->IsOurs(int16_t(a));
    case 32: return ifo->JumperSelected();
    case 33: return ifo->AnySelected(a);
    case 34: ifo->setPoint(a, b); return 0;
    case 35: return ifo->IsSelected(&ifGroups[a]);
    case 36: return ifo->parser->AddSubject(a, b);
    case 37: return ifo->parser->AddSubject(&ifGroups[a], b);
    case 38: ifo->parser->RemoveSubject(a); return 0;
    case 39: ifo->parser->RemoveSubject(&ifGroups[a]); return 0;
    case 40: return ifo->parser->IsSubject(a);
    case 41: return ifo->parser->IsSubject(&ifGroups[a]);
    case 42: ifo->parser->ClearSubjects(); return 0;
    case 43: return ifo->parser->GetSubject(int16_t(a));
    case 44: {  // an order (code a, at unit b or none, attack kind c), sent sorted or not (d)
      TacticalOrder order;
      order.init();
      order.init(0, a, 0);
      order.target = static_cast<GameObject*>(b != 0 ? MoverRoster[b - 0x200] : nullptr);
      order.attackKind = c;
      const int32_t r = ifo->parser->SendTacOrder(order, d);
      order.destroy();
      return r;
    }
    case 45: case 46: case 47: case 48: {  // button a: draw, display, enter, leave
      FriendlyMechIcon* icon = bar->GetButtonFromIndex(int16_t(a));
      if (icon == nullptr) return -1;
      if (op == 45) icon->draw();
      else if (op == 46) icon->display();
      else if (op == 47) icon->enter();
      else icon->leave();
      return 0;
    }
    case 49: ifTick = uint32_t(a); return 0;
    case 50: {  // button a's event: type b, the interface's order c, shift d
      FriendlyMechIcon* icon = bar->GetButtonFromIndex(int16_t(a));
      if (icon == nullptr) return -1;
      ifo->order = c;
      aEvent event{};
      event.type = b;
      event.shift = d;
      mechIconHandleEvent(icon, &event);
      return 0;
    }
    case 51: {  // button a's box: color b, its corners -1
      FriendlyMechIcon* icon = bar->GetButtonFromIndex(int16_t(a));
      if (icon == nullptr) return -1;
      icon->drawBox(uint8_t(b), -1, -1, -1, -1);
      return 0;
    }
    case 52: bar->GetButtonFromIndex(int16_t(a))->flash = b; return 0;
    case 53: ifo->SelectVisibleMechs(); return 0;
    case 54: {  // a way point (a, b, c a float's bits), run d
      vector_3d point;
      std::memcpy(&point.x, &a, 4);
      std::memcpy(&point.y, &b, 4);
      std::memcpy(&point.z, &c, 4);
      return ifo->parser->AddObjectLoc(point, d);
    }
    case 55: ifo->parser->PatrolUp(); return 0;
    case 56: ifo->parser->TraverseUp(); return 0;
    default: return -99;
  }
}

// What the interface's destroy leaves; the world let go.
PROBE void probe_if_destroy() {
  if (ifo == nullptr) return;
  ifo->destroy();
  ifo->~InterfaceObject();
  ifo = nullptr;
  events.theInterface = nullptr;
  HomeCommander = nullptr;
  soundSystem = nullptr;
  useSound = 1;
  homeTeam = nullptr;
  clanMechList = innerSphereMechList = nullptr;
  objectList = nullptr;
  interfaceHooks = InterfaceHooks{};
}
