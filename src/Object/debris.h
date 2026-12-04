#pragma once
// object\debris: a falling piece (a mech's arm) and its type (the original's L:\mcx\Object\debris.cpp).
// docs/effects.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class ArmAppearance;

// ---- Debris: 0xd0 bytes, vtable 0x0077d1f8. Class 0x13.
class Debris : public BigGameObject {
 public:
  int32_t justCreated = 1;              // +0x84 its first update still to run (its speed set)
  ArmAppearance* appearance = nullptr;  // +0x88
  int32_t lastVisible = 1;              // +0x8c onScreen's last answer (not read)
  int32_t field90 = 0;                  // +0x90 not read
  float decelRate = 0;                  // +0x94 its type's ArmFallDecelRate, from the first update
  int32_t animDone = 0;                 // +0x98 its appearance's animation over: it slows
  int32_t stopped = 0;                  // +0x9c it has slowed to a stop
  vector_3d velocity{};                 // +0xa0 meters a second
  frame_of_ref frame{UnitX, UnitY, UnitZ};  // +0xac

  Debris() { objectClass = 0x13; }
  // MCX.EXE 2.99.7.2601 @ 0x00659d20 ??_EDebris@@UAEPAXI@Z (Debris's vector deleting destructor)
  ~Debris() override { Debris::destroy(); }

  int32_t init(ObjectType* type) override;
  // MCX.EXE 2.99.7.2601 @ 0x00659bc0 ?init@Debris@@UAEXXZ (Debris::init)
  void init() override {}
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00659d10 ?kill@Debris@@UAEJXZ (Debris::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  // MCX.EXE 2.99.7.2601 @ 0x00659d00 ?getAppearance@Debris@@UAEPAVAppearance@@XZ (Debris::getAppearance)
  void* getAppearance() override { return appearance; }
  int32_t onScreen() override;
  // MCX.EXE 2.99.7.2601 @ 0x00659bd0 ?getVelocity@Debris@@UAE?AVvector_3d@@XZ (Debris::getVelocity)
  vector_3d getVelocity() override { return velocity; }
  // MCX.EXE 2.99.7.2601 @ 0x00659c10 ?setVelocity@Debris@@UAEXAAVvector_3d@@@Z (Debris::setVelocity)
  void setVelocity(const vector_3d& v) override { velocity = v; }
  // MCX.EXE 2.99.7.2601 @ 0x00659c40 ?getFrame@Debris@@UAE?AVframe_of_ref@@XZ (Debris::getFrame)
  frame_of_ref getFrame() override { return frame; }
  // MCX.EXE 2.99.7.2601 @ 0x00659ca0 ?setFrame@Debris@@UAEXAAVframe_of_ref@@@Z (Debris::setFrame)
  void setFrame(const frame_of_ref& f) override { frame = f; }

  void randomAngle(float& angle);
  void setPaintScheme(int32_t index);
};

class DebrisType : public ObjectType {
 public:
  float armFallYaw = 0;        // +0x30
  float armFallYawRange = 0;   // +0x34
  float armFallVelMag = 0;     // +0x38
  float armFallVelRange = 0;   // +0x3c
  float armFallDecelRate = 0;  // +0x40

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690740 ??_EDebrisType@@UAEPAXI@Z (DebrisType::`vector deleting destructor')
  ~DebrisType() override { DebrisType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00659d70 ?destroy@DebrisType@@UAEXXZ (DebrisType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00659ed0 ?handleCollision@DebrisType@@UAEHPAVGameObject@@0@Z (DebrisType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00659ee0 ?handleDestruction@DebrisType@@UAEHPAVGameObject@@0@Z (DebrisType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
