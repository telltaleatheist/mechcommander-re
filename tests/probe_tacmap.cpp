// The tactical map's probe (tests/differential/test_tacmap.py, MC1-182 part 1): one TacticalMap whose children are spies
// (each logs the virtuals the map calls: delete, destroy, draw, handleEvent, ShowGUIWindow), its fields set from the
// test's numbers, and its part-1 functions run. The original's side stands for the same virtuals through a vtable of
// stubs; the timers and samples are observed through the application's timer table and TacticalMapHooks::sample.
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

#include "Camera/camera.h"
#include "Engine/font.h"
#include "Lib/Heap.h"
#include "Object/gameobj.h"
#include "Sound/radio.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "Terrain/terrmap.h"
#include "gui/abutton.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/atextbox.h"
#include "gui/atimer.h"
#include "gui/display.h"
#include "gui/events.h"
#include "ai/move.h"
#include "Vfx/vfx.h"

#ifdef _WIN32
#define PROBE extern "C" __declspec(dllexport)
#else
#define PROBE extern "C" __attribute__((visibility("default")))
#endif

namespace {
std::vector<int32_t> tmLog;  // records of four: code, id, a, b
void record(int32_t code, int32_t id, int32_t a = 0, int32_t b = 0) {
  tmLog.insert(tmLog.end(), {code, id, a, b});
}

struct Script {
  int32_t id = -1, gx = 0, gy = 0, w = 0, h = 0;
};

template <class B>
struct Spy : B {
  Script s;
  ~Spy() override { record(0, s.id); }
  void destroy() override { record(8, s.id); }
  void draw() override { record(0x40, s.id); }
  void handleEvent(aEvent* event) override { record(0x54, s.id, event->type, event->key); }
  void ShowGUIWindow(int32_t show) override { record(0xfc, s.id, show); }
  int32_t globalX() override { return s.gx; }
  int32_t globalY() override { return s.gy; }
  int32_t width() override { return s.w; }
  int32_t height() override { return s.h; }
};

struct SpyPort : aPort {
  int32_t id = -1;
  ~SpyPort() override {
    record(0, id);
    frameValue = nullptr;  // (the pane is the test's, not the heap's)
  }
  void destroy() override { record(4, id); }
};

// The map: its own globalX, globalY and width scripted (HideMe reads them); draw is the hook.
struct TmMap : TacticalMap {
  Script s;
  int32_t globalX() override { return s.gx; }
  int32_t globalY() override { return s.gy; }
  int32_t width() override { return s.w; }
};

alignas(TmMap) uint8_t tmMapStorage[sizeof(TmMap)];
TmMap* tmMap = nullptr;
TacticalMap* tmMapInit = nullptr;  // the map Terrain::init made, put back for Terrain::destroy
alignas(8) uint8_t tmInterface[0x100];
PANE tmPane;
WINDOW tmWindow;
BigGameObject tmObject;
_ObjectPosition tmPosition;
Camera tmEye;
Font tmFont;
SoundSystem tmSound;
RadioData tmRadio;
std::vector<int32_t> tmSamples;

constexpr int32_t kObjects = 35, kPorts = 10;
Script* tmScripts[kObjects] = {};

// The object slots, by id (the test's table names the same ones): where each lives in the map.
aObject** objectSlot(TacticalMap* m, int32_t id) {
  static aObject* chat;
  (void)chat;
  if (id < 4) return reinterpret_cast<aObject**>(&m->artilleryButtons[id]);
  if (id < 12) return &m->palButtons[id - 4];
  if (id < 16) return reinterpret_cast<aObject**>(&m->scrollButtons[id - 12]);
  switch (id) {
    case 16: return reinterpret_cast<aObject**>(&m->zoomInButton);
    case 17: return reinterpret_cast<aObject**>(&m->zoomOutButton);
    case 18: return &m->object7b4;
    case 19: return &m->object7b8;
    case 20: return reinterpret_cast<aObject**>(&m->videoWindow);
    case 21: return reinterpret_cast<aObject**>(&m->chatWindow);
    case 22: return reinterpret_cast<aObject**>(&m->text);
    case 23: return &m->object740;
    case 24: return &m->object75c;
    case 25: return &m->object798;
    case 26: return &m->object79c;
    case 27: case 28: case 29: return &m->objects7a0[id - 27];
    case 30: return &m->object7ac;
    case 31: return &m->object7b0;
    case 32: return &m->object584;
    case 33: return &m->object588;
    default: return &m->object58c;
  }
}
aPort** portSlot(TacticalMap* m, int32_t k) {
  switch (k) {
    case 0: return &m->port55c;
    case 1: return &m->mapPort;
    case 2: return &m->port564;
    case 3: return &m->port568;
    case 4: return &m->port56c;
    case 5: return &m->port570;
    default: return &m->ports574[k - 6];
  }
}

aObject* makeObject(int32_t id) {
  Script* script = nullptr;
  aObject* made;
  if (id < 4) {
    auto* o = new Spy<ArtilleryButton>;
    script = &o->s, made = o;
  } else if (id < 12) {
    auto* o = new Spy<aToolButton>;
    script = &o->s, made = o;
  } else if (id < 18) {
    auto* o = new Spy<aButton>;
    script = &o->s, made = o;
  } else if (id == 20) {
    auto* o = new Spy<VideoWindow>;
    script = &o->s, made = o;
  } else if (id == 21) {
    auto* o = new Spy<aChatWindow>;
    script = &o->s, made = o;
  } else if (id == 22) {
    auto* o = new Spy<aScrollTextObject>;
    script = &o->s, made = o;
  } else {
    auto* o = new Spy<aObject>;
    script = &o->s, made = o;
  }
  script->id = id;
  tmScripts[id] = script;
  return made;
}
}  // namespace

