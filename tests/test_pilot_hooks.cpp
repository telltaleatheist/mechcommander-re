// MC1-225: the pilots' real hooks (installGameHooks): the status of a jump to an object (TacticalOrder::status code 5,
// 0x006c6d8f): the unit's jump word at +0x8b4 set and its appearance's +0xec clear.
#include <cstdint>
#include <cstring>
#include <new>

#include "Object/elemntl.h"
#include "Object/gvehicl.h"
#include "Object/mech.h"
#include "Object/warrior.h"
#include "abl/ablgame.h"
#include "check.h"
#include "sprite/mactor.h"

namespace {
template <class T>
struct Slot {
  alignas(T) unsigned char bytes[sizeof(T)];
  T* make() {
    std::memset(bytes, 0, sizeof bytes);
    return ::new (static_cast<void*>(bytes)) T;  // never destroyed: the destructors free what init made
  }
};
}  // namespace

TEST(pilot_hooks_jump_landed_reads_the_units_words) {
  installGameHooks();
  const auto landed = warriorHooks.jumpLanded;
  EXPECT(landed != nullptr);
  if (landed == nullptr) return;
  Slot<BattleMech> mechSlot;
  Slot<GroundVehicle> vehicleSlot;
  Slot<Elemental> elementalSlot;
  Slot<MechActor> actorSlot;
  Slot<Mover> plainSlot;
  BattleMech* mech = mechSlot.make();
  GroundVehicle* vehicle = vehicleSlot.make();
  Elemental* elemental = elementalSlot.make();
  Mover* plain = plainSlot.make();
  MechActor* actor = actorSlot.make();
  elemental->objectClass = 4;
  plain->objectClass = 8;

  EXPECT(landed(mech) == 0);  // no jump word
  mech->jumping = 1;
  EXPECT(landed(mech) == 0);  // no appearance
  mech->appearance = actor;
  actor->jumping = 0;
  EXPECT(landed(mech) == 1);  // jumping and the appearance's word clear
  actor->jumping = 1;
  EXPECT(landed(mech) == 0);  // still in the air
  mech->jumping = 0;
  actor->jumping = 0;
  EXPECT(landed(mech) == 0);

  vehicle->field8b4 = 1;
  EXPECT(landed(vehicle) == 0);  // no appearance
  vehicle->appearance = actor;   // the word past a ground vehicle's appearance reads 0
  EXPECT(landed(vehicle) == 1);
  vehicle->field8b4 = 0;
  EXPECT(landed(vehicle) == 0);

  elemental->appearance = actor;
  EXPECT(landed(elemental) == 0);  // jumpGoal.z is 0
  elemental->jumpGoal.z = 1.0f;    // its bits are the word at +0x8b4
  EXPECT(landed(elemental) == 1);
  elemental->jumpGoal.z = -0.0f;   // not 0 as an integer
  EXPECT(landed(elemental) == 1);

  plain->appearance = actor;
  EXPECT(landed(plain) == 0);  // no word on another class
}
