#pragma once
// object\gvehctrl: a ground vehicle's orders (the original's L:\mcx\Object\Gvehctrl.cpp). docs/objects.md, "Control".
#include "Object/control.h"

// 0x18 bytes. The constructor (inlined in GroundVehicle::setControl) keeps +0x04's bits above the low three from
// the heap block's old memory; the port's starts at 0.
class GroundVehicleControlData : public ControlData {
 public:
  uint32_t flags = 0;       // +0x04 the low three bits cleared by the constructor and reset
  int8_t field08 = 0;       // +0x08 a turn: +6 or -6 (PlayerControl)
  int8_t throttle = 0;      // +0x09 0 on brake; -100, 0 or 100 (PlayerControl)
  int8_t field0a = 0;       // +0x0a
  int32_t field0c = -1;     // +0x0c
  int32_t field10 = 0;      // +0x10
  int32_t field14 = 0;      // +0x14

  int32_t init(int32_t) override;
  void destroy() override;
  void reset() override;
  int32_t brake() override;
  // MCX.EXE 2.99.7.2601 @ 0x0066ab50 ?getControlDataClass@GroundVehicleControlData@@UAEKXZ (GroundVehicleControlData::getControlDataClass)
  uint32_t getControlDataClass() override { return 2; }
};
