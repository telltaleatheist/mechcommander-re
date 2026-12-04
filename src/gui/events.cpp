// The game's events (the original's G:\mcx\gui\Asystem.cpp): docs/input.md.
#include "gui/events.h"

#include "gui/aobject.h"

#include <cstdio>

#include "Lib/Cident.h"
#include "Lib/Heap.h"
#include "crt/strcmpi.h"
#include "gui/asystem.h"
#include "gui/mouse.h"
#include "gui/winput.h"
#include "main.h"

EventHooks eventHooks;
EventState events;

// The cheat codes (0x00789f0c on): a length, then each character plus 0x32.
const char Cheat_framegraph[] = "\x0a\x98\xa4\x93\x9f\x97\x99\xa4\x93\xa2\x9a";
const char Cheat_BunnyStrike[] = "\x09\x9e\xa1\xa4\x96\x94\xa7\xa0\xa0\xab";
const char Cheat_HealAll[] = "\x06\x9e\xa1\xa4\xa4\x9b\x97";
const char Cheat_DeadEye[] = "\x07\x96\x97\x93\x96\x97\xab\x97";
const char Cheat_CantHitMe[] = "\x05\xa1\xa5\x9f\x9b\xa7";
const char Cheat_GetSalvage[] = "\x12\x99\x9e\x97\xa0\xa0\xa4\xa1\x95\x9d\xa5\xa6\x9a\x97\x9a\xa1\xa7\xa5\x97";
const char Cheat_Reveal[] = "\x18\x9f\x9b\xa0\x97\x97\xab\x97\xa5\x9a\x93\xa8\x97\xa5\x97\x97\xa0\xa6\x9a\x97\x99\x9e\xa1\xa4\xab";
const char Cheat_Duh[] = "\x03\x96\xa7\x9a";

