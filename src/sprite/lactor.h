#pragma once
// Elemental appearances: armored infantry drawn one frame at a time for its gesture and facing (the original's
// L:\mcx\sprite\lactor.cpp and sprite\lactor.h, class ElementalActor). MC1-48. docs/appearance.md, "Elemental
// appearances".
#include <cstdint>

#include "Appear/appear.h"
#include "sprite/elmtree.h"

class GameObject;
class Shape;

// An elemental's appearance (0xb8 bytes, vtable 0x0077db24), made only by Elemental::init. Its gestures: 0 standing,
// 1 walking, 2 jumping (the type's Gestures<n>).
class ElementalActor : public Appearance {
 public:
  ElementalTree* type = nullptr;  // +0x38
  // +0x3c the frame render last drew. FIX (A): held as the Shape's block in the data heap, as the original's field
  // is: the type's removeShape leaves it naming a frame let go (a kept quirk), which the original reads as whatever
  // Shape is in that block later (docs/appearance.md, "Frames held by their block").
  uint32_t currentShapeBlock = 0;
  int32_t currentFrame = -1;      // +0x40 the gesture's step (-1 until the first update)
  int32_t field44 = 0;            // +0x44 init's 0, not read here
  float frameRate = 15.0f;        // +0x48 the gesture's, unsigned, times velocityScale once stepped
  float time = 0;                 // +0x4c seconds in the gesture (rescaled when the rate changes)
  int32_t frameCount = 0;         // +0x50 the steps so far (time times the rate, floored)
  int32_t field54 = 0;            // +0x54 init's 0, not read here
  int32_t gesture = 0;            // +0x58 the gesture played
  // +0x5c the gesture asked for: init leaves it (the heap block's word); setGesture, setGestureGoal and
  // setJumpParameters set it. Kept in the block: goal(), setGoal().
  int32_t oldGesture = 0;         // +0x60 set with the gesture, not read here
  float velocity = 0;             // +0x64 the jump's speed, or the gesture's (getVelocityMagnitude)
  // +0x68 never written or read.
  float velocityScale = 1.0f;     // +0x6c setVelocityPercentage's: the gestures play this much faster
  int32_t jumping = 0;            // +0x70 playing the jump
  int32_t field74 = 0;            // +0x74 to +0x80 init's 0, not read here
  int32_t field78 = 0;
  int32_t field7c = 0;
  int32_t field80 = 0;
  int32_t jumpReady = 0;          // +0x84 setJumpParameters' 1: the jump (gesture 2) may be asked for
  // +0x88 never written or read.
  int32_t jumpPlays = 1;          // +0x8c init's 1: the jump's frames advance only while set
  int32_t field90 = 0;            // +0x90 to +0x9c init's 0, not read here
  int32_t field94 = 0;
  int32_t field98 = 0;
  int32_t field9c = 0;
  int32_t goalSet = 0;            // +0xa0 a goal set since the last update (another is refused)
  int32_t paletteIndex = -1;      // +0xa4 the recolor table's index: init's -1 (none), nothing sets it
  float shapeLeft = -15.0f;       // +0xa8 the frame's corner from its hot spot, and its size (recalcBounds)
  float shapeTop = -15.0f;        // +0xac
  float shapeWidth = 30.0f;       // +0xb0
  float shapeHeight = 30.0f;      // +0xb4

  static void* operator new(size_t size) noexcept { return newBlock(size, 0xb8); }
  // The constructor (inline in Elemental::init at 0x0065bd10): the base's fields cleared, then init(0, 0). The
  // object then calls init with its type.
  ElementalActor() { ElementalActor::init(nullptr, nullptr); }
  // MCX.EXE 2.99.7.2601 @ 0x0065bec0 ??_EElementalActor@@UAEPAXI@Z (ElementalActor's deleting destructor)
  ~ElementalActor() override { ElementalActor::destroy(); }

