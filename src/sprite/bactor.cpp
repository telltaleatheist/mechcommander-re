// The original's L:\mcx\sprite\Bactor.cpp: VFXBuildingAppearanceType and VFXBuildingAppearance (docs/appearance.md).
// docs/appearance.md.
#include "sprite/bactor.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Camera/camera.h"
#include "Engine/ceglist.h"
#include "Engine/cepoly.h"
#include "Engine/elements.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "Object/objstandin.h"
#include "Object/team.h"
#include "Terrain/terrain.h"
#include "Vfx/vfx.h"
#include "crt/ftol.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "sprite/sprtmgr.h"
#include "sprite/vfxshape.h"

// MCX.EXE 2.99.7.2601 @ 0x00639d50 ?init@VFXBuildingAppearanceType@@UAEJPAVFile@@KJ@Z (VFXBuildingAppearanceType::init)
int32_t VFXBuildingAppearanceType::init(PacketFile* file, uint32_t size, int32_t keepIt) {
  const int32_t result = loadIniFile(file, size);
  if (result != 0) return result;
  keep = keepIt;
  numShapes = uint32_t(spriteManager->getShapePackets(appearanceNum & 0xffffff));
  if (!shapes.make(spriteManager->dataHeap, numShapes * 4)) return -0x4152fffe;
  for (uint32_t i = 0; i < (numShapes & 0x3fffffff); ++i) shapes.words[i] = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00639dd0 ?removeShape@VFXBuildingAppearanceType@@UAEXPAVShape@@@Z (VFXBuildingAppearanceType::removeShape)
void VFXBuildingAppearanceType::removeShape(Shape* shape) {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    if (shapes[i] == shape) shapes.set(i, nullptr);
  }
  for (AppearanceUser* u = usersHead; u != nullptr; u = u->next) {
    auto* a = static_cast<VFXBuildingAppearance*>(u->appearance);
    if (a->currentShape == shape) a->currentShape = nullptr;
    if (a->tileShape == shape) a->tileShape = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00639e20 ?loadIniFile@VFXBuildingAppearanceType@@QAEJPAVFile@@K@Z (VFXBuildingAppearanceType::loadIniFile)
// Main Info's NumFrames; AnimationInfo's NumAnimStates and each AnimState<n>'s numFrames and frameRate (none
// when the block is missing).
int32_t VFXBuildingAppearanceType::loadIniFile(PacketFile* file, uint32_t size) {
  FitIniFile fit;
  int32_t result = fit.open(file, size, 50);
  if (result != 0) return result;
  result = fit.seekBlock("Main Info");
  if (result == 0) result = fit.readIdULong("NumFrames", numFrames);
  if (result != 0) return result;
  if (fit.seekBlock("AnimationInfo") == 0) {
    result = fit.readIdULong("NumAnimStates", numAnimStates);
    if (result != 0) return result;
    const uint32_t count = numAnimStates;
    animStates = static_cast<BuildingAnimData*>(spriteManager->mallocDataRAM(count * 8));
    if (animStates == nullptr) return -0x4152ffff;
    for (int32_t i = 0; i < int32_t(count); ++i) {
      char name[20];
      std::snprintf(name, sizeof(name), "AnimState%d", i);
      result = fit.seekBlock(name);
      if (result == 0) result = fit.readIdULong("numFrames", animStates[i].numFrames);
      if (result == 0) result = fit.readIdFloat("frameRate", animStates[i].frameRate);
      if (result != 0) return result;
    }
  } else {
    numAnimStates = 0;
    animStates = nullptr;
  }
  fit.close();
  return 0;
}

// A packet's frame, read when first asked for (getShape and getTileShape's common end).
Shape* VFXBuildingAppearanceType::frameAt(uint32_t packet) {
  Shape* shape = shapes[int32_t(packet)];
  if (shape != nullptr) {
    shape->lastTurnUsed = uint32_t(events.turn);
    return shape;
  }
  dynamicFrameTiming = 0;
  shape = spriteManager->getShapeData(appearanceNum & 0xffffff, packet, events.turn, this, 0);
  shapes.set(int32_t(packet), shape);
  return shape;
}

// MCX.EXE 2.99.7.2601 @ 0x00639fc0 ?getShape@VFXBuildingAppearanceType@@QAEPAVShape@@K@Z (VFXBuildingAppearanceType::getShape)
// Frame `frame` of the building itself: packet 12 on (the first 12 are its tile frames).
Shape* VFXBuildingAppearanceType::getShape(uint32_t frame) {
  const uint32_t packet = frame + 0xc;
  if (numShapes <= packet) return nullptr;
  return frameAt(packet);
}

// MCX.EXE 2.99.7.2601 @ 0x0063a030 ?getTileShape@VFXBuildingAppearanceType@@QAEPAVShape@@K@Z (VFXBuildingAppearanceType::getTileShape)
// Tile frame `tile` (0 to 9).
Shape* VFXBuildingAppearanceType::getTileShape(uint32_t tile) {
  if (tile > 9) return nullptr;
  if (numShapes <= tile) return nullptr;
  return frameAt(tile);
}

// MCX.EXE 2.99.7.2601 @ 0x0063a0b0 ?destroy@VFXBuildingAppearanceType@@UAEXXZ (VFXBuildingAppearanceType::destroy)
// Quirk (kept): the animation states' block stays taken.
void VFXBuildingAppearanceType::destroy() {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    spriteManager->clearOwnerAt(shapes.words[i]);
  }
  spriteManager->freeDataRAM(shapes.words);
  shapes.words = nullptr;
  shapes.forget();
}

// ---------------------------------------------------------------------------------------------------------------
// VFXBuildingAppearance

int32_t VFXBuildingAppearance::init(AppearanceType* t, GameObject* obj) {
  table = nullptr;
  damageSet = 0;
  damageFrame = 0;
  boundsSet = 0;
  field94 = -1;
  VFXAppearance::init(t, obj);
  buildingType = static_cast<VFXBuildingAppearanceType*>(t);
  return 0;
}

uint32_t VFXBuildingAppearance::tile() const {
  // FIX (A): the original's +0x88 is its block's word; the port's object lives beside its block (docs/heaps.md,
  // "Objects in a heap"), so the word is kept there.
  const uint32_t block = AppearanceType::blockOf(this);
  if (block == 0) return tileWord;
  uint32_t word;
  std::memcpy(&word, AppearanceTypeList::appearanceHeap->at(block + 0x88), 4);
  return word;
}

void VFXBuildingAppearance::setTile(uint32_t t) {
  const uint32_t block = AppearanceType::blockOf(this);
  if (block == 0) {
    tileWord = t;
    return;
  }
  std::memcpy(AppearanceTypeList::appearanceHeap->at(block + 0x88), &t, 4);
}

// A captured building's select box starts flashing (once). Always 1.
int32_t VFXBuildingAppearance::update() {
  if (field08 != 0 && object->isCaptured() && flashed == 0 && flashing == 0) {
    flashing = 1;
    flashTime = 3.0f;
  }
  return 1;
}

// The damage's low 4 bits pick the frame (the last when past it); the tile, when 10 or more, becomes 0.
void VFXBuildingAppearance::setDamageLvl(uint32_t damage) {
  damageSet = 1;
  damageFrame = damage & 0xf;
  if (damageFrame != 0 && damageFrame >= buildingType->numFrames) damageFrame = buildingType->numFrames - 1;
  if (tile() >= 10) setTile(0);
}

// The damage frame's size (and, when it has one, the tile's), then the bounds on the eye's screen: the stored
// bounds are the damage frame's, the test for being on screen uses both frames'. 1 when on it (else 0, or the last
// frame's packed size, as VFXAppearance's). The camera passed isn't read.
int32_t VFXBuildingAppearance::recalcBounds(Camera* /*camera*/) {
  int32_t result = 0;
  float tileLeft = shapeLeft, tileTop = shapeTop, tileWidth = shapeWidth, tileHeight = shapeHeight;
  if (currentShape != nullptr && currentShape->frameList != nullptr) {
    uint32_t minxy = VFX_shape_minxy(currentShape->frameList, 0);
    shapeLeft = float(int32_t(minxy) >> 16);
    shapeTop = float(int16_t(minxy));
    uint32_t res = VFX_shape_resolution(currentShape->frameList, 0);
    result = int32_t(res);
    shapeWidth = float(int32_t(res) >> 16);
    shapeHeight = float(int16_t(res));
    if (tileShape != nullptr && tileShape->frameList != nullptr) {
      minxy = VFX_shape_minxy(tileShape->frameList, 0);
      tileLeft = float(int32_t(minxy) >> 16);
      tileTop = float(int16_t(minxy));
      res = VFX_shape_resolution(tileShape->frameList, 0);
      result = int32_t(res);
      tileWidth = float(int32_t(res) >> 16);
      tileHeight = float(int16_t(res));
    }
    boundsSet = 1;
  }
  if (eye == nullptr) return result;
  ObjectStandIn* obj = object;
  ObjectStandIn* building = obj->objectClass == 0x10 ? obj : nullptr;
  const float scale = eye->cameraScale == 1 ? 0.5f : 1.0f;
  const vector_2d pos = obj->getScreenPos(0);
  double x = pos.x;
  float y = pos.y;
  if (building != nullptr) {
    x = double(building->drawOffsetX) * scale + x;
    y = float(double(building->drawOffsetY) * scale + y);
  }
  // The left edge stays unrounded for the right's sum, the top rounded (as the original's FPU stack has them).
  const double left = double(scale) * shapeLeft + x;
  upperLeftX = float(left);
  const float top = float(double(scale) * shapeTop + y);
  upperLeftY = top;
  lowerRightX = float(double(scale) * shapeWidth + left);
  lowerRightY = float(double(scale) * shapeHeight + top);
  // Both frames together: the least corner, the greatest size.
  const float minLeft = tileLeft < shapeLeft ? tileLeft : shapeLeft;
  const float minTop = tileTop < shapeTop ? tileTop : shapeTop;
  const float maxWidth = tileWidth > shapeWidth ? tileWidth : shapeWidth;
  const float maxHeight = tileHeight > shapeHeight ? tileHeight : shapeHeight;
  const float l = float(double(minLeft) * scale + x);
  const float t = float(double(minTop) * scale + y);
  const double r = double(maxWidth) * scale + l;
  const float b = float(double(maxHeight) * scale + t);
  if (r < 0.0 || b < 0.0f) return result;
  if (float(int16_t(crt_ftol(std::floor(double(eye->width))))) < l) return result;
  if (float(int16_t(crt_ftol(std::floor(double(eye->height))))) < t) return result;
  return 1;
}

// Never called; preserved. The collision box: the frame's (as last drawn, its numbered frame clamped) from the
// building's draw offset, unscaled.
void VFXBuildingAppearance::calcCollideBounds() {
  float offsetX = 0, offsetY = 0;
  ObjectStandIn* obj = object;
  if (obj->objectClass == 0x10 && obj != nullptr) {
    offsetX = float(obj->drawOffsetX);
    offsetY = float(obj->drawOffsetY);
  }
  upperLeftX = offsetX;
  upperLeftY = offsetY;
  lowerRightY = offsetY;
  lowerRightX = offsetX;
  if (currentShape == nullptr || currentShape->frameList == nullptr) return;
  int32_t frame = currentFrame;
  const int32_t count = VFX_shape_count(currentShape->frameList);
  if (frame == -1) frame = 0;
  if (count <= frame) frame = count - 1;
  const uint32_t minxy = VFX_shape_minxy(currentShape->frameList, frame);
  upperLeftX = float(double(int32_t(minxy) >> 16) + offsetX);
  upperLeftY = float(double(int16_t(minxy)) + offsetY);
  const uint32_t res = VFX_shape_resolution(currentShape->frameList, frame);
  lowerRightX = float(double(int32_t(res) >> 16) + upperLeftX);
  lowerRightY = float(double(int16_t(res)) + upperLeftY);
}

// The tile frame under all else (group 20000000), then the damage frame at the building's depth. Zoomed out, each
// draws its frame 1 (the half-size picture). Then the bars, the selection and a captured building's flashing box.
int32_t VFXBuildingAppearance::render(int32_t /*depth*/) {
  const int32_t camera = eye->id - 1;
  ObjectStandIn* building = nullptr;
  if (object->objectClass == 0x10 && object != nullptr) {
    building = object;
    screenPos = object->getScreenPos(camera);
  }
  Shape* shape = buildingType->getShape(damageFrame);
  currentShape = shape;
  Shape* tileFrame = buildingType->getTileShape(tile());
  tileShape = tileFrame;
  const float scale = eye->cameraScale == 1 ? 0.5f : 1.0f;
  ElementList->openGroup(20000000, 1);
  if (tileFrame != nullptr && tileFrame->frameList != nullptr) {
    const int32_t full = scale == 1.0f ? 1 : 0;
    auto* e = new VFXElement(tileFrame->frameList, screenPos.x, screenPos.y, full ? 0 : 1, 0, table, 1, 0);
    std::strcpy(e->name, full ? "bactor1" : "bactor2");
    ElementList->add(e);
  }
  if (building != nullptr) {
    screenPos.x = float(double(building->drawOffsetX) * scale + screenPos.x);
    screenPos.y = float(double(building->drawOffsetY) * scale + screenPos.y);
  }
  if (shape != nullptr && shape->frameList != nullptr) {
    const float y = screenPos.y;
    if (field94 != -1) {
      // A script's setanimation has set it (MC1-66).
      const int32_t count = VFX_shape_count(shape->frameList);
      if (count <= currentFrame) currentFrame = count - 1;
      ElementList->openGroup(crt_ftol(-double(y)), 1);
      auto* e = new VFXElement(shape->frameList, screenPos.x, y, currentFrame, 0, table, 1, 0);
      std::strcpy(e->name, "bactor3");
      ElementList->add(e);
    } else {
      ElementList->openGroup(crt_ftol(-double(y)), 1);
      const int32_t full = scale == 1.0f ? 1 : 0;
      auto* e = new VFXElement(shape->frameList, screenPos.x, y, full ? 0 : 1, 0, table, 1, 0);
      std::strcpy(e->name, full ? "bactor4" : "bactor5");
      ElementList->add(e);
    }
  }
  if (object->selected == 1 || object->getNumAttackers() > 0) drawBars();
  ObjectStandIn* obj = object;
  if (obj != nullptr && obj->selected != 0) {
    const int32_t home = homeTeam->alignment;
    if (obj->getAlignment() != home && obj->getAlignment() != 0 && uint8_t(obj->status) != 2) {
      recalcBounds(eye);
      drawSelectBrackets(0xcf);
    } else {
      recalcBounds(eye);
      drawSelectBox(0xe1);
    }
  }
  if (events.drawTerrainGrid != 0) drawSelectBox(0xe1);
  if (flashing != 0) {
    if (flashTime > 0.0f) {
      flashTime = float(double(flashTime) - shell.frameLength);
      drawSelectBox(0xfc);
      return 0;
    }
    flashed = 1;
  }
  return 0;
}

// Only the type's user is let go: the type isn't removed from the list (VFXAppearance's destroy, run next by the
// destructor, does that).
void VFXBuildingAppearance::destroy() { type->removeUsers(this); }

// VFXAppearance's health bar, for any object (no class test), the box from the building type's Bounds.
void VFXBuildingAppearance::drawBars() {
  double left, top;
  float right;
  AppearanceType* t = getAppearanceType();
  if (t == nullptr || (t->upperLeftX == 0 && t->upperLeftY == 0 && t->lowerRightX == 0 && t->lowerRightY == 0)) {
    left = upperLeftX;
    top = upperLeftY;
    right = lowerRightX;
  } else {
    const int32_t shift = eye->cameraScale == 1 ? 1 : 0;
    left = double(t->upperLeftX >> shift) + screenPos.x;
    top = double(t->upperLeftY >> shift) + screenPos.y;
    right = float(double(t->lowerRightX >> shift) + screenPos.x);
  }
  const double zoom = eye->cameraScale == 1 ? 0.5 : 1.0;
  const double gap = zoom * 5.0;
  const float width = float(zoom * 38.0);
  const float height = float(zoom * 4.0);
  const float barY = float((((top - gap) - height) - gap) - height);
  const float barX = float((left + (double(right) - left) * 0.5) - double(width) * 0.5);
  ObjectStandIn* obj = object;
  if (obj == nullptr) return;
  ElementList->openGroup(-50000, 1);
  PolyElementData data{};  // FIX (A): the fields the original leaves as stack bytes cleared (the draw reads none)
  data.statusBar = 1;
  data.statusBarColor = 0x101;
  data.vertices[0].vx = uint32_t(crt_ftol(double(barX) - 1.0));
  data.vertices[0].vy = uint32_t(crt_ftol(double(barY) - 1.0));
  data.vertices[1].vx = uint32_t(crt_ftol(double(barX) + width + 1.0));
  data.vertices[1].vy = uint32_t(crt_ftol(double(barY) + height + 1.0));
  const float full = float(obj->standInType()->damageLevel);
  float health = float(double(full) - obj->getDamage());
  if (health < 0.0f) health = 0.0f;
  const double quotient = double(health) / obj->standInType()->damageLevel;
  const float ratio = float(quotient);
  double fill = quotient * width;
  if (fill < 1.0 && ratio > 0.001) fill = 1.0;
  data.statusBarFill = crt_ftol(fill);
  if (data.statusBarFill > 0) ElementList->add(new PolygonElement(&data, -50000));
}
