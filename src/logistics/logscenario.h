#pragma once
// Logistics::prepareScenario 0x006f6b60 (docs/logistics.md, L27 and L28): the locals the function keeps from one section to the next.
#include <cstdint>

#include "Lib/Cident.h"
#include "Lib/Inifile.h"

struct ScenarioPrep {
  FitIniFile master;             // ebp-0x408
  FullPathFileName masterName;   // ebp-0x70
  FullPathFileName inName;       // ebp-0x78
  FullPathFileName outName;      // ebp-0x68
  FitIniFile* in = nullptr;      // ebx
  FitIniFile* out = nullptr;     // esi
  const char* scenarioName = nullptr;  // arg 1
  const char* bridgeName = nullptr;    // arg 2
  int32_t operation = 0;         // ebp-0xc4
  int32_t missionNumber = 0;     // ebp-0xbc
  uint32_t savedForces = 0;      // ebp-0x28
  uint32_t numWarriors = 0;      // ebp-0x40
  uint32_t nextWarrior = 1;      // ebp-0x40
  uint32_t numParts = 0;         // ebp-0x44
  uint32_t nextPart = 1;         // ebp-0x44
  uint32_t v8 = 0;               // ebp-0x4
  int32_t v14 = 0;               // ebp-0x10
  float f1c = 0;                 // ebp-0x18
  char buf[256] = {};            // ebp-0x1f4
  uint8_t u78 = 0;               // ebp-0x74
  char c4c = 0;                  // ebp-0x48
  int32_t r = 0;
  uint32_t inactiveParts = 0;    // ebp-0x2c
  uint32_t inactiveMechs = 0;    // ebp-0x28
  uint32_t inactiveVehicles = 0; // ebp-0x34
  int32_t inactivePart[8] = {};  // ebp-0xe0
  int32_t inactiveIsMech[8] = {};  // ebp-0x5c
  float mechPos[8][3] = {};      // ebp-0x2fc
  float vehPos[8][3] = {};       // ebp-0x32c
  int32_t openLance = -1;        // ebp+0xc
  uint32_t writeWarrior = 1;     // ebp-0x14
  uint32_t writePart = 1;        // ebp-0x20
  uint32_t writtenParts = 0;     // ebp-0xc
  int32_t firstLance = 0;        // ebp+8
  int32_t partOf[256] = {};      // ebp-0xa04
};
