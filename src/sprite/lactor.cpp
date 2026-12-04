// The original's L:\mcx\sprite\lactor.cpp: ElementalActor (MC1-48). docs/appearance.md, "Elemental appearances".
#include "sprite/lactor.h"

#include <cmath>
#include <cstring>

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Color/Color.h"
#include "Engine/ceglist.h"
#include "Engine/elements.h"
#include "Object/objstandin.h"
#include "Object/team.h"
#include "Terrain/terrain.h"
#include "Vfx/vfx.h"
#include "crt/acos.h"
#include "crt/ftol.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "sprite/sprtmgr.h"
#include "sprite/vfxshape.h"

namespace {
// An x87 compare's "equal" (C3), which an unordered compare sets too.
bool x87Equal(double a, double b) { return a == b || std::isnan(a) || std::isnan(b); }
}  // namespace

Shape* ElementalActor::currentShape() const { return spriteManager->shapeAt(currentShapeBlock); }
void ElementalActor::setCurrentShape(Shape* shape) {
  currentShapeBlock = heapObjectAddress(spriteManager->dataHeap, shape);
}

int32_t ElementalActor::goal() const {
  // FIX (A): the original's +0x5c is its block's word until something sets it; the port's object lives beside its
  // block (docs/heaps.md, "Objects in a heap"), so the word is kept there.
  const uint32_t block = AppearanceType::blockOf(this);
  if (block == 0) return goalWord;
  int32_t word;
  std::memcpy(&word, AppearanceTypeList::appearanceHeap->at(block + 0x5c), 4);
  return word;
}

void ElementalActor::setGoal(int32_t g) {
  const uint32_t block = AppearanceType::blockOf(this);
  if (block == 0) {
    goalWord = g;
    return;
  }
  std::memcpy(AppearanceTypeList::appearanceHeap->at(block + 0x5c), &g, 4);
}

const ElementalGesture* ElementalActor::gestureRecord(int32_t g) const {
  // FIX (A): a gesture past the table (setGestureGoal lets one past the last through, a goal never set is the
  // block's word) is none; the original reads the data heap past the table (docs/appearance.md).
  if (g < 0 || g >= int32_t(type->numGestures)) return nullptr;
  return &type->gestures[g];
}

float ElementalActor::facingAngle() const {
  const frame_of_ref f = object->getFrame();
  const vector_3d& i = f.i;
  // The dot product summed z, y, x; the x87's compares: the sum unrounded below -1 (or NaN) gives -1, the stored
  // float above 1 gives 1.
  const double sum = (double(UnitX.z) * i.z + double(UnitX.y) * i.y) + double(UnitX.x) * i.x;
  float dot = float(sum);
  if (!(sum >= -1.0)) dot = -1.0f;
  if (dot > 1.0) dot = 1.0f;
  double degrees = crt_acos(dot) * 57.2957795132;
  if (!(i.y >= 0.0)) degrees = -degrees;
  return float(degrees);
}

int32_t ElementalActor::init(AppearanceType* t, GameObject* obj) {
  appearanceClass = 0x70000000;
  field08 = 0;
  object = static_cast<ObjectStandIn*>(obj);  // the objects drawn are stand-ins until their classes come
  type = static_cast<ElementalTree*>(t);
  if (t != nullptr) t->addUsers(this);
  field08 = 0;
  paletteIndex = -1;
  currentFrame = -1;
  field9c = 0;
  shapeTop = shapeLeft = -15.0f;
  currentShapeBlock = 0;
  field44 = 0;
  time = 0;
  frameCount = 0;
  velocity = 0;
  field54 = 0;
  goalSet = 0;
  gesture = 0;
  oldGesture = 0;
  jumping = 0;
  jumpReady = 0;
  field80 = field7c = field78 = field74 = 0;
  field90 = field94 = field98 = 0;
  boundsSet = 0;
  frameRate = 15.0f;
  velocityScale = 1.0f;
  jumpPlays = 1;
  shapeHeight = shapeWidth = 30.0f;
  return 0;
}

void ElementalActor::destroy() {
  type->removeUsers(this);
  appearanceTypeList->removeAppearance(type);
}