  // In the vtable's order (0x0077db24).
  // MCX.EXE 2.99.7.2601 @ 0x0063c570 ?init@ElementalActor@@UAEJPAVAppearanceType@@PAVGameObject@@@Z
  int32_t init(AppearanceType* type, GameObject* obj) override;
  // MCX.EXE 2.99.7.2601 @ 0x0063ce30 ?destroy@ElementalActor@@UAEXXZ (ElementalActor::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0063cbc0 ?update@ElementalActor@@UAEJXZ (ElementalActor::update)
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x0063c950 ?render@ElementalActor@@UAEJJ@Z (ElementalActor::render)
  int32_t render(int32_t depth) override;
  // MCX.EXE 2.99.7.2601 @ 0x0065be70 ?getAppearanceType@ElementalActor@@UAEPAVAppearanceType@@XZ
  AppearanceType* getAppearanceType() override { return type; }
  // MCX.EXE 2.99.7.2601 @ 0x0063ce50 ?drawBars@ElementalActor@@UAEXXZ (ElementalActor::drawBars)
  void drawBars() override {}
  // MCX.EXE 2.99.7.2601 @ 0x0063c6f0 ?recalcBounds@ElementalActor@@UAEHPAVCamera@@@Z (ElementalActor::recalcBounds)
  int32_t recalcBounds(Camera* camera) override;
  // MCX.EXE 2.99.7.2601 @ 0x0065be80 ?setGesture@ElementalActor@@UAEJK@Z (ElementalActor::setGesture)
  int32_t setGesture(uint32_t g) override {
    gesture = int32_t(g);
    oldGesture = int32_t(g);
    setGoal(int32_t(g));
    return 0;
  }
  // MCX.EXE 2.99.7.2601 @ 0x0063c510 ?setGestureGoal@ElementalActor@@UAEJJ@Z (ElementalActor::setGestureGoal)
  int32_t setGestureGoal(int32_t goal) override;
  // MCX.EXE 2.99.7.2601 @ 0x0063c6c0 ?setVelocityPercentage@ElementalActor@@UAEXM@Z
  void setVelocityPercentage(float percentage) override;
  // MCX.EXE 2.99.7.2601 @ 0x0065beb0 ?getFrameNumber@ElementalActor@@UAEJXZ (ElementalActor::getFrameNumber)
  int32_t getFrameNumber() override { return currentFrame; }
  // MCX.EXE 2.99.7.2601 @ 0x0065bea0 ?getGesture@ElementalActor@@UAEJXZ (ElementalActor::getGesture, slot 0x34)
  virtual int32_t getGesture() { return gesture; }

  // MCX.EXE 2.99.7.2601 @ 0x0063c480 ?getNumFramesInGesture@ElementalActor@@QAEMK@Z
  float getNumFramesInGesture(uint32_t g);
  // MCX.EXE 2.99.7.2601 @ 0x0063c4c0 ?getVelocityOfGesture@ElementalActor@@QAEMK@Z
  float getVelocityOfGesture(uint32_t g);
  // MCX.EXE 2.99.7.2601 @ 0x0063c4f0 ?preloadGestures@ElementalActor@@QAEXJM@Z (ElementalActor::preloadGestures)
  void preloadGestures(int32_t unused1, float unused2) { type->preloadGestures(unused1, unused2); }
  // MCX.EXE 2.99.7.2601 @ 0x0063c640 ?setJumpParameters@ElementalActor@@QAEJM@Z (ElementalActor::setJumpParameters)
  int32_t setJumpParameters(float distance);
  // MCX.EXE 2.99.7.2601 @ 0x0063c690 ?getVelocityMagnitude@ElementalActor@@QAEMXZ
  float getVelocityMagnitude();

  Shape* currentShape() const;
  void setCurrentShape(Shape* shape);
  // +0x5c, the gesture asked for, as the heap block holds it (FIX (A), as VFXBuildingAppearance::tile).
  int32_t goal() const;
  void setGoal(int32_t g);

 private:
  int32_t goalWord = -1;  // the goal while the object has no block (made outside the appearance heap)
  // The type's gesture record, or none past the table (FIX (A): the original reads past it).
  const ElementalGesture* gestureRecord(int32_t g) const;
  // The facing's angle from UnitX, degrees (render's and update's, the same code).
  float facingAngle() const;
};
