#pragma once
#include <cstddef>
#include <cstdint>

class aObject;
class aCallback;

// FIX (A): docs/fixes.md (events).
struct aEvent {
  int32_t type = 0;           // +0x00
  aObject* object = nullptr;  // +0x04
  uint8_t left = 0;           // +0x08
  uint8_t middle = 0;         // +0x09
  uint8_t right = 0;          // +0x0a
  uint8_t alt = 0;            // +0x0b
  uint8_t ctrl = 0;           // +0x0c
  uint8_t shift = 0;          // +0x0d
  uint8_t key = 0;            // +0x0e
  int16_t scanCode = 0;       // +0x10
  int32_t x = 0;              // +0x14
  int32_t y = 0;              // +0x18
  uint32_t wParam = 0;        // +0x1c
  int32_t lParam = 0;         // +0x20
  int32_t field24 = 0;        // +0x24

  // MCX.EXE 2.99.7.2601 @ 0x006158c0 ?clear@aEvent@@QAEXXZ (aEvent::clear)
  void clear();
};

enum aEventType : int32_t {
  EVENT_LEFT_DOWN = 1,
  EVENT_RIGHT_DOWN = 3,
  EVENT_LEFT_UP = 4,
  EVENT_RIGHT_UP = 6,
  EVENT_MOUSE_MOVE = 7,
  EVENT_KEY_UP = 8,
  EVENT_KEY_DOWN = 9,
  EVENT_CHAR = 10,
  EVENT_PAINT = 0xc,
  EVENT_LEFT_DOUBLE = 0x10,
  EVENT_RIGHT_DOUBLE = 0x11,
  EVENT_TIMER = 0x13,
  EVENT_TEXT_FOCUS = 0x1e,
  EVENT_USER = 0x1400,
};

class Scenario;
struct MissionStandIn {
  int32_t state = 0;                 // +0x00
  aObject* resultsScreen = nullptr;  // +0x08
  int32_t field14 = 0;               // +0x14
  int32_t over = 0;                  // +0x44
};

// The real calls the hooks below default to. FIX (A): docs/fixes.md (EventHooks).
void eventPlayBetty(int32_t sample);  // SoundSystem::playBettySample 0x0073a5d0
int32_t interfaceCursorBase();        // theInterface 0x007ab1dc +0x28 (aSystem::SetCurrentCursor 0x006156c8)
void RevealAll();                     // 0x0073b1f0

struct EventHooks {
  void (*interfaceEvent)(aEvent* event) = nullptr;  // stands for InterfaceObject::handleEvent 0x006cc4c0
  void (*healAll)() = nullptr;  // stands for HealAll 0x006c88c0
  void (*deadEye)() = nullptr;  // stands for DeadEye 0x006c8a20
  void (*revealAll)() = ::RevealAll;  // stands for RevealAll 0x0073b1f0
  void (*playBettySample)(int32_t sample) = eventPlayBetty;  // stands for SoundSystem::playBettySample 0x0073a5d0
  int32_t (*interfaceCursorBase)() = ::interfaceCursorBase;  // reads theInterface 0x007ab1dc
  bool (*isTacticalMapObject)(aObject* object) = nullptr;  // inline in 0x00614910 (aSystem::grab)
};
extern EventHooks eventHooks;

struct EventState {
  aObject* screenWindow = nullptr;      // 0x007ab154
  void* theInterface = nullptr;         // 0x007ab1dc
  Scenario* scenario = nullptr;         // 0x00809404
  MissionStandIn* mission = nullptr;    // 0x008087a8
  void* MPlayer = nullptr;              // 0x007a9e2c
  int32_t turn = 0;                     // 0x007f09c0
  int32_t EventsToMissionResultsScreen = 0;  // 0x0080878c
  aObject* featureScreen = nullptr;     // 0x007ab1fc
  int32_t featureScreenDone = 0;        // 0x007ab200
  int32_t gamePaused = 0;               // 0x007ab160
  int32_t gameAsked = 0;                // 0x007ab164
  uint32_t scenarioResult = 0;          // 0x00809408
  char keySetting = 0;                  // 0x007ab158
  int32_t QueuePlayerOrders = 0;        // 0x007ab168
  int32_t cheatsOn = 0;                 // 0x0080879c
  int32_t drawTerrainGrid = 0;          // 0x00809f68
  int32_t displayProfileData = 0;       // 0x007ab140
  int32_t forceGatesClosed = 0;         // 0x007ab1e8
  aObject* versionDialog = nullptr;     // 0x007ab130
  int32_t recordClicks = 0;             // 0x007ab100
  int32_t FirstReturn = 0;              // 0x007ab228
  char CheatKey[128] = {};              // 0x007a9f0c
  uint32_t CheatPointer = 0;            // 0x007ab0e8
  int32_t CantTouchThis = 0;            // 0x007ab0f0
  int32_t CantBlowSalvage = 0;          // 0x007ab0f4
  int32_t BunnyStrikesOn = 0;           // 0x007ab0f8
  int32_t Duh = 0;                      // 0x007ab0fc
  int32_t oldMouseX = -1;               // 0x007a9ed0
  int32_t oldMouseY = -1;               // 0x007a9ed4
  int32_t leftMouseButtonDown = 0;      // 0x007aa998
  int32_t rightMouseButtonDown = 0;     // 0x007aa99c
  aCallback* mouseTrackerCallback = nullptr;  // 0x007ab1f8
  int32_t CurPlanet = 0;                // 0x00807fe8
  float scenarioTime = 0.0f;            // 0x007f09c4
  float actualTime = 0.0f;              // 0x008093f8
  int32_t scenarioEndTurn = -1;         // 0x007a1c2c
};
extern EventState events;

