// The original's L:\mcx\Object\light.cpp: a light (an explosion's glow) and its type. docs/effects.md.
#include "Object/light.h"

#include "Appear/apprtype.h"
#include "Lib/Inifile.h"
#include "gui/events.h"
#include "sprite/actor.h"

// MCX.EXE 2.99.7.2601 @ 0x00674600 ?createInstance@LightType@@UAEPAVBaseObject@@XZ (LightType::createInstance)
// A new light (its constructor inline: the bases' init(), then its appearance none and justCreated), init(type) run;
// its id given. When init fails: none, its block left in objectCache (as the original).
GameObject* LightType::createInstance() {
  auto* light = new (0x90) Light;
  if (light == nullptr) return nullptr;
  light->BaseObject::init();
  light->GameObject::init();
  light->BigGameObject::init();
  light->appearance = nullptr;
  light->justCreated = 1;
  if (light->init(this) != 0) return nullptr;
  light->field08 = int32_t(NextIdNumber++);
  return light;
}

// MCX.EXE 2.99.7.2601 @ 0x00674730 ?init@LightType@@UAEJPAVFile@@K@Z (LightType::init)
int32_t LightType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("LightData")) != 0) return result;
  if ((result = fit.readIdBoolean("OneShotFlag", oneShotFlag)) != 0) return result;
  if ((result = fit.readIdFloat("AltitudeOffset", altitudeOffset)) != 0) return result;
  return ObjectType::init(&fit);
}

// ---- Light

// MCX.EXE 2.99.7.2601 @ 0x00674680 ?init@Light@@UAEXXZ (Light::init)
void Light::init() {
  appearance = nullptr;
  justCreated = 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006749c0 ?init@Light@@UAEJPAVObjectType@@@Z (Light::init)
// Its appearance (a VFXAppearance of an effect's appearance type).
int32_t Light::init(ObjectType* type) {
  int32_t result = GameObject::init(type);
  if (result != 0) return result;
  justCreated = 1;
  field24 = 0;
  AppearanceType* appType =
      appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
  if (appType == nullptr) return int32_t(0xdcdc0003);
  if ((appType->appearanceNum & 0xff000000u) != 0x2000000u) return int32_t(0xdcdc0005);
  appearance = new VFXAppearance;
  if (appearance == nullptr) return int32_t(0xdcdc0004);
  result = appearance->init(appType, this);
  if (result != 0) return result;
  objectClass = 0x20;
  done = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006749a0 ?destroy@Light@@UAEXXZ (Light::destroy)
void Light::destroy() {
  delete appearance;
  appearance = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00674830 ?onScreen@Light@@UAEHXZ (Light::onScreen)
int32_t Light::onScreen() {
  Camera* camera = projectOnScreen(this);
  if (camera == nullptr || appearance == nullptr || appearance->recalcBounds(camera) == 0) return 0;
  windowsVisible = events.turn;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006748e0 ?update@Light@@UAEJXZ (Light::update)
// Until it is done: raised by its type's AltitudeOffset (each update: an explosion's light is put back on the
// explosion first) and animated; a one-shot light is done when its animation ends. Always 1.
int32_t Light::update() {
  if (done != 0) return 1;
  position.z = float(double(static_cast<LightType*>(objectType)->altitudeOffset) + position.z);
  const int32_t visible = onScreen();
  if (justCreated != 0) {
    justCreated = 0;
    field24 = 0;
  }
  appearance->field08 = visible;
  if (appearance->update() == 0 && static_cast<LightType*>(objectType)->oneShotFlag != 0) done = 1;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00674950 ?render@Light@@UAEXXZ (Light::render)
// Drawn (depth -500) from its second update on, when onScreen saw it this turn, until it is done.
void Light::render() {
  if (events.gamePaused != 0) onScreen();
  if (justCreated == 0 && windowsVisible == events.turn && done == 0) appearance->render(-500);
}
