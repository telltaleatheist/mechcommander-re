#pragma once
// object\gameobj (the original's L:\mcx\Object\Gameobj.cpp, lines 123-1601): a shot's details and the weapon fire
// and hit chunks, each a shot packed into one 32-bit word for a network game. docs/objects.md, "Weapon chunks".
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"

class GameObject;
class BigGameObject;

// What the chunks read of the world that later stories port (MultiPlayer, Mover, Turret, the component list, the
// object list). Unset, each answers 0 or none.
struct WeaponChunkHooks {
  int32_t (*isMultiplayer)() = nullptr;               // MPlayer (0x007a9e2c) is set
  int32_t (*isServer)() = nullptr;                    // MPlayer's +0x2e8: damage sent in quarter points
  int32_t (*numMovers)() = nullptr;                   // MPlayer's +0x2c: the movers on its roster
  GameObject* (*rosterMover)(int32_t index) = nullptr;  // MPlayer's +0x64 table, by roster index
  // applyDifficultyWeapon (0x0072fd00, mission\Scenario): a shot's damage for the difficulty, the player's or not.
  float (*applyDifficultyWeapon)(float damage, int32_t isPlayer) = nullptr;
  int32_t (*moverRosterIndex)(BigGameObject* mover) = nullptr;  // a Mover's +0x1dc
  uint8_t (*moverFirstWeapon)(BigGameObject* mover) = nullptr;  // a Mover's byte +0x118
  // Mover::isWeaponMissile (0x0068c1a0, slot 0x2d4) and Turret::isWeaponMissile (0x0069e6b0).
  int32_t (*moverIsWeaponMissile)(BigGameObject* mover, int32_t weapon) = nullptr;
  int32_t (*turretIsWeaponMissile)(BigGameObject* turret) = nullptr;
  const char* (*moverName)(GameObject* mover) = nullptr;     // a Mover's +0xc4
  int32_t (*componentForm)(int32_t masterId) = nullptr;      // MasterComponentList[id]'s +0x08 (10: a missile)
  GameObject* (*findObjectFromPart)(int32_t part) = nullptr;  // ObjectQueue::findObjectFromPart on objectList
  // The debug dump's file (wfchunk.dbg, whchunk.dbg) written with this text, in the write folder.
  void (*writeDebugFile)(const char* name, const char* text) = nullptr;
};
extern WeaponChunkHooks weaponChunkHooks;

// A shot as it lands (0x14 bytes).
struct _WeaponShotInfo {
  GameObject* attacker = nullptr;  // +0x00
  int32_t masterId = 0;            // +0x04 the weapon's component (or, once built into a hit chunk, its cause)
  float damage = 0;                // +0x08
  int32_t hitLocation = 0;         // +0x0c
  float entryAngle = 0;            // +0x10 degrees

  void init(GameObject* attacker, int32_t masterId, float damage, int32_t hitLocation, float entryAngle);
  void setDamage(float newDamage);
  void setEntryAngle(float angle);
};

// A shot fired (0x28 bytes): at a mover (type 0, by roster index), a terrain object (1, by its block, vertex and
// item), a train car or camera drone (2) or a point (3, its cell).
class WeaponFireChunk {
 public:
  int8_t targetType = 0;                 // +0x00
  int32_t targetId = 0;                  // +0x04
  int32_t targetBlockOrTrainNumber = 0;  // +0x08
  int32_t targetVertexOrCarNumber = 0;   // +0x0c
  int8_t targetItemNumber = 0;           // +0x10
  uint16_t targetCellRC[2] = {};         // +0x12 row, +0x14 column
  uint8_t weaponIndex = 0;               // +0x16
  int32_t hit = 0;                       // +0x18
  int8_t entryAngle = 0;                 // +0x1c 0 front, 1 back, 2 left, 3 right
  int8_t numMissiles = 0;                // +0x1d
  int8_t numMissilesHit = 0;             // +0x1e
  int8_t numAntiMissiles = 0;            // +0x1f
  int8_t hitLocation = 0;                // +0x20
  uint32_t data = 0;                     // +0x24 the packed word

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p) noexcept;
  void init();
  void buildMoverTarget(BigGameObject* target, int32_t weaponIndex, int32_t hit, float entryAngle,
                        int32_t numMissiles, int32_t numMissilesHit, int32_t numAntiMissiles, int32_t hitLocation);
  void buildTerrainTarget(BigGameObject* target, int32_t weaponIndex, int32_t hit, int32_t numMissiles);
  void buildTrainTarget(BigGameObject* target, int32_t weaponIndex, int32_t hit, float entryAngle,
                        int32_t numMissiles);
  void buildCameraDroneTarget(BigGameObject* target, int32_t weaponIndex, int32_t hit, float entryAngle,
                              int32_t numMissiles);
  void buildLocationTarget(vector_3d location, int32_t weaponIndex, int32_t hit, int32_t numMissiles);
  void pack(BigGameObject* attacker);
  void unpack(BigGameObject* attacker);
  int32_t equalTo(WeaponFireChunk* chunk);
};

// A hit (0x24 bytes): its target as a fire chunk's, the damage in quarter points.
class WeaponHitChunk {
 public:
  int8_t targetType = 0;                 // +0x00
  int32_t targetId = 0;                  // +0x04
  int32_t targetBlockOrTrainNumber = 0;  // +0x08
  int32_t targetVertexOrCarNumber = 0;   // +0x0c
  int8_t targetItemNumber = 0;           // +0x10
  int8_t cause = 0;                      // +0x11 0, or -4 for a missile, or a negative cause of the game's
  float damage = 0;                      // +0x14
  int8_t hitLocation = 0;                // +0x18
  int8_t entryAngle = 0;                 // +0x19
  int32_t refit = 0;                     // +0x1c
  uint32_t data = 0;                     // +0x20 the packed word

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p) noexcept;
  void buildMoverTarget(BigGameObject* target, int32_t cause, float damage, int32_t hitLocation, float entryAngle,
                        int32_t refit);
  void buildTerrainTarget(BigGameObject* target, float damage);
  void buildTrainTarget(BigGameObject* target, float damage, float entryAngle);
  void buildCameraDroneTarget(BigGameObject* target, float damage, float entryAngle);
  void build(GameObject* target, _WeaponShotInfo* shotInfo, int32_t refit);
  void pack();
  void unpack();
  int32_t equalTo(WeaponHitChunk* chunk);
};

void DebugWeaponFireChunk(WeaponFireChunk* chunk1, WeaponFireChunk* chunk2, GameObject* attacker);
void OpenWeaponFireLog();
void LogWeaponFireChunk(WeaponFireChunk* chunk, GameObject* attacker, GameObject* target);
void DebugWeaponHitChunk(WeaponHitChunk* chunk1, WeaponHitChunk* chunk2);
