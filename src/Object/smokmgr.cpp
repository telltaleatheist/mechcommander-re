// The original's L:\mcx\Object\smokmgr.cpp: the smoke manager. docs/effects.md.
#include "Object/smokmgr.h"

#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Object/objtype.h"
#include "Object/smoke.h"
#include "Vfx/canvas.h"

SmokeManager* smokeManager = nullptr;  // 0x007e3fcc
int32_t totalSmokeSpheres = 0;         // 0x00809428
int32_t totalSmokeShapeSize = 0;       // 0x0080942c

// MCX.EXE 2.99.7.2601 @ 0x00694a80 ?init@SmokeManager@@QAEJPAVFitIniFile@@@Z (SmokeManager::init)
// The "Smoke Manager" block's counts (SmokeSphereHeapSize read and never used), the puffs' heap (0x40 bytes a puff
// and the shapes' room), the objects' heap (0x24 bytes a type, 0x50, and 0xbc an object), then the smoke types
// loaded and kept. The first error is the answer; the heaps made so far stay.
int32_t SmokeManager::init(FitIniFile* file) {
  int32_t result = file->seekBlock("Smoke Manager");
  if (result != 0) return result;
  if ((result = file->readIdLong("NumSmokeTypes", numSmokeTypes)) != 0) return result;
  if ((result = file->readIdLong("MaxSmokesPerType", maxSmokesPerType)) != 0) return result;
  uint32_t sphereHeapSize = 0;
  if ((result = file->readIdULong("SmokeSphereHeapSize", sphereHeapSize)) != 0) return result;
  sphereHeap = new UserHeap;
  if (sphereHeap == nullptr) return int32_t(0xdcdc0017);
  result = sphereHeap->init(uint32_t(totalSmokeSpheres) * 0x40u + uint32_t(totalSmokeShapeSize), nullptr);
  if (result != 0) return result;
  sphereHeap->mallocFatals = 0;
  const uint32_t types = uint32_t(numSmokeTypes);
  const uint32_t perType = uint32_t(maxSmokesPerType);
  objectHeap = new UserHeap;
  if (objectHeap == nullptr) return int32_t(0xdcdc0017);
  result = objectHeap->init(types * 0x24u + 0x50u + (types + 1u) * perType * 0xbcu, nullptr);
  if (result != 0) return result;
  objectHeap->mallocFatals = 0;
  // FIX (A): no type manager (the original's load ran on the null one).
  if (objectTypeManager != nullptr) {
    for (const int32_t type : {0xb, 0x1c2, 0x1c5, 0x28c, 0x293, 0x2bd, 0x296}) objectTypeManager->load(type, 1);
  }
  spheresLeft = totalSmokeSpheres;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00694c30 ?destroy@SmokeManager@@QAEXXZ (SmokeManager::destroy)
void SmokeManager::destroy() {
  delete objectHeap;
  objectHeap = nullptr;
  // The smoke shapes' registrations go with their heap (Vfx/canvas.h).
  if (sphereHeap != nullptr && sphereHeap->heap != nullptr) {
    sprites::forgetTablesIn(sphereHeap->heap, sphereHeap->totalSize);
  }
  delete sphereHeap;
  sphereHeap = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00694c80 ?getSpheres@SmokeManager@@QAEPAUSmokeSphere@@AAJ@Z (SmokeManager::getSpheres)
// count puffs from the puffs' heap while fewer than are left (the count taken off even when the heap is full);
// otherwise none, and count 0.
SmokeSphere* SmokeManager::getSpheres(int32_t& count) {
  if (count < spheresLeft) {
    // FIX (A): no puffs' heap (init failed before it): none, as a full heap answers.
    auto* spheres = sphereHeap != nullptr ? static_cast<SmokeSphere*>(sphereHeap->malloc(uint32_t(count) * 0x38u))
                                          : nullptr;
    spheresLeft -= count;
    return spheres;
  }
  count = 0;
  return nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00694cd0 ?freeSpheres@SmokeManager@@QAEXPAUSmokeSphere@@J@Z (SmokeManager::freeSpheres)
void SmokeManager::freeSpheres(SmokeSphere* spheres, int32_t count) {
  if (spheres == nullptr) return;
  spheresLeft += count;
  sphereHeap->free(spheres);
}
