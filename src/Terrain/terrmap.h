#pragma once
#include <cstdint>

class GameObject;
class aPort;

constexpr int32_t MAX_SALVAGE = 100;

struct TacticalMapHooks {
  // TacticalMap::AddSalvageString 0x00745830
  void (*addSalvageString)(class TacticalMap* map, GameObject* object) = nullptr;
  void (*refreshSalvage)(class TacticalMap* map) = nullptr;  // stands for TacticalMap::RefreshSalvage 0x00745cd0
  void (*refreshWindow)(class TacticalMap* map) = nullptr;  // stands for TacticalMap::AddSalvageString 0x00745830
};
extern TacticalMapHooks tacticalMapHooks;

extern int32_t realSalvageCount;  // 0x0080a3f0

class aScrollTextObject;

class TacticalMap {
 public:
  aPort* mapPort = nullptr;                 // +0x560
  int32_t numSalvage = 0;                   // +0x5a8
  GameObject* salvage[MAX_SALVAGE] = {};    // +0x5ac
  aScrollTextObject* text = nullptr;        // +0x73c the briefing's text window (0x72ee9d)

  // MCX.EXE 2.99.7.2601 @ 0x00745b00 ?AddSalvage@TacticalMap@@QAEHPAVGameObject@@@Z (TacticalMap::AddSalvage)
  int32_t AddSalvage(GameObject* object);
  // MCX.EXE 2.99.7.2601 @ 0x00745be0 ?RemoveSalvage@TacticalMap@@QAEHPAVGameObject@@H@Z (TacticalMap::RemoveSalvage)
  int32_t RemoveSalvage(GameObject* object, int32_t refresh);
  // MCX.EXE 2.99.7.2601 @ 0x007405f0 ?setRevealedBitmap@TacticalMap@@QAEXPAD@Z (TacticalMap::setRevealedBitmap)
  void setRevealedBitmap(const char* name);
};
