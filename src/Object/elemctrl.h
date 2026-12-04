#pragma once
// object\elemctrl: an elemental's orders (the original's L:\mcx\Object\Elemctrl.cpp). docs/objects.md, "Control".
#include "Object/control.h"

// 0x14 bytes, set by the constructor inlined in Elemental::setControl. brake is the base's (nothing).
class ElementalControlData : public ControlData {
 public:
  int32_t field04 = -1;     // +0x04
  int32_t field08 = 0;      // +0x08
  float field0c = 0;        // +0x0c 30.0 on a jump (PlayerControl)
  int8_t throttle = 0;      // +0x10 -100 to 100 (PlayerControl)
  int8_t field11 = 0;       // +0x11 a turn: +16 or -16 (PlayerControl)

  int32_t init(int32_t) override;
  void destroy() override;
  void reset() override;
  // MCX.EXE 2.99.7.2601 @ 0x0065c080 ?getControlDataClass@ElementalControlData@@UAEKXZ (ElementalControlData::getControlDataClass)
  uint32_t getControlDataClass() override { return 3; }
};
