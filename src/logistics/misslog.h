#pragma once
// logistics\misslog: the original's G:\mcx\logistics\misslog.cpp, the files a mission's result is carried to the next
// in. docs/logistics.md.
#include <cstdint>

class BattleMech;
class GroundVehicle;
class MechWarrior;

// MCX.EXE 2.99.7.2601 @ 0x00711140 ?destroyAllFITFiles@@YAXPAD@Z (destroyAllFITFiles)
// FIX (A): docs/fixes.md (destroyAllFITFiles).
void destroyAllFITFiles(const char* path);

// An empty class in the original (the writers keep nothing in it; Mission::EndScenario makes one on its stack).
class MissionLogisticsBridge {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x007111e0 ?missionResultsStartingFitWriter@MissionLogisticsBridge@@QAEJPAD@Z
  int32_t missionResultsStartingFitWriter(const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x00711cd0 ?missionResultsMechProfileWriter@MissionLogisticsBridge@@QAEJPADPAVBattleMech@@H@Z
  int32_t missionResultsMechProfileWriter(const char* name, BattleMech* mech, int32_t salvaged);
  // MCX.EXE 2.99.7.2601 @ 0x00712380 ?missionResultsVehicleProfileWriter@MissionLogisticsBridge@@QAEJPADPAVGroundVehicle@@@Z
  // (never called; preserved)
  int32_t missionResultsVehicleProfileWriter(const char* name, GroundVehicle* vehicle);
  // MCX.EXE 2.99.7.2601 @ 0x007127b0 ?missionResultsWarriorProfileWriter@MissionLogisticsBridge@@QAEJPADPAVMechWarrior@@@Z
  int32_t missionResultsWarriorProfileWriter(const char* name, MechWarrior* warrior);
};

// Mission::EndScenario's call of missionResultsStartingFitWriter on a bridge of its own (0x0072bcd2): the hook's default.
int32_t missionWriteBridge(char* name);
