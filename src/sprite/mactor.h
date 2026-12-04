#pragma once
// Mech appearances: a mech drawn in four parts (legs, torso, two arms) from its SpriteTree, walking, running,
// turning, firing, jumping, falling and lying destroyed through the gesture transitions, with its shadow (the
// original's L:\mcx\sprite\Mactor.cpp and sprite\mactor.h, class MechActor). MC1-52. docs/appearance.md, "Mech
// appearances".
#include <cstdint>

#include "Appear/appear.h"
#include "Lib/cvmath.h"
#include "sprite/spritree.h"

class GameObject;
class MovePath;
class PacketFile;
class Shape;

// The gestures (the SpriteTree FIT's Gestures<n>, docs/appearance.md): 0 park, 1 stand to park, 2 stand, 3 stand to
// walk, 4 walk, 5 walk to stand... 7 run, 0x0e to 0x13 the falls, 0x14 the jump, 0x15/0x16 getting up, 0x17/0x18
// lying destroyed, 0x1a the gun held up, 0x1b raising or lowering it. The states setGestureGoal takes are 0 to 8 (a
// gesture each: equivalentGestureArray).

// A mech's appearance (0x1ac bytes, vtable 0x0077f038), made only by BattleMech::init (0x00676d6e).
class MechActor : public Appearance {
 public:
  GameObject* mech = nullptr;  // +0x38 BattleMech::init's: the mech (its object type names the crash text)
  SpriteTree* type = nullptr;  // +0x3c
  // +0x40 each part's frame from the last render: 0 legs, 1 torso, 2 and 3 the arms (getGesture's parts). The
  // type's removeShape clears one it lets go.
  Shape* shapes[4] = {};
  int32_t frames[4] = {-1, -1, -1, -1};  // +0x50 each part's step in its gesture (-1 until the first update)
  uint8_t order[4] = {};                 // +0x60 the parts in the order drawn (update's: arms behind or before)
  int32_t field64[4] = {};               // +0x64 init's 0, not read here
  float rates[4] = {15.0f, 15.0f, 15.0f, 15.0f};  // +0x74 each part's frame rate (unsigned)
  float stepTime = 0;                    // +0x84 the time not yet stepped (+0x88 to +0x90 init's 0, not read)
  float field88[3] = {};
  int32_t field94[4] = {};               // +0x94 init's 0, not read here
  // +0xa4 each part's mirroring (getGesture's and setGesture's flip): init leaves them, the heap block's words.
  int32_t flips[4] = {};
  int32_t fieldB4[4] = {};               // +0xb4 init's 0, not read here
  int32_t firing = 0;                    // +0xc4 the gesture is a firing one (written, not read here)
  int32_t fieldC8 = 0;                   // +0xc8 init's 0, not read here
  int32_t gesture = 0;                   // +0xcc the gesture played
  int32_t goal = 0;                      // +0xd0 the state asked for (-1 none)
  int32_t state = 0;                     // +0xd4 the state reached (equivalentGestureArray's)
  int32_t transitionStep = 0;            // +0xd8 the step in the transition (init leaves it)
  int32_t nextGesture = -1;              // +0xdc the transition's next gesture (-1 none; a goal starts only then)
  float jumpVelocity = 0;                // +0xe0 the jump's speed while airborne, else 0 (getVelocityMagnitude)
  float fieldE4 = 0;                     // +0xe4 set with it (init leaves it)
  float* jumpHeights = nullptr;          // +0xe8 the jump's (or getting up's) height table, a frame each
  int32_t jumping = 0;                   // +0xec 1 from the jump's start to its landing
  float jumpTime = 0;                    // +0xf0 setJumpParameters' 4.0, then the jump's distance over its speed
  vector_3d jumpGoal{};                  // +0xf4 setJumpParameters' destination
  vector_3d jumpDirection{};             // +0x100 (init leaves it)
  int32_t jumpReady = 0;                 // +0x10c setJumpParameters' 1: the jump goal may be asked for
  float jumpDistance = 0;                // +0x110 the distance, plus three tenths
  int32_t jumpPlays = 1;                 // +0x114 the jump's frames advance only while set
  float jumpSpeed = 0;                   // +0x118 the jump's speed (written to +0xe0 at lift-off)
  float field11C = 0;                    // +0x11c
  int32_t airborne = 0;                  // +0x120 between lift-off and landing
  // +0x124 lift-off's frame and +0x128 landing's: init leaves them, kept in the block (airborneFrame()).
  int32_t leftArmGone = 0;               // +0x12c the part-2 arm isn't drawn
  int32_t rightArmGone = 0;              // +0x130 the part-3 arm isn't drawn
  int32_t field134 = 0;                  // +0x134 init's 0, not read here
  int32_t inTransition = 0;              // +0x138 a goal's transition playing
  int32_t stepNow = 0;                   // +0x13c the transition's next gesture starts at this update
  int32_t reverse = 0;                   // +0x140 the gesture plays backward
  int32_t gestureSet = 0;                // +0x144 setGesture's: once only
  int32_t goalSet = 0;                   // +0x148 a goal set since the last update (another is refused)
  int32_t field14C = 0;                  // +0x14c init's 0: while set (with +0x150) a gesture holds its last frame
  int32_t field150 = 0;                  // +0x150
  int32_t field154 = -1;                 // +0x154 init's -1, not read here
  int32_t paletteIndex = -1;             // +0x158 the recolor table's index: init's -1 (none), nothing sets it
  float field15C = 3.0f;                 // +0x15c init's 3.0, not read here
  int32_t lastFrameHeld = 0;             // +0x160 lying destroyed on the last frame
  int32_t turnAfterRise = 0;             // +0x164 the frame turned around once up from a fall
  int32_t turnAfterFall = 0;             // +0x168 the frame turned around at the next stand
  // +0x16c a fall's start frame set and +0x170 that frame: init leaves them, kept in the block (fallFrame()).
  int32_t field174 = 0;                  // +0x174 1 while falling, down or jumping-start (not read here)
  int32_t field178 = 0;                  // +0x178
  float shapeLeft = -25.0f;              // +0x17c the frames' corner from the hot spot, and their size
  float shapeTop = -25.0f;               // +0x180
  float shapeWidth = 25.0f;              // +0x184
  float shapeHeight = 25.0f;             // +0x188
  int32_t destroyed = 0;                 // +0x18c lying destroyed: the torso not drawn, a step goes to 0x17/0x18
  float moveSpeed = 0;                   // +0x190 setMovePath's 5.0 while the path has a step left
  int32_t field194 = 0;                  // +0x194
  int32_t gunUp = 0;                     // +0x198 the gun held up (gesture 0x1a)
  int32_t raisingGun = 0;                // +0x19c (gesture 0x1b forward)
  int32_t loweringGun = 0;               // +0x1a0 (gesture 0x1b backward)
  int32_t gunPoseReset = 0;              // +0x1a4 the arms' frames set for the pose at the next update
  int32_t field1A8 = 0;                  // +0x1a8 init's 0: while set, a mech never stops (checkStop)

