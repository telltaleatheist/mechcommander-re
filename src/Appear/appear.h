#pragma once
// An appearance: one object's look on the map, using its type's frames (the original's L:\mcx\Appear\Appear.cpp
// and appear\appear.h). The base class: where the object is on screen, its bounds there, and the select boxes and
// brackets drawn around it. Each kind's own (VFX, vehicle, pop-up, arm, building, line, Elemental) is in
// src/sprite/ and src/Appear/lineappr.*; a mech's is MC1-52's. docs/appearance.md.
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
  // +0x00 the vtable
  uint32_t appearanceClass = 0;  // +0x04 init's 0x70000000 (getAppearanceClass doesn't read it: it answers 0)
  int32_t field08 = 0;           // +0x08 init's 0
  int32_t boundsSet = 0;         // +0x0c 1 once recalcBounds read a frame's size
  ObjectStandIn* object = nullptr;  // +0x10 the object it draws (a stand-in until the movers and buildings come)
  vector_2d screenPos{};         // +0x14 where render last put the object on screen
  float flashTime = 0;           // +0x1c a captured object's select box: seconds left to flash it
  int32_t flashing = 0;          // +0x20 its box flashing
  int32_t flashed = 0;           // +0x24 done flashing (not again)
  float upperLeftX = 0;          // +0x28 the bounds on screen (recalcBounds)
  float upperLeftY = 0;          // +0x2c
  float lowerRightX = 0;         // +0x30
  float lowerRightY = 0;         // +0x34

  // MCX.EXE 2.99.7.2601 @ 0x006ab820 ??2Appearance@@SAPAXI@Z (Appearance::operator new)
  // From AppearanceTypeList's heap while it runs, else nullptr. FIX (A): a block of the original's size there, the
  // object beside it (heapObjectNew); each class names its size.
  static void* newBlock(size_t size, uint32_t originalSize) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006ab850 ??3Appearance@@SAXPAX@Z (Appearance::operator delete)
  static void operator delete(void* p);

  Appearance() = default;
  Appearance(const Appearance&) = delete;
  Appearance& operator=(const Appearance&) = delete;
  // MCX.EXE 2.99.7.2601 @ 0x006512a0 ??_EAppearance@@UAEPAXI@Z (Appearance's deleting destructor): init(0, 0).
  // Each class's runs its destroy first.
  virtual ~Appearance() { Appearance::init(nullptr, nullptr); }

  // In the vtable's order (0x0077cb18).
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
  // Where the object is on the camera's screen (where render last put it, with no camera). Called by the object
  // queue and the interface (step 5).
  vector_2d getScreenPos(Camera* camera);
  // MCX.EXE 2.99.7.2601 @ 0x006ab950 ?drawSelectBox@Appearance@@QAEXE@Z (Appearance::drawSelectBox)
  void drawSelectBox(uint8_t color);
  // MCX.EXE 2.99.7.2601 @ 0x006abd10 ?drawSelectBrackets@Appearance@@QAEXE@Z (Appearance::drawSelectBrackets)
  void drawSelectBrackets(uint8_t color);

 protected:
  // The box drawSelectBox and drawSelectBrackets go around, and drawBars' top: the type's Bounds (halved when
  // zoomed out) from where the object is, or the bounds on screen when the type has none.
  void boxCorners(float& left, float& top, float& right, float& bottom);
};

// The draw offset of the object an appearance draws, for the classes that have one (BigGameObject's +0x8c, +0x90,
// read only for the classes 0x15, 0x16, 0x17 and 0x1b): true and the offset; false for the others. A tree's, a
// terrain object's and a tree building's are their own fields (their classes are ported), the others' a stand-in's.
bool drawOffsetOf(ObjectStandIn* obj, int32_t& x, int32_t& y);
// A building's (class 0x10) draw offset, as VFXBuildingAppearance reads it: true and the offset; false for another
// class. A Building's own fields, a stand-in's otherwise (a test's).
bool buildingDrawOffsetOf(ObjectStandIn* obj, int32_t& x, int32_t& y);
// A pop-up's (a turret, class 0x1e, or a gate, 0x1f) draw offset, as PUAppearance reads it: true and the offset;
// false for another class. A Gate's own fields, a stand-in's otherwise (a turret's until its class).
bool popUpDrawOffsetOf(ObjectStandIn* obj, int32_t& x, int32_t& y);
// The health bars' full length: the object's type's +0x30 (its DmgLevel). A Building's, TreeBuilding's and Gate's
// from their types, a stand-in's from its stand-in type.
int32_t damageLevelOf(ObjectStandIn* obj);
