#pragma once
#include <cstdint>

#include "Appear/appear.h"
#include "sprite/elmtree.h"

class GameObject;
class Shape;

// vtable 0x0077db24
class ElementalActor : public Appearance {
 public:
  ElementalTree* type = nullptr;  // +0x38
  // FIX (A): docs/fixes.md (ElementalActor).
  uint32_t currentShapeBlock = 0;
  int32_t currentFrame = -1;      // +0x40
  int32_t field44 = 0;            // +0x44
  float frameRate = 15.0f;        // +0x48
  float time = 0;                 // +0x4c
  int32_t frameCount = 0;         // +0x50
  int32_t field54 = 0;            // +0x54
  int32_t gesture = 0;            // +0x58
  int32_t oldGesture = 0;         // +0x60
  float velocity = 0;             // +0x64
  float velocityScale = 1.0f;     // +0x6c
  int32_t jumping = 0;            // +0x70
  int32_t field74 = 0;            // +0x74
  int32_t field78 = 0;
  int32_t field7c = 0;
  int32_t field80 = 0;
  int32_t jumpReady = 0;          // +0x84
  int32_t jumpPlays = 1;          // +0x8c
  int32_t field90 = 0;            // +0x90
  int32_t field94 = 0;
  int32_t field98 = 0;
  int32_t field9c = 0;
  int32_t goalSet = 0;            // +0xa0
  int32_t paletteIndex = -1;      // +0xa4
  float shapeLeft = -15.0f;       // +0xa8
  float shapeTop = -15.0f;        // +0xac
  float shapeWidth = 30.0f;       // +0xb0
  float shapeHeight = 30.0f;      // +0xb4

  static void* operator new(size_t size) noexcept { return newBlock(size, 0xb8); }
  ElementalActor() { ElementalActor::init(nullptr, nullptr); }
  // MCX.EXE 2.99.7.2601 @ 0x0065bec0 ??_EElementalActor@@UAEPAXI@Z (ElementalActor's deleting destructor)
  ~ElementalActor() override { ElementalActor::destroy(); }

  // vtable 0x0077db24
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
  // FIX (A): docs/fixes.md (ElementalActor).
  int32_t goal() const;
  void setGoal(int32_t g);

 private:
  int32_t goalWord = -1;
  // FIX (A): docs/fixes.md (ElementalActor).
  const ElementalGesture* gestureRecord(int32_t g) const;
  float facingAngle() const;
};
