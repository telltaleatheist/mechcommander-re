// The interface's part 1 (src/iface/iface.cpp, MC1-190) for tests/differential/test_iface.py: InterfaceObject on
// a block of its own, the control bar and its lances, on test_gui.py's screen (probe_aobj_reset makes it).
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

#include "Object/comndr.h"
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
int32_t ifOurs = 1, ifSelected = -1;

struct IfMover : GameObject {
  int32_t disabled = 0;
  int32_t isDisabled() override { return disabled; }
};
Commander ifCommander;
MoverGroup ifGroups[4];
IfMover ifMovers[4][4];
SoundSystem ifSound;

void note(std::initializer_list<int32_t> entry) { ifLog.insert(ifLog.end(), entry); }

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

// The world: HomeCommander with four groups of up to four movers (ids given), the observers, no object list.
PROBE void probe_if_world(const int32_t* ids, const int32_t* counts) {
  ifCommander = Commander{};
  for (int32_t g = 0; g < 4; g++) {
    ifGroups[g].id = ids[g];
    ifGroups[g].numMovers = counts[g];
    for (int32_t m = 0; m < 4; m++) {
      ifMovers[g][m].disabled = 0;
      ifGroups[g].movers[m] = m < counts[g] ? &ifMovers[g][m] : nullptr;
    }
    ifCommander.groups[g] = &ifGroups[g];
  }
  HomeCommander = &ifCommander;
  objectList = nullptr;
  soundSystem = &ifSound;
  moveCallback = scrollCallback = nullptr;
  danceStep = 0, danceFrames = 0;
  ifLog.clear();
  ifOurs = 1, ifSelected = -1;
  interfaceHooks = InterfaceHooks{};
  interfaceHooks.mechIconSetId = [](FriendlyMechIcon* icon, int32_t partId) {
    icon->partId = partId;
    note({1, partId});
  };
  interfaceHooks.isSelected = [](int32_t partId) { return int32_t(partId == ifSelected); };
  interfaceHooks.isOurs = [](int16_t partId) {
    note({2, partId});
    return ifOurs;
  };
  interfaceHooks.deselectLance = [](MoverGroup* g) { note({3, g->id}); };
  interfaceHooks.parserRemoveLance = [](Parser*, MoverGroup* g) { note({4, g->id}); };
  interfaceHooks.parserRemovePart = [](Parser*, int32_t partId) { note({5, partId}); };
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
  for (int32_t v : f.fielde8) put(v);
  put(f.fieldf8);
  int32_t bits;
  std::memcpy(&bits, &f.fieldfc, 4);
  put(bits);
  std::memcpy(&bits, &f.field100, 4);
  put(bits);
  for (int32_t v : {f.field104, f.field108, f.field10c, f.field110}) put(v);
  put(f.field114 != nullptr);
  for (uint32_t k : f.keys) put(int32_t(k));
  put(f.field24c);
  put(f.salvageIcon != nullptr);
  for (aFloatHelp* t : f.tags) put(t != nullptr);
  put(f.field284);
  put(f.field288);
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
    case 10: bar->highlightId = a, bar->pressedId = b, ifSelected = c; return 0;
    case 11: bar->display(); return 0;
    case 12: return bar->InitLances();
    case 13: return bar->lances[a] != nullptr ? bar->lances[a]->getNumActiveMovers() : -9;
    case 14:
      if (bar->lances[a] != nullptr) bar->lances[a]->ShowTest();
      return 0;
    case 15: ifo->UpdateInterface(); return 0;
    case 16: ifMovers[a][b].disabled = c; return 0;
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
    case 20: ifOurs = a; return 0;
    case 21: return iconIndex(bar->GetButtonFromIndex(int16_t(a)));
    case 22: {
      alignas(8) static unsigned char parserStandIn[0x50];
      ifo->parser = a != 0 ? reinterpret_cast<Parser*>(parserStandIn) : nullptr;
      return 0;
    }
    case 23:
      ifo->selected[a] = b;
      ifo->numSelected = int16_t(c);
      return 0;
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
  interfaceHooks = InterfaceHooks{};
}
