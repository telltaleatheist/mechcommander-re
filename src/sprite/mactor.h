#pragma once
#include <cstdint>

#include "Appear/appear.h"
#include "Lib/cvmath.h"
#include "sprite/spritree.h"

class GameObject;
class MovePath;
class PacketFile;
class Shape;


// vtable 0x0077f038
// BattleMech::init 0x00676d6e
class MechActor : public Appearance {
 public:
  GameObject* mech = nullptr;  // +0x38
  SpriteTree* type = nullptr;  // +0x3c
  Shape* shapes[4] = {};
  int32_t frames[4] = {-1, -1, -1, -1};  // +0x50
  uint8_t order[4] = {};                 // +0x60
  int32_t field64[4] = {};               // +0x64
  float rates[4] = {15.0f, 15.0f, 15.0f, 15.0f};  // +0x74
  float stepTime = 0;                    // +0x84
  float field88[3] = {};
  int32_t field94[4] = {};               // +0x94
  int32_t flips[4] = {};
  int32_t fieldB4[4] = {};               // +0xb4
  int32_t firing = 0;                    // +0xc4
  int32_t fieldC8 = 0;                   // +0xc8
  int32_t gesture = 0;                   // +0xcc
  int32_t goal = 0;                      // +0xd0
  int32_t state = 0;                     // +0xd4
  int32_t transitionStep = 0;            // +0xd8
  int32_t nextGesture = -1;              // +0xdc
  float jumpVelocity = 0;                // +0xe0
  float fieldE4 = 0;                     // +0xe4
  float* jumpHeights = nullptr;          // +0xe8
  int32_t jumping = 0;                   // +0xec
  float jumpTime = 0;                    // +0xf0
  vector_3d jumpGoal{};                  // +0xf4
  vector_3d jumpDirection{};             // +0x100
  int32_t jumpReady = 0;                 // +0x10c
  float jumpDistance = 0;                // +0x110
  int32_t jumpPlays = 1;                 // +0x114
  float jumpSpeed = 0;                   // +0x118
  float field11C = 0;                    // +0x11c
  int32_t airborne = 0;                  // +0x120
  int32_t leftArmGone = 0;               // +0x12c
  int32_t rightArmGone = 0;              // +0x130
  int32_t field134 = 0;                  // +0x134
  int32_t inTransition = 0;              // +0x138
  int32_t stepNow = 0;                   // +0x13c
  int32_t reverse = 0;                   // +0x140
  int32_t gestureSet = 0;                // +0x144
  int32_t goalSet = 0;                   // +0x148
  int32_t field14C = 0;                  // +0x14c
  int32_t field150 = 0;                  // +0x150
  int32_t field154 = -1;                 // +0x154
  int32_t paletteIndex = -1;             // +0x158
  float field15C = 3.0f;                 // +0x15c
  int32_t lastFrameHeld = 0;             // +0x160
  int32_t turnAfterRise = 0;             // +0x164
  int32_t turnAfterFall = 0;             // +0x168
  int32_t field174 = 0;                  // +0x174
  int32_t field178 = 0;                  // +0x178
  float shapeLeft = -25.0f;              // +0x17c
  float shapeTop = -25.0f;               // +0x180
  float shapeWidth = 25.0f;              // +0x184
  float shapeHeight = 25.0f;             // +0x188
  int32_t destroyed = 0;                 // +0x18c
  float moveSpeed = 0;                   // +0x190
  int32_t field194 = 0;                  // +0x194
  int32_t gunUp = 0;                     // +0x198
  int32_t raisingGun = 0;                // +0x19c
  int32_t loweringGun = 0;               // +0x1a0
  int32_t gunPoseReset = 0;              // +0x1a4
  int32_t field1A8 = 0;                  // +0x1a8