// Cheat_framegraph 0x00789f0c
extern const char Cheat_framegraph[];
extern const char Cheat_BunnyStrike[];
extern const char Cheat_HealAll[];
extern const char Cheat_DeadEye[];
extern const char Cheat_CantHitMe[];
extern const char Cheat_GetSalvage[];
extern const char Cheat_Reveal[];
extern const char Cheat_Duh[];

// MCX.EXE 2.99.7.2601 @ 0x00610fb0 ?handleEvent@@YAXPAVaEvent@@@Z (handleEvent)
void handleEvent(aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x006117c0 ?Cheat@@YAHPAD@Z (Cheat)
int32_t Cheat(const char* code);
// MCX.EXE 2.99.7.2601 @ 0x00611860 ?translateMessage@@YAJPAUHWND__@@IIJ@Z (translateMessage)
int32_t translateMessage(uint32_t message, uint32_t wParam, int32_t lParam);
// MCX.EXE 2.99.7.2601 @ 0x006127e0 ?CheckMouse@@YAXXZ (CheckMouse)
void CheckMouse();
// MCX.EXE 2.99.7.2601 @ 0x00616140 ?GetMessageCursorLoc@@YA?AUtagPOINT@@XZ (GetMessageCursorLoc)
void GetMessageCursorLoc(int32_t* x, int32_t* y);
// MCX.EXE 2.99.7.2601 @ 0x00610590 ?aPostMessage@@YAXPAVaObject@@J@Z (aPostMessage)
void aPostMessage(aObject* object, int32_t type);
// MCX.EXE 2.99.7.2601 @ 0x00610410 ?aRedrawScreen@@YAXXZ (aRedrawScreen)
void aRedrawScreen();
// MCX.EXE 2.99.7.2601 @ 0x00610f80 ?DestroyVersion@@YAXXZ (DestroyVersion)
void DestroyVersion();

class aCallback {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006157c0 ??0aCallback@@QAE@XZ (aCallback::aCallback)
  aCallback() { destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006157e0 ??1aCallback@@QAE@XZ (aCallback::~aCallback)
  ~aCallback() { destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00615770 ??2aCallback@@SAPAXI@Z (aCallback::operator new): from guiHeap
  static void* operator new(size_t size);
  // MCX.EXE 2.99.7.2601 @ 0x006157a0 ??3aCallback@@SAXPAX@Z (aCallback::operator delete)
  static void operator delete(void* block);
  // MCX.EXE 2.99.7.2601 @ 0x00615800 ?destroy@aCallback@@QAEXXZ (aCallback::destroy)
  void destroy() {
    execRoutine = nullptr;
    message = 0;
    target = nullptr;
  }
  // MCX.EXE 2.99.7.2601 @ 0x00615830 ?exec@aCallback@@UAEXXZ (aCallback::exec)
  virtual void exec();
  // MCX.EXE 2.99.7.2601 @ 0x006158a0 ?setMessage@aCallback@@UAEXPAVaObject@@J@Z (aCallback::setMessage)
  virtual void setMessage(aObject* object, int32_t type) {
    message = type;
    target = object;
  }
  // MCX.EXE 2.99.7.2601 @ 0x00615880 ?setExec@aCallback@@QAEXP6AXXZ@Z (aCallback::setExec)
  void setExec(void (*routine)()) { execRoutine = routine; }

  void (*execRoutine)() = nullptr;  // +0x04
  int32_t message = 0;              // +0x08
  aObject* target = nullptr;        // +0x0c
};

inline void freeCallback(aCallback* callback) {
  if (!callback) return;
  callback->aCallback::~aCallback();
  aCallback::operator delete(callback);
}
