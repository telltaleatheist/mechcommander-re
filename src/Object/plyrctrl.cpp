// The original's L:\mcx\Object\Plyrctrl.cpp. docs/objects.md, "Control".
#include "Object/plyrctrl.h"

#include "Object/elemctrl.h"
#include "Object/gameobj.h"
#include "Object/mover.h"
#include "Object/gvehctrl.h"
#include "Object/mechctrl.h"
#include "Object/objtype.h"
#include "gui/events.h"
#include "sprite/mactor.h"

// MCX.EXE 2.99.7.2601 @ 0x00690da0 ?destroy@PlayerControl@@UAEXXZ (PlayerControl::destroy)
void PlayerControl::destroy() {}

// MCX.EXE 2.99.7.2601 @ 0x00690db0 ?init@PlayerControl@@UAEJPAVGameObject@@J@Z (PlayerControl::init)
int32_t PlayerControl::init(GameObject* owner, int32_t arg) {
  Control::init(owner, arg);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00690dd0 ?update@PlayerControl@@UAEJXZ (PlayerControl::update)
// The last key down (keySetting) becomes an order, by the mover's class; nothing in the first two turns. The key
// is used up either way. The original tests each key in turn, each with its own early return: the same as a switch.
int32_t PlayerControl::update() {
  GameObject* mover = object;
  char& key = events.keySetting;
  const bool early = events.turn < 2;
  if (mover->objectClass == 2) {
    auto* orders = static_cast<MechControlData*>(data);
    orders->reset();
    if (early) {
      key = 0;
      return 1;
    }
    auto* actor = static_cast<MechActor*>(static_cast<Mover*>(mover)->appearance);
    switch (key) {
      case '%': orders->field0a = 16; break;
      case '\'': orders->field0a = -16; break;
      case '-': orders->field08 = 16; break;
      case '.': orders->field08 = -16; break;
      case '"':
        orders->throttle = int8_t(orders->throttle - 10);
        if (orders->throttle <= '1') orders->throttle = 50;
        break;
      case '!':
        orders->throttle = int8_t(orders->throttle + 10);
        if (orders->throttle >= 'e') orders->throttle = 100;
        break;
      case 'U': orders->field0c = 16; break;
      case 'I': orders->field0c = -16; break;
      case 'O': orders->field0b = 16; break;
      case 'P': orders->field0b = -16; break;
      case '1': actor->setGestureGoal(0); break;
      case '2': actor->setGestureGoal(1); break;
      case '3': actor->setGestureGoal(2); break;
      case '4': actor->setGestureGoal(3); break;
      case 'R': actor->setGestureGoal(4); break;
      case '5': actor->setGestureGoal(5); break;
      case '6': actor->setGestureGoal(7); break;
      case '7': actor->setGestureGoal(8); break;
      case '8': actor->hitMech(-1); break;
      case 'Z': mover->getObjectType()->handleDestruction(mover, nullptr); break;
      case 'X': orders->field18 = 1; break;
      case 'J': {
        // A jump 150 ahead (the frame's second row) of where it stands.
        frame_of_ref frame = mover->getFrame();
        vector_3d goal{frame.j.x * 150.0f, frame.j.y * 150.0f, frame.j.z * 150.0f};
        vector_3d position = mover->getPosition();
        goal.x = goal.x + position.x;
        goal.y = goal.y + position.y;
        goal.z = goal.z + position.z;
        actor->setJumpParameters(goal, 0);
        actor->setGestureGoal(6);
        break;
      }
      case 'Y': actor->hitMech(1); break;
      case 'T': actor->hitMech(-1); break;
      case 'G': actor->setCombatMode(1); break;
      case 'F': actor->setCombatMode(0); break;
      case 'C': orders->field14 = 1; break;
      default: break;
    }
    key = 0;
    return 1;
  }
  if (mover->objectClass == 3) {
    auto* orders = static_cast<GroundVehicleControlData*>(data);
    orders->reset();
    bool used = true;
    switch (key) {
      case 'u': if (!early) orders->field0a = 6; break;
      case 'v': if (!early) orders->field0a = -6; break;
      case '-': if (!early) orders->field08 = 6; break;
      case '.': if (!early) orders->field08 = -6; break;
      case 'y': if (!early) orders->throttle = -100; break;
      case 'z': if (!early) orders->throttle = 0; break;
      case '{': if (!early) orders->throttle = 100; break;
      default: used = false; break;
    }
    if (used) {
      key = 0;
      return 1;
    }
  } else if (mover->objectClass == 4) {
    auto* orders = static_cast<ElementalControlData*>(data);
    orders->reset();
    bool used = true;
    switch (key) {
      case '%': if (!early) orders->field11 = 16; break;
      case '\'': if (!early) orders->field11 = -16; break;
      case '"':
        if (early) break;
        orders->throttle = int8_t(orders->throttle - 100);  // wraps: -100 becomes 56
        if (orders->throttle <= -101) orders->throttle = -100;
        break;
      case '!':
        if (early) break;
        orders->throttle = int8_t(orders->throttle + 100);
        if (orders->throttle >= 'e') orders->throttle = 100;
        break;
      case 'J':
        if (early) break;
        orders->field08 = 1;
        orders->field0c = 30.0f;
        break;
      default: used = false; break;
    }
    if (used) {
      key = 0;
      return 1;
    }
  } else {
    key = 0;
    return 1;
  }
  if (key == 'Z' && !early) mover->getObjectType()->handleDestruction(mover, nullptr);
  key = 0;
  return 1;
}
