#pragma once
// Logistics::init 0x006edcc0 (docs/logistics.md, L26): the locals the function keeps from one section to the next.
#include <cstdint>

#include "Lib/Cident.h"
#include "Lib/Inifile.h"

class LogInvScreen;

struct InitPrep {
  FitIniFile fit;                  // 0x006edcc0 ebp-0x184
  FullPathFileName fitName;        // 0x006edcc0 ebp-0x18
  FitIniFile loadFit;              // ebp-0x2a4
  FitIniFile saveFit;              // ebp-0x304
  FullPathFileName loadName;       // 0x006edcc0 ebp-0x24
  FullPathFileName saveName;       // 0x006edcc0 ebp-0x20
  char buf[256] = {};              // ebp-0x124
  LogInvScreen* purchase = nullptr;  // 0x006ee58a eax from 0x006ee57e
};
