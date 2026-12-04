// The original's L:\mcx\Object\Elemctrl.cpp. docs/objects.md, "Control".
#include "Object/elemctrl.h"

// MCX.EXE 2.99.7.2601 @ 0x0065a4e0 ?init@ElementalControlData@@UAEJJ@Z (ElementalControlData::init)
int32_t ElementalControlData::init(int32_t) { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x0065a4f0 ?destroy@ElementalControlData@@UAEXXZ (ElementalControlData::destroy)
void ElementalControlData::destroy() {}

// MCX.EXE 2.99.7.2601 @ 0x0065a500 ?reset@ElementalControlData@@UAEXXZ (ElementalControlData::reset)
void ElementalControlData::reset() {
  field04 = -1;
  field11 = 0;
  field08 = 0;
}
