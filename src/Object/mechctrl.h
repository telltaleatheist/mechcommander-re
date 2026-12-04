#pragma once
// object\mechctrl: a mech's orders (the original's L:\mcx\Object\Mechctrl.cpp). docs/objects.md, "Control".
#include "Object/control.h"

// 0x28 bytes. The constructor (inlined in BattleMech::setControl) keeps +0x04's bits above the low three from the
// heap block's old memory; the port's starts at 0. +0x0b, +0x0c and +0x24 are left to reset.
class MechControlData : public ControlData {
 public:
  uint32_t flags = 0;       // +0x04 the low three bits cleared by the constructor and reset
  int8_t field08 = 0;       // +0x08 a turn: +16 or -16 (PlayerControl)
  int8_t throttle = 100;    // +0x09 100 at the start and on brake
  int8_t field0a = 0;       // +0x0a
  int8_t field0b = 0;       // +0x0b
  int8_t field0c = 0;       // +0x0c
  int32_t gestureGoal = -1; // +0x10 the gesture MechDynamics::update asks the actor for (-1 none); 1 on brake
  int32_t field14 = 0;      // +0x14
  int32_t field18 = 0;      // +0x18
  int32_t field1c = 0;      // +0x1c
  int32_t field20 = 0;      // +0x20
  int32_t field24 = 0;      // +0x24

  int32_t init(int32_t) override;
  void destroy() override;
  void reset() override;
  int32_t brake() override;
  // MCX.EXE 2.99.7.2601 @ 0x00677090 ?getControlDataClass@MechControlData@@UAEKXZ (MechControlData::getControlDataClass)
  uint32_t getControlDataClass() override { return 1; }
};