static UserHeap* tmHeap = nullptr;
static UserHeap* tmSharedHeap = nullptr;

// The map, made fresh: v[0..8] scale's bits, field510, baseScale's bits, zoom, scrollX, scrollY, field530, mapWidth,
// mapHeight; v[9..12] hidden, slide, savedX, savedY; v[13, 14] field7c0, field7c4; v[15..17] the map's globalX, globalY,
// width; v[18] the turn, v[19] MPlayer (0 none). present[0..34] which objects exist, ports[0..9] which ports (each a spy); the interface's step and edge wait
// are step and edge. withEye: the eye's position (eye[0..2]'s bits) or none; sound: 0 none, 1 a sound system.
PROBE void probe_tmap_setup(const int32_t* v, const int32_t* present, const int32_t* ports, int32_t step, int32_t edge,
                            const int32_t* eye, int32_t withSound, int32_t movie) {
  // Each map's children come from a heap of its own, made fresh (2500 maps of 35 windows would fill the shared 64 MB one);
  // probe_tmap_release puts the shared one back, which holds the map Terrain::init made.
  if (tmSharedHeap == nullptr) tmSharedHeap = guiHeap;
  delete tmHeap;
  tmHeap = new UserHeap;
  tmHeap->init(0x400000, "GuiHeap");
  guiHeap = tmHeap;
  if (!application) application = new aSystem;
  if (application->timerManager) {
    application->timerManager->destroy();
    aTimerManager::operator delete(application->timerManager);
  }
  application->timerManager = new aTimerManager;
  application->timerManager->Init();
  display.tickCount = [] { return 0u; };
  tmLog.clear();
  tmSamples.clear();
  tmMap = ::new (tmMapStorage) TmMap;
  float f;
  std::memcpy(&f, &v[0], 4), tmMap->scale = f;
  tmMap->field510 = v[1];
  std::memcpy(&f, &v[2], 4), tmMap->baseScale = f;
  tmMap->zoom = v[3];
  tmMap->scrollX = v[4];
  tmMap->scrollY = v[5];
  tmMap->field530 = v[6];
  tmMap->mapWidth = v[7];
  tmMap->mapHeight = v[8];
  tmMap->hidden = v[9];
  tmMap->slide = v[10];
  tmMap->savedX = v[11];
  tmMap->savedY = v[12];
  tmMap->field7c0 = v[13];
  tmMap->field7c4 = v[14];
  tmMap->s.gx = v[15], tmMap->s.gy = v[16], tmMap->s.w = v[17];
  for (int32_t id = 0; id < kObjects; ++id) *objectSlot(tmMap, id) = present[id] ? makeObject(id) : nullptr;
  for (int32_t k = 0; k < kPorts; ++k) {
    aPort** slot = portSlot(tmMap, k);
    if (!ports[k]) continue;
    auto* p = new SpyPort;
    p->id = 40 + k;
    *slot = p;
    if (k == 1) {
      tmWindow = WINDOW{};
      tmWindow.buffer = reinterpret_cast<uint8_t*>(&tmWindow);
      tmPane = PANE{&tmWindow, 0, 0, 1, 1};
      p->frameValue = &tmPane;
    }
  }
  if (Terrain::terrainTacticalMap != tmMap) tmMapInit = Terrain::terrainTacticalMap;
  Terrain::terrainTacticalMap = tmMap;
  std::memset(tmInterface, 0, sizeof tmInterface);
  int16_t word = int16_t(step);
  std::memcpy(tmInterface + 0xac, &word, 2);
  word = int16_t(edge);
  std::memcpy(tmInterface + 0xae, &word, 2);
  std::memset(tmInterface + 0x9c, 0x5a, 4);
  events.theInterface = tmInterface;
  if (eye) {
    std::memcpy(&tmEye.position.x, &eye[0], 4);
    std::memcpy(&tmEye.position.y, &eye[1], 4);
    std::memcpy(&tmEye.position.z, &eye[2], 4);
    ::eye = &tmEye;
  } else {
    ::eye = nullptr;
  }
  tmSound = SoundSystem{};
  tmRadio = RadioData{};
  tmRadio.movie = (movie & 1) ? &tmRadio : nullptr;
  tmRadio.smack = (movie & 1) ? &tmRadio : nullptr;
  if (tmMap->videoWindow) tmMap->videoWindow->movie = (movie & 2) ? &tmRadio : nullptr;
  tmSound.currentMessage = &tmRadio;
  soundSystem = withSound ? &tmSound : nullptr;
  tacticalMapHooks = TacticalMapHooks{};
  tacticalMapHooks.draw = [](TacticalMap*) { record(0x40, 99); };
  tacticalMapHooks.sound = [](uint32_t sample) { tmSamples.push_back(int32_t(sample)); };
  soundGame.stopMessageMovie = [](void*) { record(0x134, 98); };
  soundGame.deleteMessageMovie = [](void*) { record(0, 98); };
  soundGame.setStar = [](void*) { record(0x7403f0, 97); };
  events.turn = v[18];
  events.MPlayer = v[19] ? tmInterface : nullptr;
}

