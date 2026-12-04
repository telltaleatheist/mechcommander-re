#pragma once
// object\explode: an explosion and its type (the original's L:\mcx\Object\explode.cpp). docs/effects.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class VFXAppearance;

// MCX.EXE 2.99.7.2601 @ 0x00660430 ?CreateExplosion@@YAXJAAVvector_3d@@MM@Z (CreateExplosion)
// An explosion of type explosionType (none for -1) made at position, on the tail of objectList's first list; its
// radius and damage set only when the radius isn't 0.
void CreateExplosion(int32_t explosionType, vector_3d& position, float damage, float radius);

// ---- Explosion: 0x9c bytes, vtable 0x0077dbec. Class 5.
class Explosion : public BigGameObject {
 public:
  VFXAppearance* appearance = nullptr;  // +0x84
  int32_t justCreated = 1;              // +0x88 its first update still to run (its sound)
  float timer = 0;                      // +0x8c seconds since it was made
  float damageChunk = 0;                // +0x90 its type's DamageChunkSize (not read)
  int32_t blastDone = 0;                // +0x94 1 from half a second on
  GameObject* light = nullptr;          // +0x98 its type's light, or none

  Explosion() { objectClass = 5; }
  // MCX.EXE 2.99.7.2601 @ 0x0065f890 ??_EExplosion@@UAEPAXI@Z (Explosion's vector deleting destructor)
  ~Explosion() override { Explosion::destroy(); }

  int32_t init(ObjectType* type) override;
  void init() override;
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0065f850 ?kill@Explosion@@UAEJXZ (Explosion::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  void handleStaticCollision() override;
  int32_t onScreen() override;
  // MCX.EXE 2.99.7.2601 @ 0x0065f860 ?getExtentRadius@Explosion@@UAEMXZ (Explosion::getExtentRadius)
  float getExtentRadius() override { return explRad; }
  // MCX.EXE 2.99.7.2601 @ 0x0065f870 ?setExtentRadius@Explosion@@UAEXM@Z (Explosion::setExtentRadius)
  void setExtentRadius(float radius) override { explRad = radius; }
  // MCX.EXE 2.99.7.2601 @ 0x0065f880 ?getAppearancePtr@Explosion@@UAEPAVAppearance@@XZ (Explosion::getAppearancePtr)
  virtual VFXAppearance* getAppearancePtr() { return appearance; }  // +0x1d0
};

class ExplosionType : public ObjectType {
 public:
  uint32_t dmgLevel = 0;         // +0x30 the explosion's damage, when it has a radius
  uint32_t soundEffectId = -1;   // +0x34
  uint32_t lightObjectId = 0;    // +0x38 -1 when not given (unset by the constructor)
  int32_t explosionRadius = 0;   // +0x3c read as a whole number
  float damageChunkSize = 0;     // +0x40 5 when not given

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690480 ??_EExplosionType@@UAEPAXI@Z (ExplosionType::`vector deleting destructor')
  ~ExplosionType() override { ExplosionType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x0065f8e0 ?destroy@ExplosionType@@UAEXXZ (ExplosionType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x0065fd50 ?handleDestruction@ExplosionType@@UAEHPAVGameObject@@0@Z (ExplosionType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
