// The original's L:\mcx\Object\Gvehctrl.cpp. docs/objects.md, "Control".
#include "Object/gvehctrl.h"

// MCX.EXE 2.99.7.2601 @ 0x00668c20 ?init@GroundVehicleControlData@@UAEJJ@Z (GroundVehicleControlData::init)
int32_t GroundVehicleControlData::init(int32_t) { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x00668c30 ?destroy@GroundVehicleControlData@@UAEXXZ (GroundVehicleControlData::destroy)
void GroundVehicleControlData::destroy() {}

// MCX.EXE 2.99.7.2601 @ 0x00668c40 ?reset@GroundVehicleControlData@@UAEXXZ (GroundVehicleControlData::reset)
void GroundVehicleControlData::reset() {
  field0c = -1;
  flags &= ~7u;
  field08 = 0;
  field0a = 0;
  field10 = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00668c60 ?brake@GroundVehicleControlData@@UAEJXZ (GroundVehicleControlData::brake)
int32_t GroundVehicleControlData::brake() {
  throttle = 0;
  return 0;
}