PROBE void probe_tmap_script(int32_t id, int32_t gx, int32_t gy, int32_t w, int32_t h) {
  if (id < 0 || id >= kObjects || !tmScripts[id]) return;
  tmScripts[id]->gx = gx, tmScripts[id]->gy = gy, tmScripts[id]->w = w, tmScripts[id]->h = h;
}

// The fields, by the setup's numbers (v[0..14]) then each artillery button's armed and the disabled and pushed
// words of the buttons (ids 0..17), the map's inside, the typeString and statusString tables' non-null bits, the
// interface's +0x9c word and the mapPort's pane's window, and what is left of each slot (1 present).
PROBE int32_t probe_tmap_state(int32_t* out) {
  int32_t n = 0;
  float f;
  f = tmMap->scale, std::memcpy(&out[n++], &f, 4);
  out[n++] = tmMap->field510;
  f = tmMap->baseScale, std::memcpy(&out[n++], &f, 4);
  out[n++] = tmMap->zoom;
  out[n++] = tmMap->scrollX;
  out[n++] = tmMap->scrollY;
  out[n++] = tmMap->field530;
  out[n++] = tmMap->mapWidth;
  out[n++] = tmMap->mapHeight;
  out[n++] = tmMap->hidden;
  out[n++] = tmMap->slide;
  out[n++] = tmMap->savedX;
  out[n++] = tmMap->savedY;
  out[n++] = tmMap->field7c0;
  out[n++] = tmMap->field7c4;
  for (int32_t id = 0; id < 4; ++id) out[n++] = tmMap->artilleryButtons[id] ? tmMap->artilleryButtons[id]->armed : -7;
  for (int32_t id = 0; id < 18; ++id) {
    aObject* o = *objectSlot(tmMap, id);
    if (!o) {
      out[n++] = -7, out[n++] = -7;
    } else if (id < 12) {
      out[n++] = static_cast<aButton*>(o)->disabled, out[n++] = static_cast<aToolButton*>(o)->pushed;
    } else {
      out[n++] = static_cast<aButton*>(o)->disabled, out[n++] = 0;
    }
  }
  out[n++] = tmMap->inside;
  for (int32_t i = 0; i < 5; ++i) out[n++] = typeString[i] != nullptr;
  for (int32_t i = 0; i < 4; ++i) out[n++] = statusString[i] != nullptr;
  std::memcpy(&out[n++], tmInterface + 0x9c, 4);
  out[n++] = tmMap->mapPort && tmMap->mapPort->frameValue ? tmMap->mapPort->frameValue->window->buffer != nullptr : -7;
  for (int32_t id = 0; id < kObjects; ++id) out[n++] = *objectSlot(tmMap, id) != nullptr;
  for (int32_t k = 0; k < kPorts; ++k) out[n++] = *portSlot(tmMap, k) != nullptr;
  out[n++] = tmMap->heapBlock7cc != nullptr;
  out[n++] = tmRadio.movie != nullptr;
  out[n++] = tmRadio.smack != nullptr;
  return n;
}

