#pragma once
// object\comndr: a commander, the player or the enemy giving orders (the original's L:\mcx\Object\comndr.cpp): its
// team, its 32 groups and its strikes. docs/teams.md.
#include <cstddef>
#include <cstdint>

#include "Object/group.h"

class Team;

// The tactical map's refresh (Terrain::terrainTacticalMap's vtable +0x40), a later story's: a hook until then.
struct CommanderHooks {
  void (*refreshTacticalMap)() = nullptr;
};
extern CommanderHooks commanderHooks;

constexpr int32_t MAX_GROUPS = 32;
constexpr int32_t MAX_COMMANDERS = 6;

// A commander (0x9c bytes in systemHeap; the port's object beside its block). Its virtual functions are the
// original's, in its vtable's order.
class Commander {
 public:
  int32_t id = -1;                       // +0x04
  Team* team = nullptr;                  // +0x08
  MoverGroup* groups[MAX_GROUPS] = {};   // +0x0c
  int32_t numSmallStrikes = 0;           // +0x8c the artillery's strikes left of each kind
  int32_t numLargeStrikes = 0;           // +0x90
  int32_t numSensorStrikes = 0;          // +0x94
  int32_t numCameraDrones = 0;           // +0x98

  // MCX.EXE 2.99.7.2601 @ 0x00658300 ??2Commander@@SAPAXI@Z (Commander::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x00658320 ??3Commander@@SAXPAX@Z (Commander::operator delete)
  static void operator delete(void* p) noexcept;

  virtual ~Commander() = default;
  virtual void init();     // +0x00
  virtual void destroy();  // +0x04
  // MCX.EXE 2.99.7.2601 @ 0x00736860 ?getId@Commander@@UAEJXZ (Commander::getId)
  virtual int32_t getId() { return id; }
  // MCX.EXE 2.99.7.2601 @ 0x00736870 ?setId@Commander@@UAEXJ@Z (Commander::setId)
  virtual void setId(int32_t newId) { id = newId; }
  // MCX.EXE 2.99.7.2601 @ 0x00736880 ?getTeam@Commander@@UAEPAVTeam@@XZ (Commander::getTeam)
  virtual Team* getTeam() { return team; }
  // MCX.EXE 2.99.7.2601 @ 0x00736890 ?setTeam@Commander@@UAEXPAVTeam@@@Z (Commander::setTeam)
  virtual void setTeam(Team* newTeam) { team = newTeam; }
  // MCX.EXE 2.99.7.2601 @ 0x007368a0 ?getGroup@Commander@@UAEPAVMoverGroup@@J@Z (Commander::getGroup)
  virtual MoverGroup* getGroup(int32_t groupId) {
    return groupId >= 0 && groupId < MAX_GROUPS ? groups[groupId] : nullptr;  // FIX (A): past the 32
  }

  int32_t setGroup(int32_t groupId, int32_t numMovers, GameObject** movers, int32_t pointIndex);
  void setLocalMoverId(int32_t localId);
  void addToGUI(int32_t arg);
  void setNumSmallStrikes(int32_t n);
  void setNumLargeStrikes(int32_t n);
  void setNumSensorStrikes(int32_t n);
  void setNumCameraDrones(int32_t n);
};

extern int32_t NumCommanders;                       // 0x007dd08c
extern Commander* CommanderTable[MAX_COMMANDERS];   // 0x007dd090
extern Commander* HomeCommander;                    // 0x007dd0a8

// CommanderTable[id]. FIX (A): an id outside the table names none (the original reads past it).
inline Commander* commanderAt(int32_t id) { return id >= 0 && id < MAX_COMMANDERS ? CommanderTable[id] : nullptr; }
// A commander's strikes left of a kind (0 to 3: small, large, sensor, camera drones; its +0x8c on), as CallArtillery
// and the ABL read them.
inline int32_t* strikesLeft(Commander* c, int32_t kind) {
  switch (kind & 3) {
    case 0: return &c->numSmallStrikes;
    case 1: return &c->numLargeStrikes;
    case 2: return &c->numSensorStrikes;
    default: return &c->numCameraDrones;
  }
}
