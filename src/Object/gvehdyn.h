#pragma once
// object\gvehdyn: how a vehicle moves (the original's L:\mcx\Object\Gvehdyn.cpp, the type). docs/objects.md,
// "Dynamics".
#include "Object/dyn.h"

class GroundVehicleDynamicsType : public DynamicsType {
 public:
  int32_t maxTurretYawRate = 0;     // +0x04
  int32_t maxVehicleYawRate = 0;    // +0x08 at least 720
  int32_t maxVehiclePivotRate = 0;  // +0x0c yaw rate / 4 when not given
  float maxAccel = 0;               // +0x10 always 5 x maxVelocity
  float maxVelocity = 0;            // +0x14
  int32_t maxTurretYaw = 0;         // +0x18 (not cleared by the constructor)

  int32_t init(FitIniFile* dynamicsFile) override;
  // MCX.EXE 2.99.7.2601 @ 0x00668c70 ?destroy@GroundVehicleDynamicsType@@UAEXXZ (GroundVehicleDynamicsType::destroy)
  void destroy() override {}
  // MCX.EXE 2.99.7.2601 @ 0x00669850 ?getDynamicsTypeClass@GroundVehicleDynamicsType@@UAEKXZ (GroundVehicleDynamicsType::getDynamicsTypeClass)
  Dynamics* createInstance() override;
  uint32_t getDynamicsTypeClass() override { return 2; }
};

class GroundVehicleDynamics : public Dynamics {
 public:
  int32_t field0c = 0;   // +0x0c
  int32_t field10 = 0;   // +0x10
  float maxAccel = 0;    // +0x14 its type's maxAccel (init)
  float velocity = 0;    // +0x18

  int32_t init(DynamicsType* dynamicsType, GameObject* owner) override;
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x00668da0 ?destroy@GroundVehicleDynamics@@UAEXXZ (GroundVehicleDynamics::destroy)
  void destroy() override {}
  // MCX.EXE 2.99.7.2601 @ 0x00668d90 ?getDynamicsClass@GroundVehicleDynamics@@UAEKXZ (GroundVehicleDynamics::getDynamicsClass)
  uint32_t getDynamicsClass() override { return 2; }
  int32_t brake() override;
  // MCX.EXE 2.99.7.2601 @ 0x00668d80 ?getVelocity@GroundVehicleDynamics@@UAEMXZ (GroundVehicleDynamics::getVelocity)
  float getVelocity() override { return velocity; }
};
