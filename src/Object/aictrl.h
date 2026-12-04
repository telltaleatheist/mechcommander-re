#pragma once
// object\aictrl: a mover driven by its pilot's AI (the original's L:\mcx\Object\Aictrl.cpp). docs/objects.md,
// "Control".
#include "Object/control.h"

class DynamicsType;

// The port's own base for the AI and network controls (the original repeats these in each): 0x14 bytes
// (setControl's), the pilot and the type's DynamicsType, set by init(GameObject*).
class PilotControl : public Control {
 public:
  MechWarrior* pilot = nullptr;        // +0x0c
  DynamicsType* dynamicsType = nullptr;  // +0x10
  // Each mover's AI and network controls add this init at +0x10.
  virtual int32_t init(GameObject* owner) = 0;
  using Control::init;
};

class MechAIControl : public PilotControl {
 public:
  int32_t init(GameObject* owner) override;
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x006770a0 ?getControlClass@MechAIControl@@UAEKXZ (MechAIControl::getControlClass)
  uint32_t getControlClass() override { return 2; }
};

class GroundVehicleAIControl : public PilotControl {
 public:
  int32_t init(GameObject* owner) override;
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x0066ab60 ?getControlClass@GroundVehicleAIControl@@UAEKXZ (GroundVehicleAIControl::getControlClass)
  uint32_t getControlClass() override { return 2; }
};

class ElementalAIControl : public PilotControl {
 public:
  int32_t init(GameObject* owner) override;
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x0065c0a0 ?getControlClass@ElementalAIControl@@UAEKXZ (ElementalAIControl::getControlClass)
  uint32_t getControlClass() override { return 2; }
};
