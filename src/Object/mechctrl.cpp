// The original's L:\mcx\Object\Mechctrl.cpp. docs/objects.md, "Control".
#include "Object/mechctrl.h"

// MCX.EXE 2.99.7.2601 @ 0x006837a0 ?init@MechControlData@@UAEJJ@Z (MechControlData::init)
int32_t MechControlData::init(int32_t) { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x006837b0 ?destroy@MechControlData@@UAEXXZ (MechControlData::destroy)
void MechControlData::destroy() {}

// MCX.EXE 2.99.7.2601 @ 0x006837c0 ?reset@MechControlData@@UAEXXZ (MechControlData::reset)
void MechControlData::reset() {
  gestureGoal = -1;
  flags &= ~7u;
  field08 = 0;
  field0a = 0;
  field0c = 0;
  field0b = 0;
  field18 = 0;
  field14 = 0;
  field1c = 0;
  field20 = 0;
  field24 = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006837f0 ?brake@MechControlData@@UAEJXZ (MechControlData::brake)
int32_t MechControlData::brake() {
  gestureGoal = 1;
  throttle = 100;
  return 0;
}