// The frame's bounds grow to take it in, the first time only (boundsSet); the frame past the last is measured as
// the last. Scaled by the camera passed (not the eye, unlike Arm's).
int32_t ElementalActor::recalcBounds(Camera* camera) {
  if (camera == nullptr) return 0;
  const vector_2d pos = object->getScreenPos(camera->id - 1);
  const float x = pos.x;
  const float y = pos.y;
  upperLeftX = x;
  upperLeftY = y;
  lowerRightX = x;
  lowerRightY = y;
  const Shape* shape = currentShape();
  if (shape != nullptr && shape->frameList != nullptr && boundsSet == 0) {
    const uint8_t* frames = shape->frameList;
    int32_t frame = currentFrame;
    if (frame < 0) frame = 0;
    const int32_t count = VFX_shape_count(frames);
    if (count <= frame) frame = count - 1;
    const int32_t minxy = int32_t(VFX_shape_minxy(frames, frame));
    if (!(double(minxy >> 16) >= shapeLeft)) shapeLeft = float(minxy >> 16);
    if (!(double(int16_t(minxy)) >= shapeTop)) shapeTop = float(int16_t(minxy));
    const int32_t res = int32_t(VFX_shape_resolution(frames, frame));
    if (double(res >> 16) > shapeWidth) shapeWidth = float(res >> 16);
    if (double(int16_t(res)) > shapeHeight) shapeHeight = float(int16_t(res));
    boundsSet = 1;
  }
  const double scale = camera->cameraScale == 1 ? 0.5 : 1.0;
  // Each edge stored, the bottom compared as the FPU holds it, unrounded.
  const float left = float(scale * shapeLeft + x);
  upperLeftX = left;
  const float top = float(scale * shapeTop + y);
  upperLeftY = top;
  const float right = float(scale * shapeWidth + left);
  lowerRightX = right;
  const double bottom = scale * shapeHeight + top;
  lowerRightY = float(bottom);
  if (!(right >= 0.0f) || !(bottom >= 0.0)) return 0;
  if (!(double(int16_t(crt_ftol(std::floor(double(camera->width))))) >= left)) return 0;
  if (!(double(int16_t(crt_ftol(std::floor(double(camera->height))))) >= top)) return 0;
  return 1;
}

// The gesture's frame for the facing; the select brackets (by side) only when a frame was drawn.
int32_t ElementalActor::render(int32_t depth) {
  ObjectStandIn* obj = object;
  screenPos = obj->getScreenPos(eye->id - 1);
  const float angle = facingAngle();
  setCurrentShape(type->getGesture(gesture, angle, frameRate, field08));
  recalcBounds(eye);
  ElementList->openGroup(crt_ftol(double(depth) - screenPos.y), 1);
  if (events.drawTerrainGrid != 0) drawSelectBox(0xff);
  const Shape* shape = currentShape();
  if (shape == nullptr || shape->frameList == nullptr) return 0;
  uint8_t* table = nullptr;
  if (paletteIndex != -1 && paletteIndex >= 0)
    table = gamePalette->fadeTables + ((uint32_t(paletteIndex) + uint32_t(gamePalette->numBitmapHazeLevels) * 2) << 8);
  if (currentFrame < 0) currentFrame = 0;
  ElementList->add(new VFXElement(shape->frameList, screenPos.x, screenPos.y, currentFrame, 0, table, 1, 0));
  const int32_t selected = object->selected;
  if (selected == -1 || selected == 1) {
    recalcBounds(eye);
    drawBars();
  } else if (selected == 2) {
    recalcBounds(eye);
    ObjectStandIn* o = object;
    const int32_t side = o->getAlignment();
    if (side == -1) {
      drawSelectBrackets(0xfd);
    } else if (side == 0) {
      drawSelectBrackets(0xfe);
    } else if (side == 1) {
      drawSelectBrackets(o->getAlignment() == homeTeam->alignment ? 0xfc : 0xfb);
    }
  }
  return 0;
}

