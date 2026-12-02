#pragma once
// The game's events (the original's G:\mcx\gui\Asystem.cpp): what the window's messages and the polled mouse become
// (aEvent), and where they go (handleEvent: the text box, the grabbed object, or the object under the cursor). The
// cheats typed on the keyboard. docs/input.md.
#include <cstddef>
#include <cstdint>

class aObject;  // the interface's objects: MC1-40
class aCallback;

// An event, as the original's (0x28 bytes there). clear() leaves wParam and lParam as they were (the original's
// callers then hand the stack's leftovers on: FIX (A), the port's callers start from zero).
struct aEvent {
  int32_t type = 0;           // +0x00 aEventType
  aObject* object = nullptr;  // +0x04 who gets it (handleEvent sets it)
  uint8_t left = 0;           // +0x08 the left button (non-zero down)
  uint8_t middle = 0;         // +0x09
  uint8_t right = 0;          // +0x0a
  uint8_t alt = 0;            // +0x0b
  uint8_t ctrl = 0;           // +0x0c
  uint8_t shift = 0;          // +0x0d
  uint8_t key = 0;            // +0x0e the virtual-key code, or the character
  int16_t scanCode = 0;       // +0x10 the scan code and the extended bit
  int32_t x = 0;              // +0x14 the cursor
  int32_t y = 0;              // +0x18
  uint32_t wParam = 0;        // +0x1c the message's; a text box's 7 gained, 8 lost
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
  EVENT_TEXT_FOCUS = 0x1e,  // wParam 7 gained, 8 lost
  EVENT_USER = 0x1400,      // a window message from 0x1400 on is its own event
};

// FIX (A), until MC1-40 ports aObject: the calls the shell makes on its objects, through their vtables in the
// original (the slot's offset with each). MC1-40 puts the virtual calls back and takes this away.
struct ObjectCalls {
  aObject* (*findObject)(aObject* object, int32_t x, int32_t y) = nullptr;  // +0x44 the child under x, y
  void (*handleEvent)(aObject* object, aEvent* event) = nullptr;            // +0x54
  void (*enter)(aObject* object) = nullptr;                                 // +0xa4 the cursor came in
  void (*leave)(aObject* object) = nullptr;                                 // +0xa8 the cursor left
  void (*startModal)(aObject* object, int32_t) = nullptr;                   // +0x80
  aObject* (*parent)(aObject* object) = nullptr;                            // the field at +0x474
  int32_t (*numberOfChildren)(aObject* object) = nullptr;                   // +0x34
  aObject* (*child)(aObject* object, int32_t which) = nullptr;              // +0x8c
  void (*display)(aObject* object) = nullptr;                               // +0x40
  void (*addChild)(aObject* object, aObject* child) = nullptr;              // +0x28
  void (*destroyAndDelete)(aObject* object) = nullptr;                      // +0x08, then the deleting destructor
  bool (*readable)(aObject* object) = nullptr;  // aPostMessage's IsBadReadPtr(object, 4) == 0
  // aMessageBox (0x4b0 bytes) made and initialized with the text (aMessageBox::init 0x00616660).
  aObject* (*makeMessageBox)(const char* text) = nullptr;
};
extern ObjectCalls objectCalls;

// Stand-ins for the game's Scenario and Mission (step 5): only the fields the shell reads, at their offsets there.
struct ScenarioStandIn {
  int32_t noise = 0;        // +0x29c the screen's static on
  int32_t noiseOdds = 0;    // +0x2a0 its odds, a percentage
  int32_t turnsA = 0;       // +0x2a4 with turnsB, the turns before Escape pauses
  int32_t turnsB = 0;       // +0x2a8
};
struct MissionStandIn {
  aObject* resultsScreen = nullptr;  // +0x08 the mission results screen, when up
  int32_t over = 0;                  // +0x44 -1: the mission ends
};