  // The shadows' frames, one packet file read once for all mechs ("shadow.pak"; 0x80 at most).
  static PacketFile* shadows;    // 0x007d86fc
  static uint32_t* shadowShapes; // 0x007d8700 a table in systemHeap of the frames' blocks (their addresses)
  static int32_t numShadows;     // 0x007d8704

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x1ac); }
  // The constructor (inline in BattleMech::init): the base's fields cleared, then init(0, 0); the mech then set,
  // and init called with the type.
  MechActor() { MechActor::init(nullptr, nullptr); }
  // MCX.EXE 2.99.7.2601 @ 0x00676e70 ??_GMechActor@@UAEPAXI@Z (MechActor's deleting destructor)
  ~MechActor() override { MechActor::destroy(); }

  // In the vtable's order (0x0077f038).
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

  // +0x124/+0x128 and +0x16c/+0x170 as the heap block holds them (FIX (A), as ElementalActor::goal).
  int32_t held(uint32_t offset) const;
  void setHeld(uint32_t offset, int32_t value);
  // A shadow's frame (the port's pointer for shadowShapes' entry).
  static uint8_t* shadowShape(int32_t i);

 private:
  int32_t heldWords[4] = {};  // the held words while the object has no block (made outside the appearance heap)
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

// Mactor.cpp's tables (docs/appearance.md, "Mech appearances").
extern const int8_t hotSpotFinderArray[28];      // 0x0078d744 each gesture's hot spot (jump heights' index)
extern const int8_t mechSpeedStateArray[28];     // 0x0078d760 never read; preserved
extern const int8_t transitionArray[0x32c];      // 0x0078d77c the gestures from state to goal, 10 a pair
extern const int32_t equivalentGestureArray[9];  // 0x0078daa8 each state's gesture
extern const float forceEightBottomArray[9];     // 0x0078dacc never read; preserved
extern const float forceSixteenOtherArray[17];   // 0x0078daf0 never read; preserved
extern int32_t singleStepMode;                   // 0x0078db34 1: frames step only on the step keys (gamesys.fit's
                                                 // SingleStep; Scenario::init sets 0, as the file has none)
extern int32_t only45Pixel;                      // 0x007d870c read by the camera window's zoom only
extern int32_t mechElements;                     // 0x007d8710 the mech elements drawn (counted, never read)
// Scenario's (step 5): the single-step keys.
extern int32_t nextStep;                         // 0x00809430
extern int32_t prevStep;                         // 0x00809434

// The mech's sounds and effects, until step 5's objects: SoundSystem::playDigitalSample(soundSystem, 0x1d, 1,
// mech, 0, 0) at a fall's tenth frame, and BattleMech::createJumpFX at the jump's start (a direct call). FIX (A):
// a hook here (the tests record them); with none, the sound plays through soundSystem when there is one.
struct MechActorHooks {
  void (*playSample)(uint32_t sample, GameObject* mech) = nullptr;
};
extern MechActorHooks mechActorHooks;