  static PacketFile* shadows;    // 0x007d86fc
  static uint32_t* shadowShapes; // 0x007d8700
  static int32_t numShadows;     // 0x007d8704

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x1ac); }
  MechActor() { MechActor::init(nullptr, nullptr); }
  // MCX.EXE 2.99.7.2601 @ 0x00676e70 ??_GMechActor@@UAEPAXI@Z (MechActor's deleting destructor)
  ~MechActor() override { MechActor::destroy(); }

  // vtable 0x0077f038
  // MCX.EXE 2.99.7.2601 @ 0x0063d110 ?init@MechActor@@UAEJPAVAppearanceType@@PAVGameObject@@@Z (MechActor::init)
  int32_t init(AppearanceType* type, GameObject* obj) override;
  // MCX.EXE 2.99.7.2601 @ 0x0063ff50 ?destroy@MechActor@@UAEXXZ (MechActor::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0063eaa0 ?update@MechActor@@UAEJXZ (MechActor::update)
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x0063df50 ?render@MechActor@@UAEJJ@Z (MechActor::render)
  int32_t render(int32_t depth) override;
  // MCX.EXE 2.99.7.2601 @ 0x00676e50 ?getAppearanceType@MechActor@@UAEPAVAppearanceType@@XZ
  AppearanceType* getAppearanceType() override { return type; }
  // MCX.EXE 2.99.7.2601 @ 0x006400c0 ?drawBars@MechActor@@UAEXXZ (MechActor::drawBars)
  void drawBars() override;
  // MCX.EXE 2.99.7.2601 @ 0x0063d820 ?recalcBounds@MechActor@@UAEHPAVCamera@@@Z (MechActor::recalcBounds)
  int32_t recalcBounds(Camera* camera) override;
  // MCX.EXE 2.99.7.2601 @ 0x0063ce70 ?setGesture@MechActor@@UAEJK@Z (MechActor::setGesture)
  int32_t setGesture(uint32_t g) override;
  // MCX.EXE 2.99.7.2601 @ 0x0063cf70 ?setGestureGoal@MechActor@@UAEJJ@Z (MechActor::setGestureGoal)
  int32_t setGestureGoal(int32_t g) override;
  // MCX.EXE 2.99.7.2601 @ 0x00676e60 ?getFrameNumber@MechActor@@UAEJXZ (MechActor::getFrameNumber)
  int32_t getFrameNumber() override { return frames[0]; }

  // MCX.EXE 2.99.7.2601 @ 0x0063ce60 ?hitMech@MechActor@@QAEHJ@Z (MechActor::hitMech)
  int32_t hitMech(int32_t) { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x0063ceb0 ?getNumFramesInGesture@MechActor@@QAEMK@Z
  float getNumFramesInGesture(uint32_t g);
  // MCX.EXE 2.99.7.2601 @ 0x0063cef0 ?getVelocityOfGesture@MechActor@@QAEMK@Z
  float getVelocityOfGesture(uint32_t g);
  // MCX.EXE 2.99.7.2601 @ 0x0063cf30 ?getHotSpotIndex@MechActor@@QAEKK@Z (MechActor::getHotSpotIndex)
  uint32_t getHotSpotIndex(uint32_t g);
  // MCX.EXE 2.99.7.2601 @ 0x0063cf50 ?preloadGestures@MechActor@@QAEXJM@Z (MechActor::preloadGestures)
  void preloadGestures(int32_t unused1, float unused2) { type->preloadGestures(unused1, unused2); }
  // MCX.EXE 2.99.7.2601 @ 0x0063d520 ?setCombatMode@MechActor@@QAEXH@Z (MechActor::setCombatMode)
  void setCombatMode(int32_t on);
  // MCX.EXE 2.99.7.2601 @ 0x0063d5f0 ?setJumpParameters@MechActor@@QAEJAAVvector_3d@@H@Z
  int32_t setJumpParameters(const vector_3d& dest, int32_t unused);
  // MCX.EXE 2.99.7.2601 @ 0x0063d640 ?getVelocityMagnitude@MechActor@@QAEMXZ (MechActor::getVelocityMagnitude)
  float getVelocityMagnitude();
  // MCX.EXE 2.99.7.2601 @ 0x0063d770 ?setMovePath@MechActor@@QAEJPAVMovePath@@@Z (MechActor::setMovePath)
  int32_t setMovePath(const MovePath* path);
  // MCX.EXE 2.99.7.2601 @ 0x0063d7d0 ?forceStop@MechActor@@QAEXXZ (MechActor::forceStop): never called; preserved.
  void forceStop() { moveSpeed = 0; }
  // MCX.EXE 2.99.7.2601 @ 0x0063d7e0 ?checkStop@MechActor@@QAEHXZ (MechActor::checkStop)
  int32_t checkStop();
  // MCX.EXE 2.99.7.2601 @ 0x0063db20 ?renderJump@MechActor@@QAEXXZ (MechActor::renderJump)
  void renderJump();
  // MCX.EXE 2.99.7.2601 @ 0x0063fef0 ?destroyShadows@MechActor@@SAXXZ (MechActor::destroyShadows)
  static void destroyShadows();
  // MCX.EXE 2.99.7.2601 @ 0x00640360 ?drawTargetDamage@MechActor@@QAEXXZ: never called; preserved.
  void drawTargetDamage();

  // FIX (A): docs/fixes.md (MechActor::held).
  int32_t held(uint32_t offset) const;
  void setHeld(uint32_t offset, int32_t value);
  static uint8_t* shadowShape(int32_t i);

 private:
  int32_t heldWords[4] = {};
  const SpriteTreeGesture* gestureRecord(int32_t g) const;
  float facingAngle() const;
  static void readShadows();
  void turnFrameAround();
  void turnFrameAroundExtended();
};

// MCX.EXE 2.99.7.2601 @ 0x0063daa0 ?calcRotation@@YAJMJ@Z (calcRotation)
int32_t calcRotation(float angle, int32_t rotations);
// MCX.EXE 2.99.7.2601 @ 0x0063ff70 ?DrawBox@@YAXMMMM@Z (DrawBox): never called; preserved.
void DrawBox(float left, float top, float right, float bottom);

extern const int8_t hotSpotFinderArray[28];      // 0x0078d744
extern const int8_t mechSpeedStateArray[28];     // 0x0078d760
extern const int8_t transitionArray[0x32c];      // 0x0078d77c
extern const int32_t equivalentGestureArray[9];  // 0x0078daa8
extern const float forceEightBottomArray[9];     // 0x0078dacc
extern const float forceSixteenOtherArray[17];   // 0x0078daf0
extern int32_t singleStepMode;                   // 0x0078db34
extern int32_t only45Pixel;                      // 0x007d870c
extern int32_t mechElements;                     // 0x007d8710
extern int32_t nextStep;                         // 0x00809430
extern int32_t prevStep;                         // 0x00809434

// FIX (A): docs/fixes.md (MechActorHooks).
void mechPlaySample(uint32_t sample, GameObject* mech);  // SoundSystem::playDigitalSample 0x0073a6f0 (sample, 1, mech, 0, 0)

struct MechActorHooks {
  void (*playSample)(uint32_t sample, GameObject* mech) = mechPlaySample;  // stands for SoundSystem::playDigitalSample 0x0073a6f0
};
extern MechActorHooks mechActorHooks;