// The tables the destroy frees, filled with blocks (from the heap the exe's address 0 stands for: systemHeap).
PROBE void probe_tmap_strings(int32_t on) {
  for (char*& s : typeString) s = on ? static_cast<char*>(systemHeap->malloc(8)) : nullptr;
  for (char*& s : statusString) s = on ? static_cast<char*>(systemHeap->malloc(8)) : nullptr;
  tmMap->heapBlock7cc = on ? guiHeap->malloc(8) : nullptr;
}

PROBE int32_t probe_tmap_log(int32_t* out) {
  const int32_t n = int32_t(tmLog.size());
  std::memcpy(out, tmLog.data(), size_t(n) * 4);
  return n;
}

// The application's timers: count, then each one's object (the map 1, else 0), id, interval, event type, param,
// scenario-timed.
PROBE int32_t probe_tmap_timers(int32_t* out) {
  aTimerManager* m = application->timerManager;
  int32_t n = 0;
  out[n++] = m->count;
  for (int32_t i = 0; i < m->count; ++i) {
    aTimer* t = m->slot(i);
    out[n++] = t->object == tmMap ? 1 : 0;
    out[n++] = uint16_t(t->id);
    out[n++] = int32_t(t->interval);
    out[n++] = t->eventType;
    out[n++] = t->param;
    out[n++] = t->scenarioTimed;
  }
  return n;
}

PROBE void probe_tmap_clear_timers() { application->timerManager->RemoveTimers(tmMap); }

// fn 1 worldToTacMap(x, y, z bits, keep), 2 tacMapToWorld, 3 positionOnMap(x, y, z): out the vector's bits.
PROBE void probe_tmap_vector(int32_t fn, const int32_t* a, int32_t* out) {
  vector_3d v;
  std::memcpy(&v.x, &a[0], 4);
  std::memcpy(&v.y, &a[1], 4);
  std::memcpy(&v.z, &a[2], 4);
  if (fn == 1) tmMap->worldToTacMap(v, a[3]);
  if (fn == 2) tmMap->tacMapToWorld(v, a[3]);
  if (fn == 3) v = tmMap->positionOnMap(v);
  std::memcpy(&out[0], &v.x, 4);
  std::memcpy(&out[1], &v.y, 4);
  std::memcpy(&out[2], &v.z, 4);
}

// fn 4 scrollMap(a0, a1), 5 setScrollMapPosition(a0, a1), 6 centerOnObject (row a0, col a1), 7 toggleZoom,
// 8 GetVideoRect (out four ints), 9 activateArtillery(a0, a1), 10..13 TMCUp, TMCLeft, TMCDown, TMCRight (event type
// a0, wParam a1; object: the map), 14 TMCZoomIn, 15 TMCZoomOut, 16 HideMe(a0), 17 handleChatMessage, 18 destroy,
// 19 the destructor's fields (none), 20 resize, 21 enter, 22 leave.
PROBE void probe_tmap_call(int32_t fn, int32_t a0, int32_t a1, int32_t* out) {
  switch (fn) {
    case 4: tmMap->scrollMap(a0, a1); break;
    case 5: tmMap->setScrollMapPosition(a0, a1); break;
    case 6:
      tmPosition.row = a0, tmPosition.col = a1;
      tmObject.objPosition = &tmPosition;
      tmMap->centerOnObject(&tmObject);
      break;
    case 7: tmMap->toggleZoom(); break;
    case 8: {
      GuiRect r = tmMap->GetVideoRect();
      out[0] = r.left, out[1] = r.top, out[2] = r.right, out[3] = r.bottom;
      break;
    }
    case 9: tmMap->activateArtillery(a0, a1); break;
    case 10: case 11: case 12: case 13: {
      aEvent e;
      e.clear();
      e.type = a0;
      e.wParam = uint32_t(a1);
      void (*handlers[4])(aObject*, aEvent*) = {TMCUp, TMCLeft, TMCDown, TMCRight};
      handlers[fn - 10](tmMap, &e);
      break;
    }
    case 14: TMCZoomIn(); break;
    case 15: TMCZoomOut(); break;
    case 16: tmMap->HideMe(a0); break;
    case 17: {
      uint8_t message[16] = {};
      tmMap->handleChatMessage(uint32_t(a0), message);
      break;
    }
    case 18: tmMap->destroy(); break;
    case 20: tmMap->resize(a0, a1); break;
    case 21: tmMap->enter(); break;
    case 22: tmMap->leave(); break;
    default: break;
  }
}

