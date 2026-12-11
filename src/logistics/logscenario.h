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
  int32_t partOf[256] = {};      // ebp-0xa04
};