// The game's own work for the shell's keys and cheats, hooks until their steps (step 5): InterfaceObject's events,
// the cheats' actions, Betty's voice.
struct EventHooks {
  void (*interfaceEvent)(aEvent* event) = nullptr;  // InterfaceObject::handleEvent(theInterface, event)
  void (*healAll)() = nullptr;                      // HealAll
  void (*deadEye)() = nullptr;                      // DeadEye
  void (*revealAll)() = nullptr;                    // RevealAll
  void (*disableHomeTeamTargets)() = nullptr;       // disableHomeTeamTargets
  void (*killHomeTeamTargets)() = nullptr;          // killHomeTeamTargets
  void (*playBettySample)(int32_t sample) = nullptr;  // SoundSystem::playBettySample(soundSystem, sample)
  // theInterface's +0x28: the first of its own cursors (SetCurrentCursor's 0xf, 0x10, 0x11 count from it).
  int32_t (*interfaceCursorBase)() = nullptr;
  // Whether the object is the tactical map's (Terrain::terrainTacticalMap + 0x794): grab's assert.
  bool (*isTacticalMapObject)(aObject* object) = nullptr;
};
extern EventHooks eventHooks;

// The events' globals, at their original addresses.
struct EventState {
  aObject* screenWindow = nullptr;      // 0x007ab154 the whole screen; its children are the game's screens
  void* theInterface = nullptr;         // 0x007ab1dc InterfaceObject (step 5)
  ScenarioStandIn* scenario = nullptr;  // 0x00809404
  MissionStandIn* mission = nullptr;    // 0x008087a8
  void* MPlayer = nullptr;              // 0x007a9e2c a network game (MultiPlayer)
  int32_t turn = 0;                     // 0x007f09c0
  int32_t EventsToMissionResultsScreen = 0;  // 0x0080878c
  aObject* featureScreen = nullptr;     // 0x007ab1fc
  int32_t featureScreenDone = 0;        // 0x007ab200
  int32_t gamePaused = 0;               // 0x007ab160
  int32_t gameAsked = 0;                // 0x007ab164 a network game's pause, asked of the others
  uint32_t scenarioResult = 0;          // 0x00809408
  char keySetting = 0;                  // 0x007ab158 the last key down
  int32_t QueuePlayerOrders = 0;        // 0x007ab168 F12
  int32_t cheatsOn = 0;                 // 0x0080879c
  int32_t drawTerrainGrid = 0;          // 0x00809f68
  int32_t displayProfileData = 0;       // 0x007ab140
  int32_t forceGatesClosed = 0;         // 0x007ab1e8
  aObject* versionDialog = nullptr;     // 0x007ab130 (aMessageBox)
  int32_t recordClicks = 0;             // 0x007ab100
  // The cheats.
  char CheatKey[128] = {};              // 0x007a9f0c the last 128 characters typed, round
  uint32_t CheatPointer = 0;            // 0x007ab0e8 where the next goes
  int32_t CantTouchThis = 0;            // 0x007ab0f0
  int32_t CantBlowSalvage = 0;          // 0x007ab0f4
  int32_t BunnyStrikesOn = 0;           // 0x007ab0f8
  int32_t Duh = 0;                      // 0x007ab0fc
  // CheckMouse.
  int32_t oldMouseX = -1;               // 0x007a9ed0
  int32_t oldMouseY = -1;               // 0x007a9ed4
  int32_t leftMouseButtonDown = 0;      // 0x007aa998
  int32_t rightMouseButtonDown = 0;     // 0x007aa99c
  aCallback* mouseTrackerCallback = nullptr;  // 0x007ab1f8
};
extern EventState events;

// The cheat codes, as the exe holds them: a length, then each character plus 0x32 (Cheat_framegraph 0x00789f0c
// and on). docs/discoveries.md lists them.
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

// A routine run each frame (the application's callbacks), and a message posted to an object after it. 0x10 bytes
// in the original, from guiHeap. Its destructor isn't virtual (the vtable holds exec and setMessage): a callback is
// deleted as the original's stop does, freeCallback below.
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

// ~aCallback, then aCallback's operator delete (the original's stop, for the mouse tracker).
inline void freeCallback(aCallback* callback) {
  if (!callback) return;
  callback->aCallback::~aCallback();
  aCallback::operator delete(callback);
}
