#include "logistics/logscenario.h"

#include <cstdio>
#include <cstring>
#include <new>

#include "HonorB.h"
#include "Lib/aError.h"
#include "gui/events.h"
#include "logistics/loggen.h"
#include "logistics/logistics.h"
#include "logistics/misslog.h"
#include "main.h"
#include "mission/mission.h"
#include "mission/scenario.h"

// MCX.EXE 2.99.7.2601 @ 0x006f6b60 ?prepareScenario@Logistics@@QAEJPAD0@Z (Logistics::prepareScenario)
int32_t Logistics::prepareScenarioBegin(ScenarioPrep& p) {
  LastLogisticsMissionState = logFields.missionNumber;
  if (logFields.requiredAssigned != 0) return 1;
  char key[256], text[200];
  int32_t& r = p.r;
  p.masterName.init(missionPath, ::missionName, ".fit");
  r = p.master.open(p.masterName.fullName, READ, 50);
  Assert(r == 0, 0, " could not open master mission file ", nullptr);
  r = p.master.seekBlock("OpInfo");
  Assert(r == 0, 0, " could not find operation information in master mission file ", nullptr);
  std::sprintf(key, "Scenario%iOperation", LastLogisticsMissionState);
  r = p.master.readIdLong(key, p.operation);
  Assert(r == 0, 0, " could not find operation number in master mission file ", nullptr);
  std::sprintf(key, "Scenario%iMission", LastLogisticsMissionState);
  r = p.master.readIdLong(key, p.missionNumber);
  Assert(r == 0, 0, " could not find mission number in master mission file ", nullptr);
  if (Solo == 0) {
    cLoadString(nullptr, events.CurPlanet == 0 ? 0x37b : 0x387, text, 199);
    std::sprintf(key, text, p.operation, p.missionNumber);
    if (campaignHooks.saveCampaign != nullptr)
      campaignHooks.saveCampaign(key);
    else
      saveCampaign(key);
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006f6d18 (Logistics::prepareScenario, section B)
void Logistics::prepareScenarioForces(ScenarioPrep& p) {
  p.savedForces = 0;
  char name[252], pilot[252];
  for (int32_t slot = 0; slot < 12; ++slot) {
    const int32_t mechIndex = logFields.deployedMech[slot][0];
    const int32_t vehicleIndex = logFields.deployedMech[slot][1];
    if (mechIndex < 0) {
      if (vehicleIndex < 0) continue;
      LogVehicle* vehicle = nullptr;
      logFields.vehiclesB->getVehicleInfo(vehicleIndex, vehicle);
      if (vehicle == nullptr) continue;
      std::sprintf(name, "mech%04d", p.savedForces);
      logFields.vehiclesB->saveVehicleText(name, vehicleIndex);
    } else {
      LogMech* mech = nullptr;
      logFields.mechsB->getMechInfo(mechIndex, &mech);
      if (mech == nullptr) continue;
      std::sprintf(name, "mech%04d", p.savedForces);
      logFields.mechsB->saveMechText(name, mechIndex);
      std::sprintf(pilot, "warr%04d", p.savedForces);
      logFields.warriorsB->saveWarriorText(pilot, logFields.mechsB->getMechPilotIndex(mechIndex));
    }
    ++p.savedForces;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006f6e4b (Logistics::prepareScenario, section C1)
void Logistics::prepareScenarioFiles(ScenarioPrep& p, const char* scenarioName, const char* bridgeName) {
  p.scenarioName = scenarioName;
  p.bridgeName = bridgeName;
  p.inName.init(missionPath, scenarioName, ".fit");
  p.in = new FitIniFile;
  Assert(p.in != nullptr, 0, " no RAM for scenario file ", nullptr);
  p.r = p.in->open(p.inName.fullName, READ, 50);
  Assert(p.r == 0, uint32_t(p.r), " could not open logistics scenario file ", nullptr);
  p.outName.init(saveTempPath, bridgeName, ".fit");
  p.out = new FitIniFile;
  Assert(p.out != nullptr, 0, " no RAM for scenario file ", nullptr);
  p.r = p.out->create(p.outName.fullName);
  Assert(p.r == 0, uint32_t(p.r), " could not open scenario file ", nullptr);
}

// MCX.EXE 2.99.7.2601 @ 0x006f6f31 (Logistics::prepareScenario, section C2)
void Logistics::prepareScenarioBlocks(ScenarioPrep& p) {
  FitIniFile* in = p.in;
  FitIniFile* out = p.out;
  int32_t& r = p.r;
  uint32_t& v8 = p.v8;
  int32_t& v14 = p.v14;
  float& f1c = p.f1c;
  char* buf = p.buf;
  uint8_t& u78 = p.u78;
  int32_t strikes[4] = {};
  r = in->seekBlock("ContactManager");
  Assert(r == 0, uint32_t(r), " could not find ContactManager Block ", nullptr);
  r = out->writeBlock("ContactManager");
  Assert(r > 0, uint32_t(r), " could not write ContactManager Block ", nullptr);
  r = in->readIdLong("MaxContacts", v14);
  Assert(r == 0, uint32_t(r), " could not find MaxContacts in ContactManager Block ", nullptr);
  r = out->writeIdLong("MaxContacts", v14);
  Assert(r > 0, uint32_t(r), " could not write MaxContacts in ContactManager Block ", nullptr);
  r = in->seekBlock("PotentialContactManager");
  Assert(r == 0, uint32_t(r), " could not find PotentialContactManager Block ", nullptr);
  r = out->writeBlock("PotentialContactManager");
  Assert(r > 0, uint32_t(r), " could not write PotentialContactManager Block ", nullptr);
  r = in->readIdLong("MaxPotentialContacts", v14);
  Assert(r == 0, uint32_t(r), " could not find MaxPotentialContacts in PotentialContactManager Block ", nullptr);
  r = out->writeIdLong("MaxPotentialContacts", v14);
  Assert(r > 0, uint32_t(r), " could not write MaxPotentialContacts in PotentialContactManager Block ", nullptr);
  r = in->seekBlock("ABLibraries");
  Assert(r == 0, uint32_t(r), " could not find ABLibraries Block ", nullptr);
  r = out->writeBlock("ABLibraries");
  Assert(r > 0, uint32_t(r), " could not write ABLibraries Block ", nullptr);
  for (int32_t library = 0;; ++library) {
    char key[256];
    std::sprintf(key, "Library%d", library);
    if (in->readIdString(key, buf, 0xff) != 0) break;
    r = out->writeIdString(key, buf);
    Assert(r > 0, uint32_t(r), " could not write library string in ABLibraries Block ", nullptr);
  }
  r = in->seekBlock("Smoke Manager");
  int32_t smokeIndex = 0;
  Assert(r == 0, uint32_t(r), " could not find Smoke Manager Block ", nullptr);
  r = out->writeBlock("Smoke Manager");
  Assert(r > 0, uint32_t(r), " could not write Smoke Manager Block ", nullptr);
  int32_t smokeTypes = 0;
  r = in->readIdLong("NumSmokeTypes", smokeTypes);
  Assert(r == 0, uint32_t(r), " could not find NumSmokeTypes in Smoke Manager Block ", nullptr);
  r = out->writeIdLong("NumSmokeTypes", smokeTypes);
  Assert(r > 0, uint32_t(r), " could not write NumSmokeTypes in Smoke Manager Block ", nullptr);
  r = in->readIdLong("MaxSmokesPerType", v14);
  Assert(r == 0, uint32_t(r), " could not find MaxSmokesPerType in Smoke Manager Block ", nullptr);
  r = out->writeIdLong("MaxSmokesPerType", v14);
  Assert(r > 0, uint32_t(r), " could not write MaxSmokesPerType in Smoke Manager Block ", nullptr);
  r = in->readIdULong("SmokeSphereHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not find SmokeSphereHeapSize in Smoke Manager Block ", nullptr);
  r = out->writeIdULong("SmokeSphereHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write SmokeSphereHeapSize in Smoke Manager Block ", nullptr);
  if (0 < smokeTypes) {
    do {
    char smokeKey[28];
      std::sprintf(smokeKey, "Smoke%d", smokeIndex);
    r = in->seekBlock(smokeKey);
  Assert(r == 0, uint32_t(r), " could not find smoke Block ", nullptr);
    r = out->writeBlock(smokeKey);
  Assert(r > 0, uint32_t(r), " could not write smoke Block ", nullptr);
  r = in->readIdLong("SmokeType", v14);
  Assert(r == 0, uint32_t(r), " could not find SmokeType in Smoke Block ", nullptr);
  r = out->writeIdLong("SmokeType", v14);
  Assert(r > 0, uint32_t(r), " could not write SmokeType in Smoke Block ", nullptr);
    ++smokeIndex;
    } while (smokeIndex < smokeTypes);
  }
  r = in->seekBlock("CollisionSystem");
  Assert(r == 0, uint32_t(r), " could not find CollisionSystem Block ", nullptr);
  r = out->writeBlock("CollisionSystem");
  Assert(r > 0, uint32_t(r), " could not write CollisionSystem Block ", nullptr);
  r = in->readIdULong("XGridSize", v8);
  Assert(r == 0, uint32_t(r), " could not find XGridSize in CollisionSystem Block ", nullptr);
  r = out->writeIdULong("XGridSize", v8);
  Assert(r > 0, uint32_t(r), " could not write XGridSize in CollisionSystem Block ", nullptr);
  r = in->readIdULong("YGridSize", v8);
  Assert(r == 0, uint32_t(r), " could not find YGridSize in CollisionSystem Block ", nullptr);
  r = out->writeIdULong("YGridSize", v8);
  Assert(r > 0, uint32_t(r), " could not write YGridSize in CollisionSystem Block ", nullptr);
  r = in->readIdULong("GridRadius", v8);
  Assert(r == 0, uint32_t(r), " could not find GridRadius in CollisionSystem Block ", nullptr);
  r = out->writeIdULong("GridRadius", v8);
  Assert(r > 0, uint32_t(r), " could not write GridRadius in CollisionSystem Block ", nullptr);
  r = in->readIdULong("MaxObjects", v8);
  Assert(r == 0, uint32_t(r), " could not find MaxObjects in CollisionSystem Block ", nullptr);
  r = out->writeIdULong("MaxObjects", v8);
  Assert(r > 0, uint32_t(r), " could not write MaxObjects in CollisionSystem Block ", nullptr);
  r = in->readIdULong("MaxCollisions", v8);
  Assert(r == 0, uint32_t(r), " could not find MaxCollisions in CollisionSystem Block ", nullptr);
  r = out->writeIdULong("MaxCollisions", v8);
  Assert(r > 0, uint32_t(r), " could not write MaxCollisions in CollisionSystem Block ", nullptr);
  r = in->readIdULong("MaxPending", v8);
  Assert(r == 0, uint32_t(r), " could not find MaxPending in CollisionSystem Block ", nullptr);
  r = out->writeIdULong("MaxPending", v8);
  Assert(r > 0, uint32_t(r), " could not write MaxPending in CollisionSystem Block ", nullptr);
  r = in->readIdULong("CollisionHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not find CollisionHeapSize in CollisionSystem Block ", nullptr);
  r = out->writeIdULong("CollisionHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write CollisionHeapSize in CollisionSystem Block ", nullptr);
  r = in->readIdFloat("WarningDist", f1c);
  Assert(r == 0, uint32_t(r), " could not find WarningDist in CollisionSystem Block ", nullptr);
  r = out->writeIdFloat("WarningDist", f1c);
  Assert(r > 0, uint32_t(r), " could not write WarningDist in CollisionSystem Block ", nullptr);
  r = in->readIdFloat("AlertTime", f1c);
  Assert(r == 0, uint32_t(r), " could not find AlertTime in CollisionSystem Block ", nullptr);
  r = out->writeIdFloat("AlertTime", f1c);
  Assert(r > 0, uint32_t(r), " could not write AlertTime in CollisionSystem Block ", nullptr);
  r = in->readIdULong("NumAlerts", v8);
  Assert(r == 0, uint32_t(r), " could not find NumAlerts in CollisionSystem Block ", nullptr);
  r = out->writeIdULong("NumAlerts", v8);
  Assert(r > 0, uint32_t(r), " could not write NumAlerts in CollisionSystem Block ", nullptr);
  r = in->seekBlock("StatusWindow");
  if (r == 0) {
  r = out->writeBlock("StatusWindow");
  Assert(r > 0, uint32_t(r), " could not write StatusWindow Block ", nullptr);
  r = in->readIdULong("PosX", v8);
  Assert(r == 0, uint32_t(r), " could not find PosX in StatusWindow Block ", nullptr);
  r = out->writeIdULong("PosX", v8);
  Assert(r > 0, uint32_t(r), " could not write PosX in StatusWindow Block ", nullptr);
  r = in->readIdULong("PosY", v8);
  Assert(r == 0, uint32_t(r), " could not find PosY in StatusWindow Block ", nullptr);
  r = out->writeIdULong("PosY", v8);
  Assert(r > 0, uint32_t(r), " could not write PosY in StatusWindow Block ", nullptr);
  r = in->readIdULong("Width", v8);
  Assert(r == 0, uint32_t(r), " could not find Width in StatusWindow Block ", nullptr);
  r = out->writeIdULong("Width", v8);
  Assert(r > 0, uint32_t(r), " could not write Width in StatusWindow Block ", nullptr);
  r = in->readIdULong("Height", v8);
  Assert(r == 0, uint32_t(r), " could not find Height in StatusWindow Block ", nullptr);
  r = out->writeIdULong("Height", v8);
  Assert(r > 0, uint32_t(r), " could not write Height in StatusWindow Block ", nullptr);
  }
  r = in->seekBlock("PaletteSystem");
  Assert(r == 0, uint32_t(r), " could not find PaletteSystem Block ", nullptr);
  r = out->writeBlock("PaletteSystem");
  Assert(r > 0, uint32_t(r), " could not write PaletteSystem Block ", nullptr);
  r = in->readIdString("PaletteSystem", buf, 0xff);
  Assert(r == 0, uint32_t(r), " could not find PaletteSystem in PaletteSystem Block ", nullptr);
  r = out->writeIdString("PaletteSystem", buf);
  Assert(r > 0, uint32_t(r), " could not write PaletteSystem in PaletteSystem Block ", nullptr);
  r = in->seekBlock("Music");
  Assert(r == 0, uint32_t(r), " could not find Music block in Scenario File ", nullptr);
  r = out->writeBlock("Music");
  Assert(r > 0, uint32_t(r), " could not write Music block in Scenario File ", nullptr);
  r = in->readIdUChar("scenarioTuneNum", u78);
  Assert(r == 0, uint32_t(r), " could not find ScenarioTuneNum in Music block in Scenario File ", nullptr);
  r = out->writeIdUChar("scenarioTuneNum", u78);
  Assert(r > 0, uint32_t(r), " could not write ScenarioTuneNum in Music block in Scenario File ", nullptr);
  r = in->seekBlock("Artillery");
  Assert(r == 0, uint32_t(r), " could not find Artillery block in Scenario File ", nullptr);
  r = out->writeBlock("Artillery");
  Assert(r > 0, uint32_t(r), " could not write Artillery block in Scenario File ", nullptr);
  r = in->readIdULong("NumStrikes", v8);
  if (r != 0) {
  r = in->readIdLong("NumLargeStrikes", strikes[0]);
  Assert(r == 0, 0, " Artillery is in neither of the two known states ", nullptr);
  out->writeIdLong("NumLargeStrikes", strikes[0]);
  in->readIdLong("NumSmallStrikes", strikes[1]);
  out->writeIdLong("NumSmallStrikes", strikes[1]);
  in->readIdLong("NumSensorStrikes", strikes[2]);
  out->writeIdLong("NumSensorStrikes", strikes[2]);
  in->readIdLong("NumCameraStrikes", strikes[3]);
  out->writeIdLong("NumCameraStrikes", strikes[3]);
  }
  r = in->seekBlock("GameScale");
  Assert(r == 0, uint32_t(r), " could not find GameScale block in Scenario File ", nullptr);
  r = out->writeBlock("GameScale");
  Assert(r > 0, uint32_t(r), " could not write GameScale block in Scenario File ", nullptr);
  r = in->readIdFloat("WorldUnitsPerMeter", f1c);
  Assert(r == 0, uint32_t(r), " could not find worldUnitsperMeter in GameScale block in Scenario File ", nullptr);
  r = out->writeIdFloat("WorldUnitsPerMeter", f1c);
  Assert(r > 0, uint32_t(r), " could not write worldUnitsperMeter in GameScale block in Scenario File ", nullptr);
  r = in->readIdFloat("MetersPerWorldUnit", f1c);
  Assert(r == 0, uint32_t(r), " could not find MetersperWorldUnit in GameScale block in Scenario File ", nullptr);
  r = out->writeIdFloat("MetersPerWorldUnit", f1c);
  Assert(r > 0, uint32_t(r), " could not write MetersperWorldUnit in GameScale block in Scenario File ", nullptr);
  r = in->readIdULong("Duration", v8);
  Assert(r == 0, uint32_t(r), " could not find Duration in GameScale block in Scenario File ", nullptr);
  r = out->writeIdULong("Duration", v8);
  Assert(r > 0, uint32_t(r), " could not write Duration in GameScale block in Scenario File ", nullptr);
  r = in->readIdFloat("CycleLength", f1c);
  Assert(r == 0, uint32_t(r), " could not find CycleLength in GameScale block in Scenario File ", nullptr);
  r = out->writeIdFloat("CycleLength", f1c);
  Assert(r > 0, uint32_t(r), " could not write CycleLength in GameScale block in Scenario File ", nullptr);
  in->readIdULong("SingleStep", v8);
  out->writeIdULong("SingleStep", v8);
  r = in->seekBlock("ElementSystem");
  Assert(r == 0, uint32_t(r), " could not find ElementSystem block in Scenario File ", nullptr);
  r = out->writeBlock("ElementSystem");
  Assert(r > 0, uint32_t(r), " could not write ElementSystem block in Scenario File ", nullptr);
  r = in->readIdULong("ElementHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not find ElementHeapSize in ElementSystem block in Scenario File ", nullptr);
  r = out->writeIdULong("ElementHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write ElementHeapSize in ElementSystem block in Scenario File ", nullptr);
  r = in->readIdULong("MaxElements", v8);
  Assert(r == 0, uint32_t(r), " could not find MaxElements in ElementSystem block in Scenario File ", nullptr);
  r = out->writeIdULong("MaxElements", v8);
  Assert(r > 0, uint32_t(r), " could not write MaxElements in ElementSystem block in Scenario File ", nullptr);
  r = in->readIdULong("MaxGroups", v8);
  Assert(r == 0, uint32_t(r), " could not find MaxGroups in ElementSystem block in Scenario File ", nullptr);
  r = out->writeIdULong("MaxGroups", v8);
  Assert(r > 0, uint32_t(r), " could not write MaxGroups in ElementSystem block in Scenario File ", nullptr);
  r = in->seekBlock("SensorContactShape");
  Assert(r == 0, uint32_t(r), " could not find SensorContactShape block in Scenario File ", nullptr);
  r = out->writeBlock("SensorContactShape");
  Assert(r > 0, uint32_t(r), " could not write SensorContactShape block in Scenario File ", nullptr);
  r = in->readIdString("shapeName", buf, 0x4f);
  Assert(r == 0, uint32_t(r), " could not find ShapeName in SensorContactShape block in Scenario File ", nullptr);
  r = out->writeIdString("shapeName", buf);
  Assert(r > 0, uint32_t(r), " could not write ShapeName in SensorContactShape block in Scenario File ", nullptr);
  r = in->seekBlock("CraterSystem");
  Assert(r == 0, uint32_t(r), " could not find CraterSystem Block in Scenario File ", nullptr);
  r = out->writeBlock("CraterSystem");
  Assert(r > 0, uint32_t(r), " could not write CraterSystem Block in Scenario File ", nullptr);
  r = in->readIdLong("NumCraters", v14);
  Assert(r == 0, uint32_t(r), " could not find NumCraters in CraterSystem Block in Scenario File ", nullptr);
  r = out->writeIdLong("NumCraters", v14);
  Assert(r > 0, uint32_t(r), " could not write NumCraters in CraterSystem Block in Scenario File ", nullptr);
  r = in->readIdULong("CraterShapeSize", v8);
  Assert(r == 0, uint32_t(r), " could not find CraterShapeSize in CraterSystem Block in Scenario File ", nullptr);
  r = out->writeIdULong("CraterShapeSize", v8);
  Assert(r > 0, uint32_t(r), " could not write CraterShapeSize in CraterSystem Block in Scenario File ", nullptr);
  r = in->readIdString("CraterFile", buf, 0xf);
  Assert(r == 0, uint32_t(r), " could not find CraterFile in CraterSystem Block in Scenario File ", nullptr);
  r = out->writeIdString("CraterFile", buf);
  Assert(r > 0, uint32_t(r), " could not write CraterFile in CraterSystem Block in Scenario File ", nullptr);
  r = in->seekBlock("CameraSystem");
  Assert(r == 0, uint32_t(r), " could not Find CameraSystem Block ", nullptr);
  r = out->writeBlock("CameraSystem");
  Assert(r > 0, uint32_t(r), " could not write CameraSystem Block ", nullptr);
  r = in->readIdULong("CameraHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not Find CameraHeapSize in CameraSystem Block ", nullptr);
  r = out->writeIdULong("CameraHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write CameraHeapSize in CameraSystem Block ", nullptr);
  r = in->readIdString("CameraFileName", buf, 0x4f);
  Assert(r == 0, uint32_t(r), " could not Find CameraFileName in CameraSystem Block ", nullptr);
  r = out->writeIdString("CameraFileName", buf);
  Assert(r > 0, uint32_t(r), " could not write CameraFileName in CameraSystem Block ", nullptr);
  r = in->seekBlock("ObjectSystem");
  Assert(r == 0, uint32_t(r), " could not Find ObjectSystem Block ", nullptr);
  r = out->writeBlock("ObjectSystem");
  Assert(r > 0, uint32_t(r), " could not write ObjectSystem Block ", nullptr);
  r = in->readIdULong("ObjectHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not Find objectHeapSize in ObjectSystem Block ", nullptr);
  r = out->writeIdULong("ObjectHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write objectHeapSize in ObjectSystem Block ", nullptr);
  r = in->readIdULong("ObjectTypeHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not Find ObjectTypeHeapSzize in ObjectSystem Block ", nullptr);
  r = out->writeIdULong("ObjectTypeHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write ObjectTypeHeapSzize in ObjectSystem Block ", nullptr);
  r = in->readIdULong("NumObjects", v8);
  Assert(r == 0, uint32_t(r), " could not Find NumObjects in ObjectSystem Block ", nullptr);
  r = out->writeIdULong("NumObjects", v8);
  Assert(r > 0, uint32_t(r), " could not write NumObjects in ObjectSystem Block ", nullptr);
  r = in->readIdString("ObjectFileName", buf, 0x4f);
  Assert(r == 0, uint32_t(r), " could not Find ObjectFileName in ObjectSystem Block ", nullptr);
  r = out->writeIdString("ObjectFileName", buf);
  Assert(r > 0, uint32_t(r), " could not write ObjectFileName in ObjectSystem Block ", nullptr);
  r = in->seekBlock("SpriteSystem");
  Assert(r == 0, uint32_t(r), " could not Find SpriteSystem Block ", nullptr);
  r = out->writeBlock("SpriteSystem");
  Assert(r > 0, uint32_t(r), " could not write SpriteSystem Block ", nullptr);
  r = in->readIdULong("SpriteHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not Find SpriteHeapSize in SpriteSystem Block ", nullptr);
  r = out->writeIdULong("SpriteHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write SpriteHeapSize in SpriteSystem Block ", nullptr);
  r = in->readIdULong("SpriteManagerHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not Find SpriteManagerHeapSize in SpriteSystem Block ", nullptr);
  r = out->writeIdULong("SpriteManagerHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write SpriteManagerHeapSize in SpriteSystem Block ", nullptr);
  r = in->readIdULong("SpriteDataHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not Find SpriteDataHeapSize in SpriteSystem Block ", nullptr);
  r = out->writeIdULong("SpriteDataHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write SpriteDataHeapSize in SpriteSystem Block ", nullptr);
  r = in->readIdString("SpriteFileName", buf, 0x4f);
  Assert(r == 0, uint32_t(r), " could not Find SpriteFileName in SpriteSystem Block ", nullptr);
  r = out->writeIdString("SpriteFileName", buf);
  Assert(r > 0, uint32_t(r), " could not write SpriteFileName in SpriteSystem Block ", nullptr);
  r = in->readIdString("ShapeFileName", buf, 0x4f);
  Assert(r == 0, uint32_t(r), " could not Find ShapeFileName in SpriteSystem Block ", nullptr);
  r = out->writeIdString("ShapeFileName", buf);
  Assert(r > 0, uint32_t(r), " could not write ShapeFileName in SpriteSystem Block ", nullptr);
  r = in->seekBlock("SpriteManager");
  Assert(r == 0, uint32_t(r), " could not Find SpriteManager Block ", nullptr);
  r = out->writeBlock("SpriteManager");
  Assert(r > 0, uint32_t(r), " could not write SpriteManager Block ", nullptr);
  r = in->readIdULong("LegHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not Find LegHeapSize in SpriteManager Block ", nullptr);
  r = out->writeIdULong("LegHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write LegHeapSize in SpriteManager Block ", nullptr);
  r = in->readIdULong("TorsoHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not Find TorsoHeapSize in SpriteManager Block ", nullptr);
  r = out->writeIdULong("TorsoHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write TorsoHeapSize in SpriteManager Block ", nullptr);
  r = in->readIdULong("RightArmHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not Find RightArmHeapSize in SpriteManager Block ", nullptr);
  r = out->writeIdULong("RightArmHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write RightArmHeapSize in SpriteManager Block ", nullptr);
  r = in->readIdULong("LeftArmHeapSize", v8);
  Assert(r == 0, uint32_t(r), " could not Find LeftArmHeapSize in SpriteManager Block ", nullptr);
  r = out->writeIdULong("LeftArmHeapSize", v8);
  Assert(r > 0, uint32_t(r), " could not write LeftArmHeapSize in SpriteManager Block ", nullptr);
  r = in->readIdULong("TotalMechs", v8);
  Assert(r == 0, uint32_t(r), " could not Find TotalMechs in SpriteManager Block ", nullptr);
  r = out->writeIdULong("TotalMechs", v8);
  Assert(r > 0, uint32_t(r), " could not write TotalMechs in SpriteManager Block ", nullptr);
  in->readIdULong("Use90Pixel", v8);
  out->writeIdULong("Use90Pixel", v8);
  r = in->seekBlock("TerrainSystem");
  Assert(r == 0, uint32_t(r), " could not find TerrainSystem block ", nullptr);
  r = out->writeBlock("TerrainSystem");
  Assert(r > 0, uint32_t(r), " could not write TerrainSystem block ", nullptr);
  r = in->readIdString("TerrainFileName", buf, 0x4f);
  Assert(r == 0, uint32_t(r), " could not find TerrainFileName in TerrainSystem block ", nullptr);
  r = out->writeIdString("TerrainFileName", buf);
  Assert(r > 0, uint32_t(r), " could not write TerrainFileName in TerrainSystem block ", nullptr);
  in->readIdString("TacMapGifName", buf, 0x4f);
  out->writeIdString("TacMapGifName", buf);
  r = in->seekBlock("Script");
  Assert(r == 0, uint32_t(r), " could not find Script Block ", nullptr);
  r = out->writeBlock("Script");
  Assert(r > 0, uint32_t(r), " could not write Script Block ", nullptr);
  r = in->readIdString("ScenarioScript", buf, 0x4f);
  Assert(r == 0, uint32_t(r), " could not find ScenarioScript in Script Block ", nullptr);
  r = out->writeIdString("ScenarioScript", buf);
  Assert(r > 0, uint32_t(r), " could not write ScenarioScript in Script Block ", nullptr);
}

// MCX.EXE 2.99.7.2601 @ 0x006f8632 (Logistics::prepareScenario, section D)
void Logistics::prepareScenarioParts(ScenarioPrep& p) {
  FitIniFile* in = p.in;
  FitIniFile* out = p.out;
  int32_t& r = p.r;
  uint32_t& v8 = p.v8;
  int32_t& v14 = p.v14;
  float& f1c = p.f1c;
  char* buf = p.buf;
  char& c4c = p.c4c;
  int32_t playerPart = 0;
  char name[24];  // FIX (A): docs/fixes.md (the block names).
  r = in->seekBlock("Warriors");
  Assert(r == 0, 0, " Could not find Warriors Block ", nullptr);
  p.numWarriors = 0;
  r = in->readIdULong("NumWarriors", p.numWarriors);
  Assert(r == 0, uint32_t(r), " Could not find NumWarriors in Warriors Block ", nullptr);
  // FIX (A): docs/fixes.md (Logistics::prepareScenario)
  const size_t pilotBytes = size_t(p.numWarriors) * 2 + 2;
  uint8_t* pilots = static_cast<uint8_t*>(::operator new(pilotBytes));
  std::memset(pilots, 0, pilotBytes);
  auto pilotAt = [&](uint32_t i) -> uint8_t { return i < pilotBytes ? pilots[i] : uint8_t(0); };
  r = in->seekBlock("Parts");
  Assert(r == 0, uint32_t(r), " Could not find Parts Block ", nullptr);
  p.numParts = 0;
  r = in->readIdULong("NumParts", p.numParts);
  Assert(r == 0, uint32_t(r), " Could not find NumParts in Parts Block ", nullptr);
  if (p.numParts != 0 && 1 < int32_t(p.numParts + 1)) {
    for (int32_t part = 1; part < int32_t(p.numParts + 1); ++part) {
      std::sprintf(name, "Part%d", part);
      r = in->seekBlock(name);
      Assert(r == 0, uint32_t(r), " Could not find PartNumber Block ", nullptr);
      const int32_t played = in->readIdBoolean("PlayerPart", playerPart);
      if (played != 0 || playerPart == 0) {
        r = in->readIdULong("Pilot", v8);
        Assert(r == 0, uint32_t(r), " Could not find Pilot in PartNumber Block ", nullptr);
        if (v8 < pilotBytes) pilots[v8] = uint8_t(part);
      }
    }
  }
  uint32_t warrior = 1;
  if (p.numWarriors != 0 && 1 < int32_t(p.numWarriors + 1)) {
    for (uint32_t pilot = 1; int32_t(pilot) < int32_t(p.numWarriors + 1); ++pilot) {
      if (pilots[pilot] == 0) continue;
      pilots[p.numWarriors + pilot] = uint8_t(warrior);
      std::sprintf(name, "Warrior%d", pilot);
      int32_t found = in->seekBlock(name);
      Assert(found == 0, pilot, " Could not find Warrior Number Block ", nullptr);
      const uint32_t number = warrior++;
      std::sprintf(name, "Warrior%d", number);
      found = out->writeBlock(name);
      Assert(found > 0, pilot, " Could not find Warrior Number Block ", nullptr);
      found = in->readIdString("Profile", buf, 99);
      Assert(found == 0, 0, " Could not find Warrior Profile in Warrior Number Block ", nullptr);
      found = out->writeIdString("Profile", buf);
      Assert(found > 0, 0, " Could not write Warrior Profile in Warrior Number Block ", nullptr);
      r = in->readIdString("Brain", buf, 0x7f);
      Assert(r == 0, uint32_t(r), " Could not find Warrior Brain in Warrior Number Block ", nullptr);
      r = out->writeIdString("Brain", buf);
      Assert(r > 0, uint32_t(r), " Could not write Warrior Brain in Warrior Number Block ", nullptr);
    }
  }
  p.nextWarrior = warrior;
  // FIX (A): docs/fixes.md (Logistics::prepareScenario)
  for (int32_t& entry : p.partOf) entry = -1;
  uint32_t next = 1;
  if (p.numParts != 0 && 1 < int32_t(p.numParts + 1)) {
    for (int32_t part = 1; part < int32_t(p.numParts + 1); ++part) {
      std::sprintf(name, "Part%d", part);
      r = in->seekBlock(name);
      Assert(r == 0, uint32_t(r), " Could not find PartNumber Block ", nullptr);
      const int32_t played = in->readIdBoolean("PlayerPart", playerPart);
      if (played != 0 || playerPart == 0) {
        if (part < 256) p.partOf[part] = int32_t(next);
        const uint32_t number = next++;
        std::sprintf(name, "Part%d", number);
        r = out->writeBlock(name);
        Assert(r > 0, uint32_t(r), " Could not write PartNumber Block ", nullptr);
      r = in->readIdULong("ObjectNumber", v8);
      Assert(r == 0, uint32_t(r), " Could not find ObjectNumber in PartNumber Block ", nullptr);
      r = out->writeIdULong("ObjectNumber", v8);
      Assert(r > 0, uint32_t(r), " Could not write ObjectNumber in PartNumber Block ", nullptr);
      r = in->readIdULong("ControlType", v8);
      Assert(r == 0, uint32_t(r), " Could not find ControlType in PartNumber Block ", nullptr);
      r = out->writeIdULong("ControlType", v8);
      Assert(r > 0, uint32_t(r), " Could not write ControlType in PartNumber Block ", nullptr);
      r = in->readIdULong("ControlDataType", v8);
      Assert(r == 0, uint32_t(r), " Could not find ControlDataType in PartNumber Block ", nullptr);
      r = out->writeIdULong("ControlDataType", v8);
      Assert(r > 0, uint32_t(r), " Could not write ControlDataType in PartNumber Block ", nullptr);
      r = in->readIdString("ObjectProfile", buf, 9);
      Assert(r == 0, uint32_t(r), " Could not find ObjectProfile in PartNumber Block ", nullptr);
      r = out->writeIdString("ObjectProfile", buf);
      Assert(r > 0, uint32_t(r), " Could not write ObjectProfile in PartNumber Block ", nullptr);
      r = in->readIdULong("Pilot", v8);
      Assert(r == 0, uint32_t(r), " Could not find Pilot in PartNumber Block ", nullptr);
      r = out->writeIdULong("Pilot", uint32_t(int32_t(int8_t(pilotAt(p.numWarriors + v8)))));
      Assert(r > 0, uint32_t(r), " Could not write Pilot in PartNumber Block ", nullptr);
      r = in->readIdFloat("PositionX", f1c);
      Assert(r == 0, uint32_t(r), " Could not find PositionX in PartNumber Block ", nullptr);
      r = out->writeIdFloat("PositionX", f1c);
      Assert(r > 0, uint32_t(r), " Could not write PositionX in PartNumber Block ", nullptr);
      r = in->readIdFloat("PositionY", f1c);
      Assert(r == 0, uint32_t(r), " Could not find PositionY in PartNumber Block ", nullptr);
      r = out->writeIdFloat("PositionY", f1c);
      Assert(r > 0, uint32_t(r), " Could not write PositionY in PartNumber Block ", nullptr);
      r = in->readIdFloat("PositionZ", f1c);
      Assert(r == 0, uint32_t(r), " Could not find PositionZ in PartNumber Block ", nullptr);
      r = out->writeIdFloat("PositionZ", f1c);
      Assert(r > 0, uint32_t(r), " Could not write PositionZ in PartNumber Block ", nullptr);
      r = in->readIdFloat("Rotation", f1c);
      Assert(r == 0, uint32_t(r), " Could not find Rotation in PartNumber Block ", nullptr);
      r = out->writeIdFloat("Rotation", f1c);
      Assert(r > 0, uint32_t(r), " Could not write Rotation in PartNumber Block ", nullptr);
      r = in->readIdChar("TeamId", c4c);
      Assert(r == 0, uint32_t(r), " Could not find TeamId in PartNumber Block ", nullptr);
      r = out->writeIdChar("TeamId", c4c);
      Assert(r > 0, uint32_t(r), " Could not write TeamId in PartNumber Block ", nullptr);
      r = in->readIdChar("CommanderId", c4c);
      Assert(r == 0, uint32_t(r), " Could not find CommanderId in PartNumber Block ", nullptr);
      r = out->writeIdChar("CommanderId", c4c);
      Assert(r > 0, uint32_t(r), " Could not write CommanderId in PartNumber Block ", nullptr);
      r = in->readIdULong("Gesture", v8);
      Assert(r == 0, uint32_t(r), " Could not find Gesture in PartNumber Block ", nullptr);
      r = out->writeIdULong("Gesture", v8);
      Assert(r > 0, uint32_t(r), " Could not write Gesture in PartNumber Block ", nullptr);
      r = in->readIdFloat("Velocity", f1c);
      Assert(r == 0, uint32_t(r), " Could not find Velocity in PartNumber Block ", nullptr);
      r = out->writeIdFloat("Velocity", f1c);
      Assert(r > 0, uint32_t(r), " Could not write Velocity in PartNumber Block ", nullptr);
      r = in->readIdLong("Active", v14);
      Assert(r == 0, uint32_t(r), " Could not find Active Flag in PartNumber Block ", nullptr);
      r = out->writeIdLong("Active", v14);
      Assert(r > 0, uint32_t(r), " Could not write Active Flag in PartNumber Block ", nullptr);
      r = in->readIdLong("Exists", v14);
      Assert(r == 0, uint32_t(r), " Could not find Exists Flag in PartNumber Block ", nullptr);
      r = out->writeIdLong("Exists", v14);
      Assert(r > 0, uint32_t(r), " Could not write Exists Flag in PartNumber Block ", nullptr);
      r = in->readIdChar("MyIcon", c4c);
      Assert(r == 0, uint32_t(r), " Could not find MyIcon in PartNumber Block ", nullptr);
      r = out->writeIdChar("MyIcon", c4c);
      Assert(r > 0, uint32_t(r), " Could not write MyIcon in PartNumber Block ", nullptr);
      }
    }
  }
  p.nextPart = next;
  ::operator delete(pilots);
}

// MCX.EXE 2.99.7.2601 @ 0x006f8f30 (Logistics::prepareScenario, section E)
void Logistics::prepareScenarioObjectives(ScenarioPrep& p) {
  FitIniFile* in = p.in;
  FitIniFile* out = p.out;
  int32_t& r = p.r;
  uint32_t& v8 = p.v8;
  int32_t& v14 = p.v14;
  float& f1c = p.f1c;
  char* buf = p.buf;
  char name[24];
  r = in->seekBlock("Elemental Carriers");
  if (r == 0) {
    r = out->writeBlock("Elemental Carriers");
    Assert(r > 0, uint32_t(r), " Could not write Elemental Carriers Block ", nullptr);
    int32_t carriers = 0;
    int32_t carrier = 0;
    r = in->readIdLong("Carriers", carriers);
    Assert(r == 0, uint32_t(r), " Could not read carriers in elemental carriers block", nullptr);
    r = out->writeIdLong("Carriers", carriers);
    Assert(r > 0, uint32_t(r), " Could not write carriers in elemental carriers block", nullptr);
    for (int32_t carrierIndex = 0; carrierIndex < carriers; ++carrierIndex) {
      std::sprintf(name, "ECarrier%d", carrierIndex);
      r = in->seekBlock(name);
      Assert(r == 0, uint32_t(r), " Could not find carrier block", nullptr);
      r = out->writeBlock(name);
      Assert(r > 0, uint32_t(r), " Could not write carrier block", nullptr);
      r = in->readIdLong("Carrier", carrier);
      Assert(r == 0, uint32_t(r), " Could not read carrier in carrier block", nullptr);
      Assert(carrier < int32_t(p.nextPart), uint32_t(carrier), "Illegal part number for elemental carrier", nullptr);
      r = out->writeIdLong("Carrier", carrier);
      Assert(r > 0, uint32_t(r), " Could not write carrier in carrier block", nullptr);
      for (int32_t elemental = 0; elemental < 10; ++elemental) {
        std::sprintf(name, "Elemental%d", elemental);
        if (in->readIdLong(name, v14) != 0) break;
        r = out->writeIdLong(name, v14);
        Assert(r > 0, uint32_t(r), " Could not write elemental in carrier block", nullptr);
      }
    }
  }
  r = in->seekBlock("Objectives");
  Assert(r == 0, uint32_t(r), " Could not find Objective Block ", nullptr);
  r = out->writeBlock("Objectives");
  Assert(r > 0, uint32_t(r), " Could not write Objective Block ", nullptr);
  r = in->readIdLong("TimeLeft", v14);
  if (r != 0) v14 = -1;
  r = out->writeIdLong("TimeLeft", v14);
  Assert(r > 0, uint32_t(r), " Could not write TimeLeft in Objective Block ", nullptr);
  uint32_t numObjectives = 0;
  r = in->readIdULong("NumObjectives", numObjectives);
  Assert(r == 0, uint32_t(r), " Could not find numObjectives in Objective Block ", nullptr);
  Assert(numObjectives < 9, uint32_t(r), " Too Many Objectives ", nullptr);
  r = out->writeIdULong("NumObjectives", numObjectives);
  Assert(r > 0, uint32_t(r), " Could not write numObjectives in Objective Block ", nullptr);
  uint32_t numInner = 0;
  if (in->readIdULong("NumInnerSphereObjectives", numInner) != 0) numInner = 0;
  uint32_t numClan = 0;
  if (in->readIdULong("NumClanObjectives", numClan) != 0) numClan = 0;
  r = out->writeIdULong("NumObjectives", numObjectives);
  Assert(r > 0, uint32_t(r), " Could not write numObjectives in Objective Block ", nullptr);
  if (numInner != 0 || numClan != 0) {
    r = out->writeIdULong("NumInnerSphereObjectives", numInner);
    Assert(r > 0, uint32_t(r), " Could not write numInnerSphereObjectives in Objective Block ", nullptr);
    r = out->writeIdULong("NumClanObjectives", numClan);
    Assert(r > 0, uint32_t(r), " Could not write numClanObjectives in Objective Block ", nullptr);
  }
  if (numObjectives != 0) {
    for (uint32_t objective = 0; objective < numObjectives; ++objective) {
      std::sprintf(name, "Objective%d", objective);
      const int32_t found = in->seekBlock(name);
      Assert(found == 0, objective, " Could not find ObjectiveNumber Block ", nullptr);
      const int32_t written = out->writeBlock(name);
      Assert(written > 0, objective, " Could not write ObjectiveNumber Block ", nullptr);
      r = in->readIdString("Name", buf, 0xff);
      Assert(r == 0, uint32_t(r), " Could not find Name in Objective Block ", nullptr);
      r = out->writeIdString("Name", buf);
      Assert(r > 0, uint32_t(r), " Could not write Name in Objective Block ", nullptr);
      r = in->readIdULong("Type", v8);
      Assert(r == 0, uint32_t(r), " Could not find Type in Objective Block ", nullptr);
      r = out->writeIdULong("Type", v8);
      Assert(r > 0, uint32_t(r), " Could not write Type in Objective Block ", nullptr);
      r = in->readIdFloat("TimeLeft", f1c);
      Assert(r == 0, uint32_t(r), " Could not find TimeLeft in Objective Block ", nullptr);
      r = out->writeIdFloat("TimeLeft", f1c);
      Assert(r > 0, uint32_t(r), " Could not write TimeLeft in Objective Block ", nullptr);
      r = in->readIdULong("Status", v8);
      Assert(r == 0, uint32_t(r), " Could not find Status in Objective Block", nullptr);
      r = out->writeIdULong("Status", v8);
      Assert(r > 0, uint32_t(r), " Could not write Status in Objective Block", nullptr);
      r = in->readIdLong("Points", v14);
      if (r != 0) v14 = 0;
      r = out->writeIdLong("Points", v14);
      Assert(r > 0, uint32_t(r), " Could not write Points in Objective Block", nullptr);
      r = in->readIdFloat("Radius", f1c);
      if (r != 0) f1c = 0.0f;
      r = out->writeIdFloat("Radius", f1c);
      Assert(r > 0, uint32_t(r), " Could not write Radius in Objective Block", nullptr);
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006f94f6 (Logistics::prepareScenario, section F)
void Logistics::prepareScenarioTeams(ScenarioPrep& p) {
  FitIniFile* in = p.in;
  FitIniFile* out = p.out;
  int32_t& r = p.r;
  uint32_t& v8 = p.v8;
  int32_t& v14 = p.v14;
  float& f1c = p.f1c;
  char* buf = p.buf;
  int32_t allied = 0;
  r = in->seekBlock("Teams");
  Assert(r == 0, uint32_t(r), " Could not find Teams Block in Scenario ", nullptr);
  r = out->writeBlock("Teams");
  Assert(r > 0, uint32_t(r), " Could not write Teams Block", nullptr);
  r = in->readIdBoolean("AlliedTeam", allied);
  Assert(r == 0, uint32_t(r), " Could not find Allied Team flag in Scenario ", nullptr);
  r = out->writeIdBoolean("AlliedTeam", allied);
  Assert(r > 0, uint32_t(r), " Could not write AlliedTeam Flag", nullptr);
  auto copyGroups = [&](const char* format, const char* blockMessage, const char* findMessage, const char* writeMessage) {
    char name[128];
    int32_t group = 0;
    std::sprintf(name, format, group);
    int32_t found = in->seekBlock(name);
    while (found == 0) {
      r = out->writeBlock(name);
      Assert(r > 0, uint32_t(r), blockMessage, nullptr);
      int32_t mates[12] = {};
      r = in->readIdLongArray("Mates", mates, 12);
      Assert(r == 0, uint32_t(r), findMessage, nullptr);
      // FIX (A): docs/fixes.md (Logistics::prepareScenario)
      for (int32_t i = 0; i < 5; ++i)
        if (0 < mates[i]) mates[i] = mates[i] < 256 ? p.partOf[mates[i]] : -1;
      r = out->writeIdLongArray("Mates", mates, 12);
      Assert(r > 0, uint32_t(r), writeMessage, nullptr);
      ++group;
      std::sprintf(name, format, group);
      found = in->seekBlock(name);
    }
  };
  copyGroups("Commander1Group:%d", " could not write Commander1Groupx in Scenario File ",
             " could not find Mates in ClanTeam in Scenario File ", " could not write Mates in ClanTeam in Scenario File ");
  copyGroups("Commander2Group:%d", " could not write Commander2Groupx in Scenario File ",
             " could not find Mates in AlliedTeam in Scenario File ", " could not write Mates in AlliedTeam in Scenario File ");
}

// MCX.EXE 2.99.7.2601 @ 0x006f9858 (Logistics::prepareScenario, section G)
void Logistics::prepareScenarioInactive(ScenarioPrep& p) {
  FitIniFile* in = p.in;
  int32_t& r = p.r;
  char* buf = p.buf;
  char name[256];
  r = in->seekBlock("Parts");
  Assert(r == 0, uint32_t(r), " Could not find Parts Block ", nullptr);
  r = in->readIdULong("NumParts", p.v8);
  Assert(r == 0, uint32_t(r), "Could not read Num Parts ", nullptr);
  p.inactivePart[0] = -1;
  for (int32_t& flag : p.inactiveIsMech) flag = 0;
  p.inactiveParts = 0;
  p.inactiveMechs = 0;
  p.inactiveVehicles = 0;
  for (int32_t part = 1; part <= int32_t(p.v8); ++part) {
    std::sprintf(buf, "Part%d", part);
    r = in->seekBlock(buf);
    Assert(r == 0, uint32_t(r), " Could not locate part block", nullptr);
    r = in->readIdChar("TeamId", p.c4c);
    Assert(r == 0, uint32_t(r), "Could not read alignment", nullptr);
    if (p.c4c != 0) continue;
    int32_t active = 0;
    r = in->readIdLong("Active", active);
    Assert(r == 0, uint32_t(r), " Could not read Active ", nullptr);
    int32_t capturable = 0;
    if (in->readIdBoolean("Capturable", capturable) != 0) capturable = 0;
    if (active != 0 && capturable == 0) continue;
    const uint32_t slot = p.inactiveParts;
    // FIX (A): docs/fixes.md (Logistics::prepareScenario)
    if (slot < 8) p.inactivePart[slot] = part;
    ++p.inactiveParts;
    Assert(p.inactiveParts < 5, p.inactiveParts, " Too Many Inactive parts.  Only allowed 4!! ", nullptr);
    r = in->readIdString("ObjectProfile", buf, 9);
    Assert(r == 0, uint32_t(r), " Could not find ObjectProfile in PartNumber Block ", nullptr);
    if (std::strstr(buf, "v") == nullptr && std::strstr(buf, "V") == nullptr) {
      float* pos = p.mechPos[p.inactiveMechs < 8 ? p.inactiveMechs : 7];
      r = in->readIdFloat("PositionX", pos[0]);
      Assert(r == 0, uint32_t(r), " Could not find Raven Part Position ", nullptr);
      r = in->readIdFloat("PositionY", pos[1]);
      Assert(r == 0, uint32_t(r), " Could not find Raven Part Position ", nullptr);
      r = in->readIdFloat("Rotation", pos[2]);
      Assert(r == 0, uint32_t(r), " Could not find Raven Part Rotation ", nullptr);
      logFields.mechsB->addMech(buf, 0, 0, 1);
      LogMech* mech = nullptr;
      logFields.mechsB->getMechInfo(0, &mech);
      mech->assigned = 1;
      mech->deployed = 1;
      mech->notMineYet = 1;
      std::strncpy(mech->fileName, buf, 9);
      if (slot < 8) p.inactiveIsMech[slot] = 1;
      ++p.inactiveMechs;
      uint32_t pilot = 0;
      r = in->readIdULong("Pilot", pilot);
      Assert(r == 0, uint32_t(r), " No pilot for this part ", nullptr);
      std::sprintf(name, "Warrior%d", pilot);
      r = in->seekBlock(name);
      Assert(r == 0, uint32_t(r), " could not find pilot block for Raven System ", nullptr);
      char profile[0x31 + 3] = {};
      r = in->readIdString("Profile", profile, 0x31);
      Assert(r == 0, uint32_t(r), " could not find pilot profile for Raven System ", nullptr);
      logFields.warriorsB->addWarrior(profile, 0);
      LogWarrior* warrior = nullptr;
      logFields.warriorsB->getWarriorInfo(0, warrior);
      warrior->notMineYet = 1;
    } else {
      float* pos = p.vehPos[p.inactiveVehicles < 8 ? p.inactiveVehicles : 7];
      r = in->readIdFloat("PositionX", pos[0]);
      Assert(r == 0, uint32_t(r), " Could not find Raven Part Position ", nullptr);
      r = in->readIdFloat("PositionY", pos[1]);
      Assert(r == 0, uint32_t(r), " Could not find Raven Part Position ", nullptr);
      r = in->readIdFloat("Rotation", pos[2]);
      Assert(r == 0, uint32_t(r), " Could not find Raven Part Rotation ", nullptr);
      logFields.vehiclesB->addVehicle(buf, 0, 0, 1);
      LogVehicle* vehicle = nullptr;
      logFields.vehiclesB->getVehicleInfo(0, vehicle);
      vehicle->assigned = 1;
      vehicle->deployed = 1;
      vehicle->field80 = 1;
      std::strncpy(vehicle->fileName, buf, 9);
      ++p.inactiveVehicles;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006f9d3e (Logistics::prepareScenario, section H)
void Logistics::prepareScenarioLance(ScenarioPrep& p) {
  int32_t mechTop = int32_t(p.inactiveMechs) - 1;
  const int32_t last = int32_t(p.inactiveParts) - 1;
  for (int32_t k = last; k >= 0; --k) {
    if (k < 8 && p.inactiveIsMech[k] != 0) {
      LogMech* mech = nullptr;
      logFields.mechsB->getMechInfo(k, &mech);
      mech->pilot = mechTop;
      --mechTop;
    }
  }
  p.openLance = -1;
  int32_t sum = 0;
  for (int32_t slot = 8; slot < 12; ++slot) sum += logFields.deployedMech[slot][0] + logFields.deployedMech[slot][1];
  if (sum == -8) p.openLance = 2;
  if (p.inactivePart[0] != -1) Assert(p.openLance != -1, 0xffffffffu, " No open lance for Raven System Vehicles/Mechs ", nullptr);
  mechTop = int32_t(p.inactiveParts - p.inactiveVehicles) - 1;
  int32_t vehicleTop = int32_t(p.inactiveParts - p.inactiveMechs) - 1;
  for (int32_t k = last; k >= 0; --k) {
    // FIX (A): docs/fixes.md (Logistics::prepareScenario)
    const int32_t slot = k + p.openLance * 4;
    const bool inRange = slot >= 0 && slot < 12;
    if (k >= 8 || p.inactiveIsMech[k] == 0) {
      if (inRange) logFields.deployedMech[slot][1] = vehicleTop;
      --vehicleTop;
    } else {
      if (inRange) logFields.deployedMech[slot][0] = mechTop;
      --mechTop;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006f9e6e (Logistics::prepareScenario, section I)
void Logistics::prepareScenarioWarriors(ScenarioPrep& p) {
  FitIniFile* out = p.out;
  int32_t& r = p.r;
  char* buf = p.buf;
  char name[256];
  uint32_t warrior = p.nextWarrior;
  for (int32_t lance = 0; lance < 3; ++lance) {
    for (int32_t k = 0; k < 4; ++k) {
      const int32_t slot = lance * 4 + k;
      if (logFields.deployedMech[slot][0] < 0) {
        const int32_t vehicleIndex = logFields.deployedMech[slot][1];
        if (vehicleIndex < 0) continue;
        const int32_t offset = lance != p.openLance ? int32_t(p.inactiveVehicles) : 0;
        std::sprintf(name, "Warrior%d", warrior);
        ++warrior;
        r = out->writeBlock(name);
        Assert(r > 0, uint32_t(lance), " Could not write Warrior Number Block ", nullptr);
        FitIniFile crew;
        LogVehicle* vehicle = nullptr;
        logFields.vehiclesB->getVehicleInfo(vehicleIndex + offset, vehicle);
        LogVehicle none{};
        if (vehicle == nullptr) vehicle = &none;
        r = out->writeIdString("Profile", vehicle->crew);
        Assert(r > 0, 0, " Could not write Warrior Profile in Warrior Number Block ", nullptr);
        std::sprintf(buf, "%s%s.fit", warriorPath, vehicle->crew);
        r = crew.open(buf, READ, 0x32);
        Assert(r == 0, uint32_t(r), " Could not open vehicle profile", nullptr);
        r = crew.seekBlock("General");
        Assert(r == 0, uint32_t(r), " Could not find General block in vehicle crew profile", nullptr);
        r = crew.readIdString("Brain", buf, 0xff);
        Assert(r == 0, uint32_t(r), " Could not read brain in vehicle crew profile", nullptr);
        r = out->writeIdString("Brain", buf);
        Assert(r > 0, uint32_t(r), " Could not write Warrior Brain in Warrior Number Block ", nullptr);
        crew.close();
      } else {
        const int32_t offset = lance != p.openLance ? int32_t(p.inactiveMechs) : 0;
        std::sprintf(name, "Warrior%d", warrior);
        ++warrior;
        r = out->writeBlock(name);
        Assert(r > 0, uint32_t(lance), " Could not write Warrior Number Block ", nullptr);
        const int32_t mechIndex = logFields.deployedMech[slot][0] + offset;
        uint32_t id = logFields.warriorsB->getID(logFields.mechsB->getMechPilotIndex(mechIndex) + offset);
        logFields.warriorsB->getWarriorProfile(id, buf);
        r = out->writeIdString("Profile", buf);
        Assert(r > 0, 0, " Could not write Warrior Profile in Warrior Number Block ", nullptr);
        id = logFields.warriorsB->getID(logFields.mechsB->getMechPilotIndex(mechIndex) + offset);
        logFields.warriorsB->getWarriorBrain(id, buf);
        r = out->writeIdString("Brain", buf);
        Assert(r > 0, uint32_t(r), " Could not write Warrior Brain in Warrior Number Block ", nullptr);
        LogWarrior* pilot = nullptr;
        logFields.warriorsB->getWarriorInfo(logFields.mechsB->getMechPilotIndex(mechIndex), pilot);
        LogWarrior none{};
        if (pilot == nullptr) pilot = &none;
        out->writeIdBoolean("NotMineYet", pilot->notMineYet);
      }
    }
  }
  p.writeWarrior = warrior;
}

// MCX.EXE 2.99.7.2601 @ 0x006fa1ca (Logistics::prepareScenario, section J)
void Logistics::prepareScenarioPartsOut(ScenarioPrep& p) {
  FitIniFile* out = p.out;
  int32_t& r = p.r;
  char name[256];
  uint32_t part = p.nextPart;
  uint32_t written = 0;
  for (int32_t lance = 0; lance < 3; ++lance) {
    for (int32_t k = 0; k < 4; ++k) {
      const int32_t slot = lance * 4 + k;
      const int32_t mechIndex = logFields.deployedMech[slot][0];
      const int32_t vehicleIndex = logFields.deployedMech[slot][1];
      if (mechIndex < 0 && vehicleIndex < 0) continue;
      std::sprintf(name, "Part%d", part);
      r = out->writeBlock(name);
      Assert(r > 0, uint32_t(r), " Could not write PartNumber Block ", nullptr);
      r = out->writeIdULong("ControlType", 2);
      Assert(r > 0, uint32_t(r), " Could not write ControlType in PartNumber Block ", nullptr);
      uint8_t commander;
      if (mechIndex < 0) {
        LogVehicle* vehicle = nullptr;
        logFields.vehiclesB->getVehicleInfo(vehicleIndex + (lance != p.openLance ? int32_t(p.inactiveVehicles) : 0), vehicle);
        Assert(vehicle != nullptr, 0, " Could not get vehicle pointer ", nullptr);
        // FIX (A): docs/fixes.md (Logistics::prepareScenario)
        LogVehicle none{};
        if (vehicle == nullptr) vehicle = &none;
        r = out->writeIdULong("ControlDataType", 2);
        Assert(r > 0, uint32_t(r), " Could not write ControlDataType in PartNumber Block ", nullptr);
        vehicle->partNumber = int32_t(part);
        ++part;
        r = out->writeIdULong("ObjectNumber", vehicle->chassis);
        Assert(r > 0, uint32_t(r), " Could not write ObjectNumber in PartNumber Block ", nullptr);
        r = out->writeIdString("ObjectProfile", vehicle->fileName);
        Assert(r > 0, uint32_t(r), " Could not write ObjectProfile in PartNumber Block ", nullptr);
        r = out->writeIdChar("TeamId", char(vehicle->field68));
        Assert(r > 0, uint32_t(r), " Could not write TeamId in PartNumber Block ", nullptr);
        commander = vehicle->field68;
      } else {
        LogMech* mech = nullptr;
        logFields.mechsB->getMechInfo(mechIndex + (lance != p.openLance ? int32_t(p.inactiveMechs) : 0), &mech);
        Assert(mech != nullptr, 0, " Could not get mech pointer ", nullptr);
        // FIX (A): docs/fixes.md (Logistics::prepareScenario)
        LogMech none{};
        if (mech == nullptr) mech = &none;
        r = out->writeIdULong("ControlDataType", 1);
        Assert(r > 0, uint32_t(r), " Could not write ControlDataType in PartNumber Block ", nullptr);
        mech->partNumber = int32_t(part);
        ++part;
        r = out->writeIdULong("ObjectNumber", mech->chassis);
        Assert(r > 0, uint32_t(r), " Could not write ObjectNumber in PartNumber Block ", nullptr);
        r = out->writeIdString("ObjectProfile", mech->fileName);
        Assert(r > 0, uint32_t(r), " Could not write ObjectProfile in PartNumber Block ", nullptr);
        r = out->writeIdChar("TeamId", char(mech->field68));
        Assert(r > 0, uint32_t(r), " Could not write TeamId in PartNumber Block ", nullptr);
        commander = mech->field68;
      }
      r = out->writeIdChar("CommanderId", char(commander));
      Assert(r > 0, uint32_t(r), " Could not write CommanderId in PartNumber Block ", nullptr);
      r = out->writeIdULong("Pilot", written + p.nextWarrior);
      Assert(r > 0, uint32_t(r), " Could not write Pilot in PartNumber Block ", nullptr);
      int32_t active;
      if (lance == p.openLance) {
        const float* pos = mechIndex < 0 ? p.vehPos[uint32_t(vehicleIndex) < 8 ? vehicleIndex : 7]
                                         : p.mechPos[uint32_t(mechIndex) < 8 ? mechIndex : 7];
        r = out->writeIdFloat("PositionX", pos[0]);
        Assert(r > 0, uint32_t(r), " Could not write PositionX in PartNumber Block ", nullptr);
        r = out->writeIdFloat("PositionY", pos[1]);
        Assert(r > 0, uint32_t(r), " Could not write PositionY in PartNumber Block ", nullptr);
        r = out->writeIdFloat("PositionZ", -1.0f);
        Assert(r > 0, uint32_t(r), " Could not write PositionZ in PartNumber Block ", nullptr);
        r = out->writeIdFloat("Rotation", pos[2]);
        Assert(r > 0, uint32_t(r), " Could not write Rotation in PartNumber Block ", nullptr);
        r = out->writeIdULong("Gesture", 2);
        Assert(r > 0, uint32_t(r), " Could not write Gesture in PartNumber Block ", nullptr);
        r = out->writeIdFloat("Velocity", 0.0f);
        Assert(r > 0, uint32_t(r), " Could not write Velocity in PartNumber Block ", nullptr);
        active = 0;
      } else {
        r = out->writeIdFloat("PositionX", logFields.dropOffset[slot][0] + logFields.mpPosition(2 * lance));
        Assert(r > 0, uint32_t(r), " Could not write PositionX in PartNumber Block ", nullptr);
        r = out->writeIdFloat("PositionY", logFields.dropOffset[slot][1] + logFields.mpPosition(2 * lance + 1));
        Assert(r > 0, uint32_t(r), " Could not write PositionY in PartNumber Block ", nullptr);
        r = out->writeIdFloat("PositionZ", -1.0f);
        Assert(r > 0, uint32_t(r), " Could not write PositionZ in PartNumber Block ", nullptr);
        r = out->writeIdFloat("Rotation", logFields.dropOffset[slot][2]);
        Assert(r > 0, uint32_t(r), " Could not write Rotation in PartNumber Block ", nullptr);
        r = out->writeIdULong("Gesture", 2);
        Assert(r > 0, uint32_t(r), " Could not write Gesture in PartNumber Block ", nullptr);
        r = out->writeIdFloat("Velocity", 0.0f);
        Assert(r > 0, uint32_t(r), " Could not write Velocity in PartNumber Block ", nullptr);
        active = 1;
      }
      r = out->writeIdLong("Active", active);
      Assert(r > 0, uint32_t(r), " Could not write Active Flag in PartNumber Block ", nullptr);
      r = out->writeIdLong("Exists", 1);
      Assert(r > 0, uint32_t(r), " Could not write Exists Flag in PartNumber Block ", nullptr);
      r = out->writeIdChar("MyIcon", '\0');
      Assert(r > 0, uint32_t(r), " Could not write MyIcon in PartNumber Block ", nullptr);
      ++written;
    }
  }
  p.writePart = part;
  p.writtenParts = written;
}

// MCX.EXE 2.99.7.2601 @ 0x006fa899 (Logistics::prepareScenario, section K)
void Logistics::prepareScenarioHeads(ScenarioPrep& p) {
  FitIniFile* in = p.in;
  FitIniFile* out = p.out;
  int32_t& r = p.r;
  r = in->seekBlock("Warriors");
  Assert(r == 0, 0, " Could not find Warriors Block ", nullptr);
  r = out->writeBlock("Warriors");
  Assert(r > 0, 0, " Could not write Warriors Block ", nullptr);
  r = in->readIdUChar("CaptureChance", p.u78);
  Assert(r == 0, 0, " Could not read captureChance in Warriors Block ", nullptr);
  r = out->writeIdUChar("CaptureChance", p.u78);
  Assert(r > 0, 0, " Could not write captureChance in Warriors Block ", nullptr);
  r = out->writeIdULong("NumWarriors", p.writeWarrior - 1);
  Assert(r > 0, uint32_t(r), " Could not write NumWarriors in Warriors Block ", nullptr);
  if (in->readIdString("BrainParameterFile", p.buf, 0xff) == 0) {
    r = out->writeIdString("BrainParameterFile", p.buf);
    Assert(r > 0, uint32_t(r), " could not write BrainParameterFile in Warriors Block ", nullptr);
  }
  r = out->writeBlock("Parts");
  Assert(r > 0, uint32_t(r), " Could not write Parts Block ", nullptr);
  r = out->writeIdULong("NumParts", p.writePart - 1);
  Assert(r > 0, uint32_t(r), " Could not write NumParts in Parts Block ", nullptr);
  int32_t lance = 0;
  while (lance < 3) {
    int32_t sum = 0;
    for (int32_t k = 0; k < 4; ++k) sum += logFields.deployedMech[lance * 4 + k][0] + logFields.deployedMech[lance * 4 + k][1];
    if (sum != -8) break;
    ++lance;
  }
  p.firstLance = lance;
  Assert(lance < 3, uint32_t(lance), " No Assigned Mechs for this Mission ", nullptr);
}

// MCX.EXE 2.99.7.2601 @ 0x006faa43 (Logistics::prepareScenario, section L)
void Logistics::prepareScenarioGroups(ScenarioPrep& p) {
  FitIniFile* out = p.out;
  int32_t& r = p.r;
  char name[256];
  if (p.firstLance >= 3) return;
  int32_t group = 0;
  for (int32_t lance = p.firstLance; lance < 3; ++lance) {
    int32_t sum = 0;
    for (int32_t k = 0; k < 4; ++k) sum += logFields.deployedMech[lance * 4 + k][0] + logFields.deployedMech[lance * 4 + k][1];
    if (sum == -8) continue;
    std::sprintf(name, "Commander0Group:%d", group);
    r = out->writeBlock(name);
    Assert(r > 0, uint32_t(lance), " could not write Commander0Groupx Team Block ", nullptr);
    int32_t mates[12] = {};
    int32_t next = 0;
    for (int32_t k = 0; k < 4; ++k) {
      const int32_t mechIndex = logFields.deployedMech[lance * 4 + k][0];
      const int32_t vehicleIndex = logFields.deployedMech[lance * 4 + k][1];
      if (mechIndex < 0 && vehicleIndex < 0) continue;
      int32_t number;
      bool found;
      if (mechIndex < 0) {
        LogVehicle* vehicle = nullptr;
        logFields.vehiclesB->getVehicleInfo((lance != p.openLance ? int32_t(p.inactiveVehicles) : 0) + vehicleIndex, vehicle);
        found = vehicle != nullptr;
        number = found ? vehicle->partNumber : 0;
      } else {
        LogMech* mech = nullptr;
        logFields.mechsB->getMechInfo(mechIndex + (lance != p.openLance ? int32_t(p.inactiveMechs) : 0), &mech);
        found = mech != nullptr;
        number = found ? mech->partNumber : 0;
      }
      if (found) mates[next++] = number;
    }
    r = out->writeIdLongArray("Mates", mates, 12);
    Assert(r > 0, uint32_t(r), " could not write Mates in Inner Sphere Team Block ", nullptr);
    ++group;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006fabee (Logistics::prepareScenario, section M)
void Logistics::prepareScenarioTrains(ScenarioPrep& p) {
  FitIniFile* in = p.in;
  FitIniFile* out = p.out;
  int32_t& r = p.r;
  char name[256];
  if (in->seekBlock("Trains") != 0) return;
  int32_t trains = 0;
  r = in->readIdLong("NumTrains", trains);
  Assert(r == 0, uint32_t(r), " Could not read numTrains ", nullptr);
  out->writeBlock("Trains");
  out->writeIdLong("NumTrains", trains);
  for (int32_t train = 0; train < trains; ++train) {
    std::sprintf(name, "Train%d", train);
    r = in->seekBlock(name);
    Assert(r == 0, uint32_t(r), " could not find trainBlock ", nullptr);
    int32_t cars = 0;
    r = in->readIdLong("NumCars", cars);
    Assert(r == 0, uint32_t(r), " could not find numCars ", nullptr);
    out->writeBlock(name);
    out->writeIdLong("NumCars", cars);
    for (int32_t car = 0; car < cars; ++car) {
      char carName[256];
      std::sprintf(carName, "Car%d", car);
      int32_t value = 0;
      r = in->readIdLong(carName, value);
      Assert(r == 0, uint32_t(r), " could not find carBlock ", nullptr);
      out->writeIdLong(carName, value);
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006fad6c (Logistics::prepareScenario, section N)
int32_t Logistics::prepareScenarioEnd(ScenarioPrep& p) {
  p.in->close();
  p.out->close();
  delete p.in;
  delete p.out;
  p.in = p.out = nullptr;
  char name[256];
  std::sprintf(name, "start%d", logFields.missionNumber + 1);
  MissionLogisticsBridge bridge;
  const int32_t result = bridge.logisticsStartingFitWriter(name, 0);
  Assert(result == 0, 0, " Could not save logistics data ", nullptr);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006f6b60 ?prepareScenario@Logistics@@QAEJPAD0@Z (Logistics::prepareScenario)
int32_t Logistics::prepareScenario(char* name, const char* bridge) {
  ScenarioPrep p;
  if (prepareScenarioBegin(p) == 1) return campaignHooks.prepareMultiplayerScenario ? campaignHooks.prepareMultiplayerScenario(name, bridge) : 0;
  prepareScenarioForces(p);
  prepareScenarioFiles(p, name, bridge);
  prepareScenarioBlocks(p);
  prepareScenarioParts(p);
  prepareScenarioObjectives(p);
  prepareScenarioTeams(p);
  prepareScenarioInactive(p);
  prepareScenarioLance(p);
  prepareScenarioWarriors(p);
  prepareScenarioPartsOut(p);
  prepareScenarioHeads(p);
  prepareScenarioGroups(p);
  prepareScenarioTrains(p);
  return prepareScenarioEnd(p);
}
