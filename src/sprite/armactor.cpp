// The original's L:\mcx\sprite\armactor.cpp: ArmAppearanceType and ArmAppearance (MC1-48). docs/appearance.md.
#include "sprite/armactor.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Camera/camera.h"
#include "Color/Color.h"
#include "Engine/ceglist.h"
#include "Engine/elements.h"
#include "Object/objstandin.h"
#include "Object/objtype.h"
#include "Vfx/vfx.h"
#include "crt/acos.h"
#include "gui/asystem.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "crt/ftol.h"
#include "gui/events.h"
#include "sprite/sprtmgr.h"
#include "sprite/vfxshape.h"

// MCX.EXE 2.99.7.2601 @ 0x006392e0 ?init@ArmAppearanceType@@UAEJPAVFile@@KJ@Z (ArmAppearanceType::init)
// The FIT file, a cleared table for each frame of its shape packet; a type to keep has every frame read now.
int32_t ArmAppearanceType::init(PacketFile* file, uint32_t size, int32_t keepIt) {
  const int32_t result = loadIniFile(file, size);
  if (result != 0) return result;
  numShapes = uint32_t(spriteManager->getShapePackets(appearanceNum & 0xffffff));
  if (!shapes.make(spriteManager->dataHeap, numShapes * 4)) return -0x1525ffea;
  for (uint32_t i = 0; i < (numShapes & 0x3fffffff); ++i) shapes.words[i] = 0;
  keep = keepIt;
  if (keepIt != 0) preloadGestures();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00639370 ?removeShape@ArmAppearanceType@@UAEXPAVShape@@@Z (ArmAppearanceType::removeShape)
void ArmAppearanceType::removeShape(Shape* shape) {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    if (shapes[i] == shape) shapes.set(i, nullptr);
  }
  for (AppearanceUser* u = usersHead; u != nullptr; u = u->next) {
    auto* a = static_cast<ArmAppearance*>(u->appearance);
    if (a->currentShape == shape) a->currentShape = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006393c0 ?preloadGestures@ArmAppearanceType@@QAEXXZ (ArmAppearanceType::preloadGestures)
// Every frame read, stamped turn 0.
void ArmAppearanceType::preloadGestures() {
  for (int32_t i = 0; i < int32_t(numShapes); ++i)
    shapes.set(i, spriteManager->getShapeData(appearanceNum & 0xffffff, uint32_t(i), 0, this, 0));
}

// MCX.EXE 2.99.7.2601 @ 0x00639400 ?loadIniFile@ArmAppearanceType@@QAEJPAVFile@@K@Z (ArmAppearanceType::loadIniFile)
// The State block's NumFrames, FrameRate, BasePacketNumber, NumRotations, Symmetrical, and CheckForHeader (1 when
// missing).
int32_t ArmAppearanceType::loadIniFile(PacketFile* file, uint32_t size) {
  FitIniFile fit;
  int32_t result = fit.open(file, size, 50);
  if (result != 0) return result;
  data = static_cast<ArmActorData*>(spriteManager->mallocDataRAM(0x14));
  if (data == nullptr) return -0x1525ffea;
  result = fit.seekBlock("State");
  if (result == 0) result = fit.readIdULong("NumFrames", data->numFrames);
  if (result == 0) result = fit.readIdFloat("FrameRate", data->frameRate);
  if (result == 0) result = fit.readIdULong("BasePacketNumber", data->basePacket);
  if (result == 0) result = fit.readIdUChar("NumRotations", data->numRotations);
  if (result == 0) result = fit.readIdULong("Symmetrical", data->symmetrical);
  if (result != 0) return result;
  if (fit.readIdUChar("CheckForHeader", checkForHeader) != 0) checkForHeader = 1;
  fit.close();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006395a0 ?getShape@ArmAppearanceType@@QAEPAVShape@@JJAAMAAH@Z (ArmAppearanceType::getShape)
// The frame facing `rotation` degrees (brought into -180..180): NumRotations + 1 steps of the circle. A
// symmetrical arm draws a negative rotation as the positive one mirrored (`flip` set to 1, never cleared here);
// another adds 360, and stops at frame 31 past 180.
Shape* ArmAppearanceType::getShape(int32_t rotation, int32_t, float& frameRate, int32_t& flip) {
  ArmActorData& d = *data;
  if (d.numFrames == 0) return nullptr;
  if (double(rotation) > 180.0) {
    rotation = crt_ftol(double(rotation) - 180.0 - 180.0);
  } else if (double(rotation) < -180.0) {
    rotation = crt_ftol(double(rotation) + 180.0 + 180.0);
  }
  const bool symmetrical = d.symmetrical != 0;
  if (double(rotation) < 0.0 && symmetrical) {
    rotation = -rotation;
    flip = 1;
  } else if (double(rotation) < 0.0 && !symmetrical) {
    rotation = crt_ftol(double(rotation) + 360.0);
  }
  frameRate = d.frameRate;
  const int32_t steps = int32_t((uint32_t(d.numRotations) + 1) * uint32_t(rotation));
  int32_t frame = int16_t(crt_ftol(std::floor(double(steps) * (1.0 / 360.0))));
  if (frame >= 32 && double(rotation) > 180.0 && !symmetrical) frame = 31;
  float scale = 1.0f;
  if (eye != nullptr) scale = eye->cameraScale == 1 ? 0.5f : 1.0f;
  const int32_t packet = int32_t(d.basePacket) + frame;
  if (packet >= int32_t(numShapes)) return nullptr;
  // FIX (A): a packet before the table is none; the original reads the heap block's header as a frame.
  if (packet < 0) return nullptr;
  Shape* shape = shapes[packet];
  if (shape != nullptr) {
    shape->lastTurnUsed = uint32_t(events.turn);
    return shape;
  }
  dynamicFrameTiming = 0;
  shape = spriteManager->getShapeData(appearanceNum & 0xffffff, uint32_t(packet), events.turn, this,
                                      scale != 1.0f ? 1 : 0);
  shapes.set(packet, shape);
  return shape;
}

// MCX.EXE 2.99.7.2601 @ 0x00639760 ?destroy@ArmAppearanceType@@UAEXXZ (ArmAppearanceType::destroy)
void ArmAppearanceType::destroy() {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    spriteManager->clearOwnerAt(shapes.words[i]);
  }
  spriteManager->freeDataRAM(shapes.words);
  shapes.words = nullptr;
  shapes.forget();
  spriteManager->freeDataRAM(data);
  data = nullptr;
}

// ---- ArmAppearance (MC1-48): docs/appearance.md, "Arm appearances" ----

int32_t ArmAppearance::init(AppearanceType* t, GameObject* obj) {
  appearanceClass = 0x70000000;
  field08 = 0;
  object = static_cast<ObjectStandIn*>(obj);  // the objects drawn are stand-ins until their classes come
  type = static_cast<ArmAppearanceType*>(t);
  if (t != nullptr) t->addUsers(this);
  currentShape = nullptr;
  currentFrame = -1;
  paletteIndex = -1;
  field48 = 0;
  shapeTop = shapeLeft = -15.0f;
  field08 = 0;
  field50 = 0;
  time = 0;
  frameCount = 0;
  flip = 0;
  boundsSet = 0;
  rotation = 0;
  shapeHeight = shapeWidth = 15.0f;
  return 0;
}

// The frame's bounds grow to take it in, every call (unlike PU's, not only the first); the frame past the last is
// measured as the last.
int32_t ArmAppearance::recalcBounds(Camera* camera) {
  if (camera == nullptr) return 0;
  const vector_2d pos = object->getScreenPos(camera->id - 1);
  const float x = pos.x;
  const float y = pos.y;
  upperLeftX = x;
  upperLeftY = y;
  lowerRightY = y;
  lowerRightX = x;
  if (currentShape != nullptr && currentShape->frameList != nullptr) {
    const uint8_t* frames = currentShape->frameList;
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
  const double scale = eye->cameraScale == 1 ? 0.5 : 1.0;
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

int32_t ArmAppearance::render(int32_t depth) {
  if (object->selected != 0) {
    recalcBounds(eye);
    drawSelectBox(0xfd);
  }
  ObjectStandIn* obj = object;
  screenPos = obj->getScreenPos(eye->id - 1);
  // The facing's angle from UnitX, the dot product summed z, x, y (as the code has it).
  const frame_of_ref f = obj->getFrame();
  const vector_3d& i = f.i;
  const double sum = (double(UnitX.z) * i.z + double(UnitX.x) * i.x) + double(UnitX.y) * i.y;
  // The x87's compares: the sum unrounded below -1 (or NaN) gives -1; the stored float above 1 gives 1.
  float dot = float(sum);
  if (!(sum >= -1.0)) dot = -1.0f;
  if (dot > 1.0) dot = 1.0f;
  double degrees = crt_acos(dot) * 57.2957795132;
  if (!(i.y >= 0.0)) degrees = -degrees;
  rotation = float(degrees);
  currentShape = type->getShape(crt_ftol(degrees), 0, frameRate, flip);
  if (events.drawTerrainGrid != 0) drawSelectBox(0xfd);

  // The recolor table: none, as init's -1 is never changed.
  uint8_t* table = nullptr;
  if (paletteIndex != -1 && paletteIndex >= 0)
    table = gamePalette->fadeTables + ((uint32_t(paletteIndex) + uint32_t(gamePalette->numBitmapHazeLevels) * 2) << 8);
  ElementList->openGroup(crt_ftol(double(depth) - screenPos.y), 1);
  if (currentShape != nullptr && currentShape->frameList != nullptr) {
    auto* e = new VFXElement(currentShape->frameList, screenPos.x, screenPos.y, currentFrame, flip, table, 0, 0);
    std::strcpy(e->name, "armweap");
    // (getObjectType's number: a bullet's or projectile laser's own type; a mover's stand-in's, until the movers)
    auto* standIn = dynamic_cast<ObjectStandIn*>(owner);
    ObjectType* ownerType = owner != nullptr && standIn == nullptr ? owner->getObjectType() : nullptr;
    // FIX (A): an owner with no type (a bare init() leaves one; never in play) as no owner: the original reads its
    // number through the null type.
    if (owner == nullptr || (standIn == nullptr && ownerType == nullptr)) {
      std::strcpy(e->type, "unknown");
    } else {
      // The owner's type number. FIX (A): only the element's 8 bytes; a number of 8 or more characters (no object
      // type has one) runs past the element in the original.
      const int32_t typeNum = standIn != nullptr ? standIn->standInType()->objectTypeNum : ownerType->objTypeNum;
      char number[16];
      std::snprintf(number, sizeof(number), "%i", typeNum);
      std::memcpy(e->type, number, sizeof(e->type));
    }
    ElementList->add(e);
  }
  return 0;
}

// The animation stepped by the time passed; at its last frame it stays there (0 returned).
int32_t ArmAppearance::update() {
  if (currentFrame == -1) currentFrame = 0;
  const ArmActorData* d = type->data;
  frameRate = d->frameRate;
  const double t = double(shell.frameLength) + time;
  time = float(t);
  const int32_t whole = crt_ftol(std::floor(t * frameRate));
  if (whole > frameCount) {
    const int32_t advanced = whole - frameCount;
    frameCount = whole;
    if (advanced != 0) {
      const uint32_t frame = uint32_t(currentFrame) + uint32_t(advanced);
      currentFrame = int32_t(frame);
      if (frame >= d->numFrames) {
        currentFrame = int32_t(d->numFrames - 1);
        return 0;
      }
    }
  }
  return 1;
}

void ArmAppearance::destroy() {
  type->removeUsers(this);
  appearanceTypeList->removeAppearance(type);
}
