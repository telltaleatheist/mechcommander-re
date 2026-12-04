#pragma once
// object\netctrl: a mover driven over the network (the original's L:\mcx\Object\netctrl.cpp). docs/objects.md,
// "Control".
#include "Object/aictrl.h"

class MechNetControl : public PilotControl {
 public:
  int32_t init(GameObject* owner) override;
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x006770b0 ?getControlClass@MechNetControl@@UAEKXZ (MechNetControl::getControlClass)
  uint32_t getControlClass() override { return 3; }
};

class GroundVehicleNetControl : public PilotControl {
 public:
  int32_t init(GameObject* owner) override;
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x0066ab70 ?getControlClass@GroundVehicleNetControl@@UAEKXZ (GroundVehicleNetControl::getControlClass)
  uint32_t getControlClass() override { return 3; }
};