// MCX.EXE 2.99.7.2601 @ 0x006158c0 ?clear@aEvent@@QAEXXZ (aEvent::clear)
void aEvent::clear() {
  type = 0;
  object = nullptr;
  left = middle = right = alt = ctrl = shift = key = 0;
  scanCode = 0;
  x = 0;
  y = 0;
  field24 = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00616140 ?GetMessageCursorLoc@@YA?AUtagPOINT@@XZ (GetMessageCursorLoc)
// GetMessagePos, into the window's coordinates (FIX (A): winput keeps them in the game's).
void GetMessageCursorLoc(int32_t* x, int32_t* y) {
  int32_t mx, my;
  winput::messagePos(&mx, &my);
  // GetMessagePos packs each in 16 bits, signed.
  *x = int16_t(mx);
  *y = int16_t(my);
}

// MCX.EXE 2.99.7.2601 @ 0x006117c0 ?Cheat@@YAHPAD@Z (Cheat)
// Whether the last characters typed spell the code (any case): -1 and a beep if so, else 0. An empty code matches.
int32_t Cheat(const char* code) {
  const int32_t length = int32_t(int8_t(code[0]));
  uint32_t at = events.CheatPointer - uint32_t(length);
  int32_t matched = -1;
  int32_t result = -1;
  if (length > 0) {
    for (int32_t i = 0; i < length; ++i) {
      if (matched == 0) return 0;
      const char typed = events.CheatKey[at & 0x7f];
      at = (at & 0x7f) + 1;
      const char want = char(crt_tolower(int32_t(int8_t(code[i + 1])) - 0x32));
      if (char(crt_tolower(int32_t(typed))) != want) matched = 0;
    }
    result = matched;
    if (matched == 0) return 0;
  }
  display.beep();
  return result;
}

namespace {

bool keyDown(int32_t vk) { return (winput::asyncKeyState(vk) & 0x8000) != 0; }

// Ctrl and Alt both held now (GetAsyncKeyState, Ctrl's first: the second isn't asked when Ctrl is up).
bool ctrlAlt() { return keyDown(VK_CONTROL) && keyDown(VK_MENU); }

void betty(int32_t sample) {
  if (eventHooks.playBettySample) eventHooks.playBettySample(sample);
}

// The mission's end flag. FIX (A): the original writes it with a scenario but no mission too (through null).
void endMission() {
  if (events.mission) events.mission->over = -1;
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00611860 ?translateMessage@@YAJPAUHWND__@@IIJ@Z (translateMessage)
// A window message as the game's event, handed to handleEvent. The mouse's buttons and moves aren't here (CheckMouse
// polls them each frame); a key held, its repeats are (each with a count of 1). WM_CHAR also feeds the cheats.
// Always 0: WndProc goes on with the message.
int32_t translateMessage(uint32_t message, uint32_t wParam, int32_t lParam) {
  if (shell.applicationActive == 0) return 0;
  int32_t cx, cy;
  GetMessageCursorLoc(&cx, &cy);
  aEvent e;
  e.clear();
  const uint8_t low = uint8_t(wParam);
  const uint16_t high = uint16_t(uint32_t(lParam) >> 16);
  // The key's own fields, for a key down or up (Ctrl and Shift as they were then).
  const auto keyFields = [&] {
    e.scanCode = int16_t(high & 0x1ff);
    e.key = low;
    e.ctrl = (winput::keyState(VK_CONTROL) & 0x8000) ? 0xff : 0;
    e.shift = (winput::keyState(VK_SHIFT) & 0x8000) ? 0xff : 0;
  };
  bool fill = true;
  switch (message) {
    case WM_PAINT:
      e.type = EVENT_PAINT;
      break;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
      if ((uint32_t(lParam) & 0xffff) == 1) {
        e.type = EVENT_KEY_DOWN;
        keyFields();
      }
      break;
    case WM_KEYUP:
    case WM_SYSKEYUP:
      e.type = EVENT_KEY_UP;
      keyFields();
      break;
    case WM_CHAR:
      if (events.cheatsOn != 0) {
        events.CheatKey[events.CheatPointer] = char(low);
        events.CheatPointer = (events.CheatPointer + 1) & 0x7f;
        if (Cheat(Cheat_framegraph) != 0) shell.andyFramerate ^= 1;
        if (events.scenario && events.turn > 0 && !events.MPlayer) {
          if (Cheat(Cheat_HealAll) != 0) {
            betty(0x1c);
            if (eventHooks.healAll) eventHooks.healAll();
          }
          if (Cheat(Cheat_DeadEye) != 0) {
            betty(0x1c);
            if (eventHooks.deadEye) eventHooks.deadEye();
          }
          if (Cheat(Cheat_CantHitMe) != 0) {
            betty(0x1c);
            events.CantTouchThis = events.CantTouchThis == 0;
          }
          if (Cheat(Cheat_GetSalvage) != 0) {
            betty(0x1c);
            events.CantBlowSalvage = events.CantBlowSalvage == 0;
          }
          if (Cheat(Cheat_Reveal) != 0) {
            betty(0x1c);
            if (eventHooks.revealAll) eventHooks.revealAll();
          }
          if (Cheat(Cheat_BunnyStrike) != 0) {
            betty(0x16);
            events.BunnyStrikesOn = events.BunnyStrikesOn == 0;
          }
          if (Cheat(Cheat_Duh) != 0) {
            betty(0x1c);
            events.Duh = events.Duh == 0;
          }
        }
      }
      // The character's own bits taken for Ctrl and Shift (MK_CONTROL 8, MK_SHIFT 4), as a mouse message's are.
      e.scanCode = int16_t(high & 0x1ff);
      e.ctrl = low & 8;
      e.shift = low & 4;
      e.type = EVENT_CHAR;
      e.key = low;
      break;
    case WM_TIMER:
      e.type = EVENT_TIMER;
      break;
    case WM_LBUTTONDBLCLK:
      e.ctrl = low & 8;
      e.shift = low & 4;
      e.type = EVENT_LEFT_DOUBLE;
      fill = false;
      break;
    case WM_RBUTTONDBLCLK:
      e.ctrl = low & 8;
      e.shift = low & 4;
      e.type = EVENT_RIGHT_DOUBLE;
      fill = false;
      break;
    default:
      break;
  }
  if (fill && message >= 0x1400) e.type = int32_t(message);
  e.lParam = lParam;
  e.x = cx;
  e.wParam = wParam;
  // wParam's mouse bits (MK_LBUTTON 1, MK_MBUTTON 0x10, MK_RBUTTON 2), for every message, keys too.
  e.left = low & 1;
  e.middle = low & 0x10;
  e.right = low & 2;
  e.y = cy;
  e.object = nullptr;
  e.alt = (winput::keyState(VK_MENU) & 0x8000) ? 0xff : 0;
  if (e.type != 0) handleEvent(&e);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00610fb0 ?handleEvent@@YAXPAVaEvent@@@Z (handleEvent)
// Where an event goes: the interface's own (timers, a window message's), the text box (keys), the object that grabbed
// the mouse, the mission results screen; else the shell's keys, then the object under the cursor. A modal object
// takes only what lands in it; the cursor's entering and leaving go to the objects.
void handleEvent(aEvent* e) {
  if (!events.screenWindow) return;
  const int32_t type = e->type;
  if (type == EVENT_TIMER || (type >= 0x1400 && type <= 0x2400)) {
    if (!events.scenario || events.turn < 1) return;
    if (eventHooks.interfaceEvent) eventHooks.interfaceEvent(e);
    return;
  }
  aObject* target;
  if (application->textObject() && (type == EVENT_CHAR || type == EVENT_KEY_DOWN || type == EVENT_KEY_UP)) {
    target = application->textObject();
  } else if (application->grabbedObject()) {
    target = application->grabbedObject();
  } else if (events.EventsToMissionResultsScreen != 0 && events.mission && events.mission->resultsScreen) {
    // FIX (A): the original reads the results screen through the mission without checking it (null: a crash).
    aObject* results = events.mission->resultsScreen;
    if (type == EVENT_CHAR && e->key == 0x1b)
      target = results;
    else
      target = results->findObject(e->x, e->y);
  } else {
    if (type == EVENT_KEY_DOWN) {
      if (events.featureScreen) events.featureScreenDone = -1;
      const uint8_t key = e->key;
      switch (key) {
        case 0x0d:  // Enter: out of the pause, or the network game's question
          if (events.scenario && (events.gamePaused != 0 || events.gameAsked != 0) && e->ctrl == 0 && e->alt == 0) {
            endMission();
            if (events.gameAsked != 0) events.scenarioResult = 3;
            events.gamePaused = 0;
            events.gameAsked = 0;
          }
          break;
        case 0x13:  // Pause; with Alt, the user break
          if (events.scenario && !events.MPlayer && events.turn > 0) events.gamePaused = ~events.gamePaused;
          if (e->alt != 0 && AssertTest(0x80, "User Break") != 0 && assertHooks.debugBreak) assertHooks.debugBreak();
          break;
        case 0x1b:  // Escape: pause (a network game asks the others) once the scenario has run its first turns
          if (events.scenario && events.EventsToMissionResultsScreen == 0 && events.scenario->noise == 0 &&
              events.turn > events.scenario->turnsB + events.scenario->turnsA) {
            if (!events.MPlayer)
              events.gamePaused = ~events.gamePaused;
            else
              events.gameAsked = ~events.gameAsked;
          }
          break;
        case 0x44:  // Ctrl+Alt+D (cheats)
          if (events.scenario && events.cheatsOn != 0 && !events.MPlayer && ctrlAlt() &&
              eventHooks.disableHomeTeamTargets)
            eventHooks.disableHomeTeamTargets();
          break;
        case 0x47:  // Ctrl+Alt+G (cheats): the gates closed, then on as K
          if (!events.scenario) break;
          if (events.cheatsOn != 0 && !events.MPlayer && ctrlAlt()) events.forceGatesClosed = -1;
          [[fallthrough]];
        case 0x4b:  // Ctrl+Alt+K (cheats)
          if (events.scenario && events.cheatsOn != 0 && !events.MPlayer && ctrlAlt() && eventHooks.killHomeTeamTargets)
            eventHooks.killHomeTeamTargets();
          break;
        case 0x4c:  // Ctrl+L (cheats): the terrain grid
          if (events.scenario && events.cheatsOn != 0 && keyDown(VK_CONTROL)) events.drawTerrainGrid = ~events.drawTerrainGrid;
          break;
        case 0x50:  // Ctrl+Alt+P: the profile display, 0 1 2
          if (ctrlAlt()) {
            if (events.displayProfileData == 0)
              events.displayProfileData = 1;
            else if (events.displayProfileData == 1)
              events.displayProfileData = 2;
            else if (events.displayProfileData == 2)
              events.displayProfileData = 0;
          }
          break;
        case 0x51:  // Ctrl+Alt+Q (cheats): the mission ends
          if (events.scenario && events.cheatsOn != 0 && e->ctrl != 0 && e->alt != 0 && !events.MPlayer) endMission();
          break;
        case 0x53:  // Ctrl+Alt+S: the frame rate locked at 15
          if (ctrlAlt()) shell.lockFrameRate = ~shell.lockFrameRate;
          break;
        case 0x56:  // Ctrl+Alt+V (cheats): the version
          if (events.cheatsOn != 0 && ctrlAlt()) {
            char a[256], b[256], version[256], text[256];
            cLoadString(nullptr, 0x280, b, 0xfe);
            cLoadString(nullptr, 0x281, a, 0xfe);
            cLoadString(nullptr, 0x282, version, 0xfe);
            std::snprintf(text, sizeof text, "Release Version: %s", version);
            DestroyVersion();
            auto* box = new aMessageBox;
            events.versionDialog = box;
            // FIX (A): the original went on with no box (a crash); here nothing is shown.
            if (box) {
              box->init(text);
              events.screenWindow->addChild(events.versionDialog);
              application->grab(events.versionDialog);
            }
          }
          break;
        case 0x57:  // Ctrl+Alt+W (cheats): the mission won
          if (events.cheatsOn != 0 && events.scenario && e->ctrl != 0 && e->alt != 0 && !events.MPlayer) {
            events.scenario->noise = 0;
            endMission();
            events.scenarioResult = 5;
            events.scenario->noiseOdds = 0;
          }
          break;
        case 0x5a:  // Ctrl+Z: the next gamma level, not during a movie
          if (keyDown(VK_CONTROL) && !application->smackerWindow && !application->smackerMovie)
            application->gammaCorrectCurrentPalette();
          break;
        default:
          events.keySetting = char(key);
          if (key == 0x7b) events.QueuePlayerOrders = (events.QueuePlayerOrders != 0) - 1;  // F12
          break;
      }
    }
    target = events.screenWindow->findObject(e->x, e->y);
  }
  if ((e->type == EVENT_KEY_UP || e->type == EVENT_KEY_DOWN) && !application->textObject() && events.theInterface &&
      events.EventsToMissionResultsScreen == 0 && events.scenario && events.turn > 0 && eventHooks.interfaceEvent)
    eventHooks.interfaceEvent(e);
  if (!application->grabbedObject() && application->modalObject()) {
    aObject* o = target;
    while (o && o != application->modalObject()) o = o->parent;
    if (o != application->modalObject()) return;
  }
  const int32_t t = e->type;
  if (t == EVENT_LEFT_DOWN || t == EVENT_RIGHT_DOWN) {
    if (application->textObject() && target != application->textObject()) application->releaseText();
  } else if (t == EVENT_MOUSE_MOVE && !application->grabbedObject() && target != application->currentObject()) {
    if (application->currentObject()) application->currentObject()->leave();
    if (target) target->enter();
    application->setCurrentObject(target);
  }
  if (!target) return;
  e->object = target;
  target->handleEvent(e);
}

// MCX.EXE 2.99.7.2601 @ 0x006127e0 ?CheckMouse@@YAXXZ (CheckMouse)
// The mouse tracker's callback, each frame: the buttons polled (GetAsyncKeyState) and the cursor's place, as the
// game's events: left down and up, right down and up, then a move when the cursor moved.
void CheckMouse() {
  const uint16_t alt = uint16_t(winput::asyncKeyState(VK_MENU));
  const uint16_t ctrl = uint16_t(winput::asyncKeyState(VK_CONTROL));
  const uint16_t shift = uint16_t(winput::asyncKeyState(VK_SHIFT));
  const uint16_t left = uint16_t(winput::asyncKeyState(VK_LBUTTON));
  const uint16_t right = uint16_t(winput::asyncKeyState(VK_RBUTTON));
  const uint8_t altBit = uint8_t(alt >> 15), ctrlBit = uint8_t(ctrl >> 15), shiftBit = uint8_t(shift >> 15);
  const uint8_t leftBit = uint8_t(left >> 15), rightBit = uint8_t(right >> 15);
  aEvent e;
  // Left: down when it was pressed (even pressed and let go since the last frame: the low bit), up when not held.
  bool send = false;
  if (events.leftMouseButtonDown == 0) {
    if (left != 0) {
      e.clear();
      e.type = EVENT_LEFT_DOWN;
      e.left = 0xff;
      events.leftMouseButtonDown = -1;
      send = true;
    }
  } else if ((left & 0x8000) == 0) {
    e.clear();
    events.leftMouseButtonDown = 0;
    e.type = EVENT_LEFT_UP;
    send = true;
  }
  if (send) {
    e.shift = shiftBit;
    e.ctrl = ctrlBit;
    e.alt = altBit;
    e.right = rightBit;
    e.x = mouse.AG_mouseX;
    e.y = mouse.AG_mouseY;
    handleEvent(&e);
  }
  send = false;
  if (events.rightMouseButtonDown == 0) {
    if (right != 0) {
      e.clear();
      e.left = leftBit;
      e.type = EVENT_RIGHT_DOWN;
      e.right = 0xff;
      events.rightMouseButtonDown = -1;
      send = true;
    }
  } else if ((right & 0x8000) == 0) {
    e.clear();
    e.left = leftBit;
    events.rightMouseButtonDown = 0;
    e.type = EVENT_RIGHT_UP;
    send = true;
  }
  if (send) {
    e.shift = shiftBit;
    e.ctrl = ctrlBit;
    e.alt = altBit;
    e.x = mouse.AG_mouseX;
    e.y = mouse.AG_mouseY;
    handleEvent(&e);
  }
  if (events.oldMouseX != mouse.AG_mouseX || events.oldMouseY != mouse.AG_mouseY) {
    e.clear();
    e.left = leftBit;
    e.right = rightBit;
    e.type = EVENT_MOUSE_MOVE;
    e.alt = altBit;
    e.y = mouse.AG_mouseY;
    events.oldMouseY = mouse.AG_mouseY;
    e.ctrl = ctrlBit;
    e.shift = shiftBit;
    e.x = mouse.AG_mouseX;
    events.oldMouseX = mouse.AG_mouseX;
    handleEvent(&e);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00610590 ?aPostMessage@@YAXPAVaObject@@J@Z (aPostMessage)
// An event of that type to the object, when it can be read (IsBadReadPtr).
void aPostMessage(aObject* object, int32_t type) {
  aEvent e;
  e.clear();
  e.type = type;
  if (readable(object)) object->handleEvent(&e);
}

// MCX.EXE 2.99.7.2601 @ 0x00610410 ?aRedrawScreen@@YAXXZ (aRedrawScreen)
// Each of screenWindow's children drawn again (into their ports; the next frame shows them).
void aRedrawScreen() {
  for (int32_t i = 0; i < events.screenWindow->numberOfChildren(); ++i) events.screenWindow->child(i)->draw();
}

// MCX.EXE 2.99.7.2601 @ 0x00610f80 ?DestroyVersion@@YAXXZ (DestroyVersion)
// The version box (Ctrl+Alt+V) taken down.
void DestroyVersion() {
  if (events.versionDialog) {
    events.versionDialog->destroy();
    if (events.versionDialog) delete events.versionDialog;
    events.versionDialog = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00615770 ??2aCallback@@SAPAXI@Z (aCallback::operator new)
// FIX (A): a block of the original's size (0x10) in guiHeap, the port's beside it (heapObjectNew, docs/heaps.md).
void* aCallback::operator new(size_t size) { return heapObjectNew(guiHeap, size, 0x10); }

// MCX.EXE 2.99.7.2601 @ 0x006157a0 ??3aCallback@@SAXPAX@Z (aCallback::operator delete)
void aCallback::operator delete(void* block) { heapObjectDelete(guiHeap, block); }

// MCX.EXE 2.99.7.2601 @ 0x00615830 ?exec@aCallback@@UAEXXZ (aCallback::exec)
void aCallback::exec() {
  if (execRoutine) execRoutine();
  if (message != 0 && target) aPostMessage(target, message);
}