// The font the video rect reads (lineFont): its height, scale's bits and scaled flag, in; out [0..2] after.
PROBE void probe_tmap_font(int32_t height, int32_t scaleBits, int32_t scaled, int32_t* out) {
  if (height >= 0) {
    tmFont.height = uint8_t(height);
    std::memcpy(&tmFont.scale, &scaleBits, 4);
    tmFont.scaled = scaled;
    lineFont = &tmFont;
  } else {
    out[0] = tmFont.height;
    std::memcpy(&out[1], &tmFont.scale, 4);
    out[2] = tmFont.scaled;
  }
}

PROBE int32_t probe_tmap_samples(int32_t* out) {
  const int32_t n = int32_t(tmSamples.size());
  std::memcpy(out, tmSamples.data(), size_t(n) * 4);
  return n;
}

// The map Terrain::init made put back (Terrain::destroy deletes it), and the events' globals this probe set cleared.
PROBE void probe_tmap_release() {
  guiHeap = tmSharedHeap;
  tmSharedHeap = nullptr;
  delete tmHeap;
  tmHeap = nullptr;
  if (tmMapInit) Terrain::terrainTacticalMap = tmMapInit;
  tmMapInit = nullptr;
  events.theInterface = nullptr;
  events.MPlayer = nullptr;
  soundSystem = nullptr;
  ::eye = nullptr;
  tacticalMapHooks = TacticalMapHooks{};
}

// A map made by its constructor, over storage of 0xcc bytes: out[0..] what the constructor sets (0x7404d0): the
// fields listed in the test, as the bits of the pointers (non-null 1) and the words.
PROBE int32_t probe_tmap_ctor(int32_t* out) {
  if (!application) application = new aSystem;
  std::memset(tmMapStorage, 0xcc, sizeof tmMapStorage);
  auto* m = ::new (tmMapStorage) TmMap;
  int32_t n = 0;
  out[n++] = m->field558;
  for (aPort* p : {m->port55c, m->mapPort, m->port564, m->port568, m->port56c, m->port570}) out[n++] = p != nullptr;
  out[n++] = m->videoWindow != nullptr;
  out[n++] = m->object798 != nullptr;
  out[n++] = m->object79c != nullptr;
  for (aObject* o : m->palButtons) out[n++] = o != nullptr;
  for (aButton* o : m->scrollButtons) out[n++] = o != nullptr;
  out[n++] = m->zoomInButton != nullptr;
  out[n++] = m->zoomOutButton != nullptr;
  out[n++] = m->watcher7e8.object != nullptr;
  out[n++] = m->text != nullptr;
  out[n++] = m->object740 != nullptr;
  out[n++] = m->field7f4;
  out[n++] = m->object7ac != nullptr;
  out[n++] = m->object7b0 != nullptr;
  out[n++] = m->field7fc;
  out[n++] = m->inside;
  out[n++] = m->field80c;
  out[n++] = m->object7b4 != nullptr;
  out[n++] = m->object7b8 != nullptr;
  out[n++] = m->chatWindow != nullptr;
  out[n++] = m->field7f8;
  m->~TmMap();
  tmMap = nullptr;
  return n;
}

PROBE void probe_tmap_arm(int32_t index, int32_t armed) {
  if (tmMap->artilleryButtons[index]) tmMap->artilleryButtons[index]->armed = armed;
}
