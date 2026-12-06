#pragma once
// mission\Scenario: the original's L:\mcx\mission\Scenario.cpp, the global scenario at 0x00809404. docs/abl.md.
#include <cstdint>

class MechWarrior;

struct ScenarioHooks {
  // +0x218, +0x214
  MechWarrior** (*warriors)(int32_t* count) = nullptr;
};
extern ScenarioHooks scenarioHooks;