// A new goal starts its gesture from frame 0 (the time rescaled to the new rate); the frames step by the time
// passed, and wrap; a finished jump goes back to standing. Always 1.
int32_t ElementalActor::update() {
  const int32_t g = goal();
  int32_t playing = gesture;
  goalSet = 0;
  if (g != playing) {
    gesture = g;
    oldGesture = g;
    jumpReady = 0;
    playing = g;
    jumping = g == 2 ? 1 : 0;
    // Quirk (kept): a change of gesture clears the object's status when it isn't disabled.
    if (object->isDisabled() == 0) object->status = 0;
    currentFrame = 0;
    const ElementalGesture* rec = gestureRecord(g);
    const double r = std::fabs(rec != nullptr ? rec->frameRate : 0.0f);
    if (!x87Equal(r, frameRate) || !x87Equal(velocityScale, 1.0))
      time = float((double(frameRate) * time) / (double(velocityScale) * r));
  }
  const ElementalGesture* rec = gestureRecord(playing);
  frameRate = rec != nullptr ? rec->frameRate : 0.0f;
  if (!(frameRate >= 0.0)) frameRate = -frameRate;
  type->setGesture(playing, facingAngle(), frameRate);
  if (currentFrame == -1) {
    currentFrame = 0;
    return 1;
  }
  frameRate = float(double(velocityScale) * frameRate);
  const double t = double(shell.frameLength) + time;
  time = float(t);
  const int32_t whole = crt_ftol(std::floor(t * frameRate));
  if (whole <= frameCount) return 1;
  const int32_t advanced = whole - frameCount;
  frameCount = whole;
  if (advanced == 0) return 1;
  const int32_t now = gesture;
  if (now == 2 && jumpPlays == 0) return 1;
  const int32_t frame = int32_t(uint32_t(currentFrame) + uint32_t(advanced));
  currentFrame = frame;
  const ElementalGesture* cur = gestureRecord(now);
  // FIX (A): past the table there are no frames to wrap through (the original divides by the word it reads there).
  if (cur == nullptr || cur->numFrames == 0) return 1;
  const uint32_t numFrames = cur->numFrames;
  if (frame < int32_t(numFrames)) return 1;
  currentFrame = int32_t(uint32_t(frame) % numFrames);
  if (now != 2) return 1;
  // The jump is over: standing asked for, and played from its first frame.
  setGestureGoal(0);
  const int32_t back = goal();
  gesture = back;
  oldGesture = back;
  jumping = 0;
  const ElementalGesture* next = gestureRecord(back);
  const double r = std::fabs(next != nullptr ? next->frameRate : 0.0f);
  if (!x87Equal(r, frameRate) || !x87Equal(velocityScale, 1.0))
    time = float((double(frameRate) * time) / (double(velocityScale) * r));
  currentFrame = 0;
  return 1;
}

// Refused while a goal waits for the next update, the jump before setJumpParameters, and a gesture outside the
// table. Quirk (kept): one past the last gesture is let through.
int32_t ElementalActor::setGestureGoal(int32_t g) {
  if (goalSet != 0) return int32_t(0xeadd0005);
  if (g == 2) {
    if (jumpReady == 0) return int32_t(0xeadd0006);
  } else if (g < 0) {
    return int32_t(0xeadd0003);
  }
  if (g > int32_t(type->numGestures)) return int32_t(0xeadd0003);
  setGoal(g);
  goalSet = 1;
  return 0;
}

// The time rescaled so the frame reached stays where it is at the new speed (not when it is the same).
void ElementalActor::setVelocityPercentage(float percentage) {
  if (!x87Equal(percentage, velocityScale))
    time = float((double(velocityScale) * time * frameRate) / (double(percentage) * frameRate));
  velocityScale = percentage;
}

// Quirk (kept): one past the last gesture is let through (FIX (A): read as none, 0).
float ElementalActor::getNumFramesInGesture(uint32_t g) {
  if (g > type->numGestures) return 0.0f;
  const ElementalGesture* rec = gestureRecord(int32_t(g));
  return rec != nullptr ? float(rec->numFrames) : 0.0f;
}

float ElementalActor::getVelocityOfGesture(uint32_t g) {
  if (g > type->numGestures) return 0.0f;
  const ElementalGesture* rec = gestureRecord(int32_t(g));
  return rec != nullptr ? rec->velocity : 0.0f;
}

// The jump asked for, at the speed that covers `distance` in its frames. Refused while jumping.
int32_t ElementalActor::setJumpParameters(float distance) {
  if (jumping != 0) return int32_t(0xeadd0007);
  setGoal(2);
  jumpReady = 1;
  const ElementalGesture* jump = gestureRecord(2);
  // FIX (A): a type with fewer than three gestures has no jump; the original reads past the table.
  if (jump != nullptr) velocity = float(double(distance) / (double(jump->numFrames) / jump->frameRate));
  return 0;
}

// The gesture's velocity while walking or standing; the jump's while jumping or about to.
float ElementalActor::getVelocityMagnitude() {
  if (jumping == 0 && jumpReady == 0) {
    const ElementalGesture* rec = gestureRecord(gesture);
    velocity = rec != nullptr ? rec->velocity : 0.0f;
  }
  return velocity;
}
