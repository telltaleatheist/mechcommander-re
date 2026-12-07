#pragma once
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"

class AppearanceType;
class Camera;
class GameObject;
class ObjectStandIn;
class Shape;

class Appearance {
 public:
  uint32_t appearanceClass = 0;  // +0x04
  int32_t field08 = 0;           // +0x08
  int32_t boundsSet = 0;         // +0x0c
  ObjectStandIn* object = nullptr;  // +0x10
  vector_2d screenPos{};         // +0x14
  float flashTime = 0;           // +0x1c
  int32_t flashing = 0;          // +0x20
  int32_t flashed = 0;           // +0x24
  float upperLeftX = 0;          // +0x28
  float upperLeftY = 0;          // +0x2c
  float lowerRightX = 0;         // +0x30
  float lowerRightY = 0;         // +0x34

  // MCX.EXE 2.99.7.2601 @ 0x006ab820 ??2Appearance@@SAPAXI@Z (Appearance::operator new)
// FIX (A): docs/fixes.md (Appearance::operator new).
  static void* newBlock(size_t size, uint32_t originalSize) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006ab850 ??3Appearance@@SAXPAX@Z (Appearance::operator delete)
  static void operator delete(void* p);

  Appearance() = default;
  Appearance(const Appearance&) = delete;
  Appearance& operator=(const Appearance&) = delete;
  // MCX.EXE 2.99.7.2601 @ 0x006512a0 ??_EAppearance@@UAEPAXI@Z (Appearance's deleting destructor): init(0, 0).
  virtual ~Appearance() { Appearance::init(nullptr, nullptr); }

  // vtable 0x0077cb18
  // MCX.EXE 2.99.7.2601 @ 0x00651220 ?init@Appearance@@UAEJPAVAppearanceType@@PAVGameObject@@@Z (Appearance::init)
  virtual int32_t init(AppearanceType* type, GameObject* obj);
  // MCX.EXE 2.99.7.2601 @ 0x00651240 ?destroy@Appearance@@UAEXXZ (Appearance::destroy): init(0, 0), through the vtable
  virtual void destroy() { init(nullptr, nullptr); }
  // MCX.EXE 2.99.7.2601 @ 0x00651250 ?update@Appearance@@UAEJXZ (Appearance::update)
  virtual int32_t update() { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00651260 ?render@Appearance@@UAEJJ@Z (Appearance::render)
  virtual int32_t render(int32_t /*depth*/) { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00651270 ?getAppearanceType@Appearance@@UAEPAVAppearanceType@@XZ
  virtual AppearanceType* getAppearanceType() { return nullptr; }
  // MCX.EXE 2.99.7.2601 @ 0x006ab940 ?drawBars@Appearance@@UAEXXZ (Appearance::drawBars)
  virtual void drawBars() {}
  // MCX.EXE 2.99.7.2601 @ 0x00651280 ?recalcBounds@Appearance@@UAEHPAVCamera@@@Z (Appearance::recalcBounds)
  virtual int32_t recalcBounds(Camera* camera);
  // MCX.EXE 2.99.7.2601 @ 0x00651160 ?setGesture@Appearance@@UAEJK@Z (Appearance::setGesture)
  virtual int32_t setGesture(uint32_t /*gesture*/) { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00651170 ?setGestureGoal@Appearance@@UAEJJ@Z (Appearance::setGestureGoal)
  virtual int32_t setGestureGoal(int32_t /*goal*/) { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00651180 ?setVelocityPercentage@Appearance@@UAEXM@Z (Appearance::setVelocityPercentage)
  virtual void setVelocityPercentage(float /*percentage*/) {}
  // MCX.EXE 2.99.7.2601 @ 0x00651190 ?getFrameNumber@Appearance@@UAEJXZ (Appearance::getFrameNumber)
  virtual int32_t getFrameNumber() { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x006511a0 ?getAppearanceClass@Appearance@@UAEKXZ (Appearance::getAppearanceClass)
  virtual uint32_t getAppearanceClass() { return 0; }

  // MCX.EXE 2.99.7.2601 @ 0x006ab870 ?getScreenPos@Appearance@@QAE?AVvector_2d@@PAVCamera@@@Z
  vector_2d getScreenPos(Camera* camera);
  // MCX.EXE 2.99.7.2601 @ 0x006ab950 ?drawSelectBox@Appearance@@QAEXE@Z (Appearance::drawSelectBox)
  void drawSelectBox(uint8_t color);
  // MCX.EXE 2.99.7.2601 @ 0x006abd10 ?drawSelectBrackets@Appearance@@QAEXE@Z (Appearance::drawSelectBrackets)
  void drawSelectBrackets(uint8_t color);

 protected:
  void boxCorners(float& left, float& top, float& right, float& bottom);
};

bool drawOffsetOf(ObjectStandIn* obj, int32_t& x, int32_t& y);
bool buildingDrawOffsetOf(ObjectStandIn* obj, int32_t& x, int32_t& y);
bool popUpDrawOffsetOf(ObjectStandIn* obj, int32_t& x, int32_t& y);
int32_t damageLevelOf(ObjectStandIn* obj);
// Class 0x1e reads: +0x8c/+0x90 (pixelOffsetX/Y), +0xd8 (facing), +0xe4 (fieldE4) of a real Turret, else the stand-in's.
void turretDrawOffset(ObjectStandIn* obj, int32_t& x, int32_t& y);
float turretFacingOf(ObjectStandIn* obj);
int32_t turretFieldE4(ObjectStandIn* obj);
// +0x8ac, +0x274, +0x8c8, +0x10c, +0x44, +0x148, +0x144 of a real GroundVehicle, Mover or TrainCar, else the stand-in's.
float turretRotationOf(ObjectStandIn* o);
float totalEffectivenessOf(ObjectStandIn* o);
int32_t canRefitOf(ObjectStandIn* o);
uint8_t refitFullOf(ObjectStandIn* o);
int32_t trainCarFullOf(ObjectStandIn* o);
float weaponEffectivenessOf(ObjectStandIn* o);
float maxWeaponEffectivenessOf(ObjectStandIn* o);
