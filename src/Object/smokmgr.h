#pragma once
// object\smokmgr: the smoke manager, the heaps the smoke objects and their puffs live in (the original's
// L:\mcx\Object\smokmgr.cpp). docs/effects.md.
#include <cstdint>

class FitIniFile;
class UserHeap;
struct SmokeSphere;

// ---- SmokeManager: 0x24 bytes.
class SmokeManager {
 public:
  int32_t numSmokeTypes = 0;     // +0x00 the mission's NumSmokeTypes
  int32_t maxSmokesPerType = 0;  // +0x04
  int32_t field08 = 0;           // +0x08 (never set)
  int32_t field0c = 0;           // +0x0c
  int32_t field10 = 0;           // +0x10
  int32_t field14 = 0;           // +0x14
  UserHeap* objectHeap = nullptr;  // +0x18 the Smoke objects
  UserHeap* sphereHeap = nullptr;  // +0x1c the puffs, and the smoke types' shapes
  int32_t spheresLeft = 0;       // +0x20 the puffs not yet handed out

  int32_t init(FitIniFile* file);
  void destroy();
  SmokeSphere* getSpheres(int32_t& count);
  void freeSpheres(SmokeSphere* spheres, int32_t count);
};

extern SmokeManager* smokeManager;   // 0x007e3fcc
// The scenario's (Scenario.obj): the puffs all smoke may have at once, and the room the smoke shapes take.
extern int32_t totalSmokeSpheres;    // 0x00809428
extern int32_t totalSmokeShapeSize;  // 0x0080942c
