#pragma once
// mission\Scenario: the mission's scenario (the original's L:\mcx\mission\Scenario.cpp, the global scenario at
// 0x00809404). Not ported yet: what its readers need of it are hooks until then.
#include <cstdint>

class MechWarrior;

struct ScenarioHooks {
  // The mission's pilots: its +0x218 table, counted from 1, and +0x214 their count (ABL's warrior functions and the
  // buildings' marines read them). nullptr with no scenario.
  MechWarrior** (*warriors)(int32_t* count) = nullptr;
};
extern ScenarioHooks scenarioHooks;
