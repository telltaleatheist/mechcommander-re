// The original's L:\mcx\Object\debris.cpp: a falling piece (a mech's arm blown off) and its type. docs/effects.md.
#include "Object/debris.h"

#include <cmath>

#include "Appear/apprtype.h"
#include "Lib/Inifile.h"
#include "ai/move.h"
#include "crt/ftol.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "sprite/armactor.h"

// MCX.EXE 2.99.7.2601 @ 0x00659ae0 ?createInstance@DebrisType@@UAEPAVBaseObject@@XZ (DebrisType::createInstance)
// A new piece (its constructor inline: GameObject's, BigGameObject's init(), its frame and fields), init(type) run;
// its id given. When init fails: none, its block left in objectCache (as the original).
GameObject* DebrisType::createInstance() {
  auto* debris = new (0xd0) Debris;
  if (debris == nullptr) return nullptr;
  debris->GameObject::init();
  debris->BigGameObject::init();
  debris->frame = {UnitX, UnitY, UnitZ};
  debris->justCreated = 1;
  debris->lastVisible = 1;
  debris->velocity.x = 0;
  debris->appearance = nullptr;
  debris->stopped = 0;
  debris->field90 = 0;
  debris->velocity.z = 0;
  debris->velocity.y = 0;
  debris->animDone = 0;
  debris->decelRate = 0;
  if (debris->init(this) != 0) return nullptr;
  debris->field08 = int32_t(NextIdNumber++);
  return debris;
}

// MCX.EXE 2.99.7.2601 @ 0x00659d80 ?init@DebrisType@@UAEJPAVFile@@K@Z (DebrisType::init)
int32_t DebrisType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("ArmFall")) != 0) return result;
  if ((result = fit.readIdFloat("ArmFallYaw", armFallYaw)) != 0) return result;
  if ((result = fit.readIdFloat("ArmFallYawRange", armFallYawRange)) != 0) return result;
  if ((result = fit.readIdFloat("ArmFallVelMag", armFallVelMag)) != 0) return result;
  if ((result = fit.readIdFloat("ArmFallVelRange", armFallVelRange)) != 0) return result;
  if ((result = fit.readIdFloat("ArmFallDecelRate", armFallDecelRate)) != 0) return result;
  return ObjectType::init(&fit);
}

// ---- Debris

// MCX.EXE 2.99.7.2601 @ 0x0065a280 ?init@Debris@@UAEJPAVObjectType@@@Z (Debris::init)
// Its appearance (an ArmAppearance of an arm's appearance type; made before the type's class is checked, and kept).
int32_t Debris::init(ObjectType* type) {
  int32_t result = GameObject::init(type);
  if (result != 0) return result;
  justCreated = 1;
  field24 = 0;
  AppearanceType* appType =
      appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
  if (appType == nullptr) return int32_t(0xdebb0002);
  appearance = new ArmAppearance;
  if (appearance == nullptr) return int32_t(0xdebb0003);
  if ((appType->appearanceNum & 0xff000000u) != 0x6000000u) return int32_t(0xdebb0004);
  result = appearance->init(appType, this);
  if (result != 0) return result;
  objectClass = 0x13;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0065a260 ?destroy@Debris@@UAEXXZ (Debris::destroy)
void Debris::destroy() {
  delete appearance;
  appearance = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00659ef0 ?onScreen@Debris@@UAEHXZ (Debris::onScreen)
int32_t Debris::onScreen() {
  Camera* camera = projectOnScreen(this);
  if (camera == nullptr || appearance == nullptr || appearance->recalcBounds(camera) == 0) return 0;
  windowsVisible = events.turn;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00659fa0 ?update@Debris@@UAEJXZ (Debris::update)
// The first update scales the velocity it was given by ArmFallVelMag plus 0 to ArmFallVelRange-1. Then it flies
// across the ground at that speed (its height never changes) until its appearance's animation ends; from then each
// update slows it by ArmFallDecelRate along its course, flattened, until its speed is 0. Always 1.
int32_t Debris::update() {
  if (justCreated != 0) {
    auto* type = static_cast<DebrisType*>(objectType);
    const int32_t extra = RandomNumber(crt_ftol(type->armFallVelRange));
    decelRate = type->armFallDecelRate;
    justCreated = 0;
    const double scale = double(extra) + type->armFallVelMag;
    velocity.x = float(scale * velocity.x);
    velocity.y = float(scale * velocity.y);
    velocity.z = float(scale * velocity.z);
    lastVisible = onScreen();
  }
  if (stopped == 0) {
    const float frameLength = shell.frameLength;
    const double dx = double(velocity.x) * frameLength * worldUnitsPerMeter;
    const float dy = float(double(worldUnitsPerMeter) * float(double(frameLength) * velocity.y));
    if (animDone != 0) {
      const double slow = double(frameLength) * decelRate;
      double ux = velocity.x;
      float uy = velocity.y, uz = velocity.z;
      const double speed = std::sqrt((double(uy) * uy + double(uz) * uz) + ux * ux);
      if (speed != 0.0) {
        ux = ux / speed;
        uy = float(double(uy) / speed);
        uz = float(double(uz) / speed);
      }
      const float sy = float(double(uy) * slow);
      const float sz = float(double(uz) * slow);
      velocity.z = 0;
      velocity.x = float(ux * slow + velocity.x);
      velocity.y = float(double(sy) + velocity.y);
      velocity.z = float(double(sz) + velocity.z);
      const double x = velocity.x, y = velocity.y, z = velocity.z;
      if (!(std::sqrt((x * x + y * y) + z * z) > 0.0)) {
        velocity = {0, 0, 0};
        stopped = 1;
      }
    }
    position.x = float(dx + position.x);
    position.y = float(double(dy) + position.y);
  }
  lastVisible = onScreen();
  if (appearance != nullptr) {
    appearance->field08 = lastVisible;
    if (appearance->update() == 0) animDone = 1;
  }
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x0065a1b0 ?randomAngle@Debris@@QAEXAAM@Z (Debris::randomAngle)
// The angle turned by the type's ArmFallYaw, then by 0 to ArmFallYawRange-1 either way (an even chance).
void Debris::randomAngle(float& angle) {
  auto* type = static_cast<DebrisType*>(objectType);
  const float turned = float(double(type->armFallYaw) + angle);
  angle = turned;
  if (RollDice(50) != 0)
    angle = float(double(RandomNumber(crt_ftol(type->armFallYawRange))) + turned);
  else
    angle = float(double(turned) - RandomNumber(crt_ftol(type->armFallYawRange)));
}

// MCX.EXE 2.99.7.2601 @ 0x0065a220 ?render@Debris@@UAEXXZ (Debris::render)
// Drawn (depth 0) from its second update on, when onScreen saw it this turn.
void Debris::render() {
  if (events.gamePaused != 0) onScreen();
  if (windowsVisible == events.turn && justCreated == 0 && appearance != nullptr) appearance->render(0);
}

// MCX.EXE 2.99.7.2601 @ 0x0065a370 ?setPaintScheme@Debris@@QAEXJ@Z (Debris::setPaintScheme)
// Its appearance's recolor table (the mech's colors).
void Debris::setPaintScheme(int32_t index) {
  // FIX (A): no appearance (a piece whose init failed): the original wrote through the null one.
  if (appearance != nullptr) appearance->paletteIndex = index;
}
