#pragma once
// object\elemdyn: how an elemental moves (the original's L:\mcx\Object\Elemdyn.cpp, the type). docs/objects.md,
// "Dynamics".
#include "Object/dyn.h"

class ElementalDynamicsType : public DynamicsType {
 public:
  int32_t maxElementalYawRate = 0;  // +0x04
  float maxAccel = 0;               // +0x08
  float maxVelocity = 0;            // +0x0c

  int32_t init(FitIniFile* dynamicsFile) override;
  // MCX.EXE 2.99.7.2601 @ 0x0065a510 ?destroy@ElementalDynamicsType@@UAEXXZ (ElementalDynamicsType::destroy)
  void destroy() override {}
  // MCX.EXE 2.99.7.2601 @ 0x0065abf0 ?getDynamicsTypeClass@ElementalDynamicsType@@UAEKXZ (ElementalDynamicsType::getDynamicsTypeClass)
  uint32_t getDynamicsTypeClass() override { return 3; }
};
