#pragma once
// object\light: a light and its type (the original's L:\mcx\Object\light.cpp). docs/effects.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class VFXAppearance;

// ---- Light: 0x90 bytes, vtable 0x0077eacc. Class 0x20.
class Light : public BigGameObject {
 public:
  VFXAppearance* appearance = nullptr;  // +0x84
  int32_t justCreated = 1;              // +0x88 its first update still to run
  int32_t done = 0;                     // +0x8c a one-shot light's animation over: no more updates or drawing

  Light() { objectClass = 0x20; }
  // MCX.EXE 2.99.7.2601 @ 0x006746d0 ??_ELight@@UAEPAXI@Z (Light's vector deleting destructor)
  ~Light() override { Light::destroy(); }

  int32_t init(ObjectType* type) override;
  void init() override;
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006746a0 ?kill@Light@@UAEJXZ (Light::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  int32_t onScreen() override;
  // MCX.EXE 2.99.7.2601 @ 0x006746b0 ?getExtentRadius@Light@@UAEMXZ (Light::getExtentRadius)
  float getExtentRadius() override { return 0.0f; }
  // MCX.EXE 2.99.7.2601 @ 0x006746c0 ?getAppearancePtr@Light@@UAEPAVAppearance@@XZ (Light::getAppearancePtr)
  virtual VFXAppearance* getAppearancePtr() { return appearance; }  // +0x1d0
};

class LightType : public ObjectType {
 public:
  int32_t oneShotFlag = 0;    // +0x30 the light ends with its animation (unset by the constructor)
  float altitudeOffset = 0;   // +0x34 added to its height each update (unset by the constructor)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690b90 ??_ELightType@@UAEPAXI@Z (LightType::`vector deleting destructor')
  ~LightType() override { LightType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00674720 ?destroy@LightType@@UAEXXZ (LightType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00674810 ?handleCollision@LightType@@UAEHPAVGameObject@@0@Z (LightType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00674820 ?handleDestruction@LightType@@UAEHPAVGameObject@@0@Z (LightType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
