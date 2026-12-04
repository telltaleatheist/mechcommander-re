#pragma once
// object\mechdyn: how a mech moves (the original's L:\mcx\Object\Mechdyn.cpp, the type). docs/objects.md, "Dynamics".
#include "Object/dyn.h"

class MechDynamicsType : public DynamicsType {
 public:
  int32_t maxTorsoYawRate = 0;     // +0x04
  int32_t maxMechYawRate = 0;      // +0x08 at least 720
  int32_t maxMechPivotRate = 0;    // +0x0c yaw rate / 4 when not given
  int32_t maxRightArmYawRate = 0;  // +0x10
  int32_t maxLeftArmYawRate = 0;   // +0x14
  float maxAccel = 0;              // +0x18
  float maxVelocity = 0;           // +0x1c
  int32_t maxTorsoYaw = 0;         // +0x20
  int32_t maxArmYaw = 0;           // +0x24

  int32_t init(FitIniFile* dynamicsFile) override;
  // MCX.EXE 2.99.7.2601 @ 0x00683800 ?destroy@MechDynamicsType@@UAEXXZ (MechDynamicsType::destroy)
  void destroy() override {}
  // MCX.EXE 2.99.7.2601 @ 0x00675320 ?getDynamicsTypeClass@MechDynamicsType@@UAEKXZ (MechDynamicsType::getDynamicsTypeClass)
  Dynamics* createInstance() override;
  uint32_t getDynamicsTypeClass() override { return 1; }
};

class MechDynamics : public Dynamics {
 public:
  int32_t field0c = 0;   // +0x0c
  int32_t field10 = 0;   // +0x10
  int32_t field14 = 0;   // +0x14

  int32_t init(DynamicsType* dynamicsType, GameObject* owner) override;
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x00683950 ?destroy@MechDynamics@@UAEXXZ (MechDynamics::destroy)
  void destroy() override {}
  // MCX.EXE 2.99.7.2601 @ 0x00683940 ?getDynamicsClass@MechDynamics@@UAEKXZ (MechDynamics::getDynamicsClass)
  uint32_t getDynamicsClass() override { return 1; }
};
