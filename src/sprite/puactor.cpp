// The original's L:\mcx\sprite\puactor.cpp: PUAppearanceType and PUAppearance (MC1-48). docs/appearance.md.
#include "sprite/puactor.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Camera/camera.h"
#include "Color/Color.h"
#include "Engine/ceglist.h"
#include "Engine/cepoly.h"
#include "Engine/elements.h"
#include "Lib/Heap.h"
#include "Object/objstandin.h"
#include "Object/team.h"
#include "Terrain/terrain.h"
#include "Vfx/vfx.h"
#include "crt/acos.h"
#include "gui/asystem.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "crt/ftol.h"
#include "gui/events.h"
#include "sprite/sprtmgr.h"
#include "sprite/vfxshape.h"

// MCX.EXE 2.99.7.2601 @ 0x006405c0 ?init@PUAppearanceType@@UAEJPAVFile@@KJ@Z (PUAppearanceType::init)
int32_t PUAppearanceType::init(PacketFile* file, uint32_t size, int32_t keepIt) {
  const int32_t result = loadIniFile(file, size);
  if (result != 0) return result;
  keep = keepIt;
  numShapes = uint32_t(spriteManager->getShapePackets(appearanceNum & 0xffffff));
  if (!shapes.make(spriteManager->dataHeap, numShapes * 4)) return -0x1525fff4;
  for (uint32_t i = 0; i < (numShapes & 0x3fffffff); ++i) shapes.words[i] = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00640640 ?removeShape@PUAppearanceType@@UAEXPAVShape@@@Z (PUAppearanceType::removeShape)
void PUAppearanceType::removeShape(Shape* shape) {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    if (shapes[i] == shape) shapes.set(i, nullptr);
  }
  for (AppearanceUser* u = usersHead; u != nullptr; u = u->next) {
    auto* a = static_cast<PUAppearance*>(u->appearance);
    if (a->currentShape == shape) a->currentShape = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00640690 ?loadIniFile@PUAppearanceType@@QAEJPAVFile@@K@Z (PUAppearanceType::loadIniFile)
// Main Info, then States: NumStates must be 6 (else -0x1525fff2), Scaled (0 when missing), and each State<n>'s
// State, NumFrames, FrameRate, BasePacketNumber, NumRotations. The table isn't cleared.
int32_t PUAppearanceType::loadIniFile(PacketFile* file, uint32_t size) {
  FitIniFile fit;
  int32_t result = fit.open(file, size, 50);
  if (result != 0) return result;
  result = fit.seekBlock("Main Info");
  if (result != 0) return result;
  states = static_cast<PUActorData*>(spriteManager->mallocDataRAM(0x78));
  if (states == nullptr) return -0x1525fff4;
  result = fit.seekBlock("States");
  if (result != 0) return result;
  uint8_t count = 0;
  result = fit.readIdUChar("NumStates", count);
  if (result != 0) return result;
  if (count != 6) return -0x1525fff2;
  if (fit.readIdUChar("Scaled", scaled) != 0) scaled = 0;
  for (int32_t i = 0; i < 6; ++i) {
    char name[20];
    std::snprintf(name, sizeof(name), "State%d", i);
    uint8_t value = 0;
    result = fit.seekBlock(name);
    if (result == 0) result = fit.readIdUChar("State", value);
    if (result != 0) return result;
    PUActorData& s = states[i];
    s.state = value;
    result = fit.readIdULong("NumFrames", s.numFrames);
    if (result == 0) result = fit.readIdFloat("FrameRate", s.frameRate);
    if (result == 0) result = fit.readIdULong("BasePacketNumber", s.basePacket);
    if (result == 0) result = fit.readIdUChar("NumRotations", s.numRotations);
    if (result != 0) return result;
  }
  fit.close();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006408b0 ?getShape@PUAppearanceType@@QAEPAVShape@@W4PUActorState@@JJAAM@Z (PUAppearanceType::getShape)
// Part `part`'s frame for `state` facing `rotation` degrees (a negative one taken as 360 more); zoomed out, a
// scaled type takes the frame NumRotations further on. Read when first asked for.
Shape* PUAppearanceType::getShape(int32_t state, int32_t rotation, int32_t part, float& frameRate) {
  PUActorData& d = states[state];
  if (d.numFrames == 0) return nullptr;
  if (double(rotation) < 0.0) rotation = crt_ftol(double(rotation) + 360.0);
  const uint32_t rotations = d.numRotations;
  frameRate = d.frameRate;
  const int32_t steps = int32_t(rotations * uint32_t(rotation));
  const int32_t frame = int16_t(crt_ftol(std::floor(double(steps) * (1.0 / 360.0))));
  int32_t packet = int32_t(d.basePacket);
  if (part > 0) packet += int32_t(rotations * uint32_t(part));
  packet += frame;
  float scale = 1.0f;
  if (eye != nullptr) scale = eye->cameraScale == 1 ? 0.5f : 1.0f;
  if (scale != 1.0f && scaled != 0) packet += int32_t(rotations);
  if (packet >= int32_t(numShapes)) return nullptr;
  // FIX (A): a packet before the table (a rotation of -360 or less) is none; the original reads the heap block's
  // header as a frame.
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

// MCX.EXE 2.99.7.2601 @ 0x00640a00 ?destroy@PUAppearanceType@@UAEXXZ (PUAppearanceType::destroy)
void PUAppearanceType::destroy() {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    spriteManager->clearOwnerAt(shapes.words[i]);
  }
  spriteManager->freeDataRAM(shapes.words);
  shapes.words = nullptr;
  shapes.forget();
  spriteManager->freeDataRAM(states);
  states = nullptr;
}

// ---- PUAppearance (MC1-48): docs/appearance.md, "PU appearances" ----

int32_t PUAppearance::init(AppearanceType* t, GameObject* obj) {
  appearanceClass = 0x70000000;
  field08 = 0;
  object = static_cast<ObjectStandIn*>(obj);  // the objects drawn are stand-ins until their classes come
  type = static_cast<PUAppearanceType*>(t);
  if (t != nullptr) t->addUsers(this);
  currentShape = nullptr;
  shapeTop = shapeLeft = -25.0f;
  field44 = 0;
  field08 = 0;
  field48 = 0;
  time = 0;
  frameCount = 0;
  state = 0;
  boundsSet = 0;
  facing = 0;
  currentFrame = -1;
  shapeHeight = shapeWidth = 50.0f;
  frameRate = 15.0f;
  return 0;
}

int32_t PUAppearance::staleIndex() const {
  // FIX (A): the original's +0x60 is its block's word; the port's object lives beside its block (docs/heaps.md,
  // "Objects in a heap"), so the word is read from there.
  const uint32_t block = AppearanceType::blockOf(this);
  if (block == 0) return -1;
  int32_t index;
  std::memcpy(&index, AppearanceTypeList::appearanceHeap->at(block + 0x60), 4);
  return index;
}

uint8_t* PUAppearance::recolorTable(int32_t index) {
  if (index == -1 || index < 0) return nullptr;
  // The table's offset as the original's 32-bit sum makes it (a large index wraps).
  const uint32_t offset = (uint32_t(index) + uint32_t(gamePalette->numBitmapHazeLevels) * 2) << 8;
  // FIX (A): an offset past the fade tables draws with none; the original reads past them there.
  if (offset >= gamePalette->numFadeTables * 0x100u) return nullptr;
  return gamePalette->fadeTables + offset;
}

int32_t PUAppearance::recalcBounds(Camera* camera) {
  if (camera == nullptr) return 0;
  ObjectStandIn* obj = object;
  const vector_2d pos = obj->getScreenPos(camera->id - 1);
  float x = pos.x;
  float y = pos.y;
  const double cameraScale = camera->cameraScale == 1 ? 0.5 : 1.0;
  if (obj->objectClass == 0x1e || obj->objectClass == 0x1f) {
    x = float(double(obj->drawOffsetX) * cameraScale + x);
    y = float(double(obj->drawOffsetY) * cameraScale + y);
  }
  upperLeftX = x;
  upperLeftY = y;
  lowerRightY = y;
  lowerRightX = x;
  if (currentShape != nullptr && currentShape->frameList != nullptr && boundsSet == 0) {
    const uint8_t* frames = currentShape->frameList;
    int32_t frame = currentFrame;
    if (frame < 0) frame = 0;
    // The step past the frames is pulled back, but this one is measured as it was (a quirk, as VFX's).
    const int32_t count = VFX_shape_count(frames);
    if (count <= frame) currentFrame = count - 1;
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

namespace {
// The object's facing in degrees from UnitX, the dot product summed z, y, x (as GVAppearance's camera drone's).
double facingDegrees(GameObject* obj) {
  const frame_of_ref f = obj->getFrame();
  const vector_3d& i = f.i;
  const double sum = (double(UnitX.z) * i.z + double(UnitX.y) * i.y) + double(UnitX.x) * i.x;
  // The x87's compares: NaN counts as below -1 (so -1), and a y of NaN as below 0.
  float dot = float(sum);
  if (!(sum >= -1.0)) dot = -1.0f;
  if (dot > 1.0) dot = 1.0f;
  double degrees = crt_acos(dot) * 57.2957795132;
  if (!(i.y >= 0.0)) degrees = -degrees;
  return degrees;
}
}  // namespace

int32_t PUAppearance::render(int32_t depth) {
  ObjectStandIn* obj = object;
  screenPos = obj->getScreenPos(eye->id - 1);
  const int32_t objectClass = obj->objectClass;
  const double scale = eye->cameraScale == 1 ? 0.5 : 1.0;
  if (objectClass == 0x1e || objectClass == 0x1f) {
    screenPos.x = float(double(obj->drawOffsetX) * scale + screenPos.x);
    screenPos.y = float(double(obj->drawOffsetY) * scale + screenPos.y);
  }
  // A vehicle's facing with its turret's angle; a turret's own; a gate keeps the last (0).
  if (objectClass == 3)
    facing = float(facingDegrees(obj) + obj->turretRotation);
  else if (objectClass == 0x1e)
    facing = obj->turretFacing;
  if (!(facing >= 0.0f)) facing = float(double(facing) + 360.0);

  // Turned in the state's steps (the facing rounded down to one).
  const int32_t st = state;
  const double rotations = double(int32_t(type->states[st].numRotations) + 1);
  const int32_t step = int16_t(crt_ftol(std::floor(rotations * facing * (1.0 / 360.0))));
  const double stepped = (360.0 / rotations) * step;
  facing = float(stepped);
  currentShape = type->getShape(st, crt_ftol(stepped), 0, frameRate);
  ElementList->openGroup(crt_ftol(double(depth) - screenPos.y), 0);
  if (events.drawTerrainGrid != 0) drawSelectBox(0xfd);

  if (currentShape != nullptr && currentShape->frameList != nullptr) {
    // The recolor table's index is a word nothing writes: what the heap block held (docs/appearance.md, "A
    // pop-up's tint").
    uint8_t* table = recolorTable(staleIndex());
    ElementList->add(
        new VFXElement(currentShape->frameList, screenPos.x, screenPos.y, currentFrame, 0, table, 1, 0));
  }

  const int32_t selected = object->selected;
  if (selected == -1 || selected == 1) {
    recalcBounds(eye);
    drawBars();
  } else {
    if (selected == 2) {
      recalcBounds(eye);
      obj = object;
      const int32_t side = obj->getAlignment();
      int32_t color = -1;
      if (side == -1)
        color = 0xfd;
      else if (side == 0)
        color = 0xfe;
      else if (side == 1)
        color = obj->getAlignment() == homeTeam->alignment ? 0xfc : 0xfb;
      if (color != -1) drawSelectBrackets(uint8_t(color));
    }
    if (object->getNumAttackers() > 0) {
      recalcBounds(eye);
      drawBars();
    }
  }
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

// The animation stepped by the time passed; at its last frame it stays there (0 returned), unlike GV's, which wraps.
int32_t PUAppearance::update() {
  if (currentFrame == -1) currentFrame = 0;
  // Never true in the game: nothing sets field08.
  if (field08 != 0 && object->isCaptured() && flashed == 0 && flashing == 0) {
    flashing = 1;
    flashTime = 3.0f;
  }
  const double t = double(shell.frameLength) + time;
  time = float(t);
  const int32_t whole = crt_ftol(std::floor(t * frameRate));
  if (whole > frameCount) {
    const int32_t advanced = whole - frameCount;
    frameCount = whole;
    if (advanced != 0) {
      const uint32_t frame = uint32_t(currentFrame) + uint32_t(advanced);
      currentFrame = int32_t(frame);
      const uint32_t frames = type->states[state].numFrames;
      if (frame >= frames) {
        currentFrame = int32_t(frames - 1);
        return 0;
      }
    }
  }
  return 1;
}

void PUAppearance::destroy() {
  type->removeUsers(this);
  appearanceTypeList->removeAppearance(type);
}

int32_t PUAppearance::stateExists(int32_t s) {
  if (s < 6 && s >= 0) return int32_t(type->states[s].numFrames);
  return 0;
}

void PUAppearance::setTypeId(int32_t s) {
  if (stateExists(s) != 0) state = s;
}

// Destroyed: 5 when shut, else 4.
void PUAppearance::setDestroyed() { state = 5 - (state != 0); }

// Open (combat not 0) or close: shut 0, opening 1, open 2, closing 3, each moving on at its animation's last frame.
// Opened mid-close, it opens from the frame matching how far it had closed. Returns the state.
int32_t PUAppearance::setCombatMode(int32_t combat) {
  const int32_t openingLast = int32_t(type->states[1].numFrames) - 1;
  const int32_t closingLast = int32_t(type->states[3].numFrames) - 1;
  if (state == 1 || state == 3) {
    if (state == 3 && currentFrame == closingLast) state = 0, currentFrame = -1;
    if (state == 1 && currentFrame == openingLast) state = 2, currentFrame = -1;
  }
  if (combat != 0) {
    if (state == 0) state = 1;
    if (state == 1 && currentFrame == openingLast) state = 2, currentFrame = -1;
    if (state == 3) {
      // The frame taken as unsigned (-1 as 4294967295) and the opening's frame count too, as 64-bit integers.
      const double done = double(uint32_t(currentFrame)) / double(closingLast);
      currentFrame = crt_ftol((1.0 - done) * double(type->states[1].numFrames));
      state = 1;
      return 1;
    }
  } else {
    if (state == 2) state = 3;
    if (state == 3 && currentFrame == closingLast) state = 0, currentFrame = -1;
  }
  return state;
}

// The bar over a gate or a turret: its share of health left (a turret's only while +0xe4 is set; a mover's
// effectiveness, while its +0x148 is 0 or more and no more than +0x144), green, yellow or red.
void PUAppearance::drawBars() {
  const double zoom = eye->cameraScale == 1 ? 0.5 : 1.0;
  const double gap = zoom * 6.0;
  const float width = float(zoom * 38.0);
  const float height = float(zoom * 4.0);
  const float barY = float((double(upperLeftY) - gap) - height);
  const float barX = float(std::floor(double(screenPos.x) - double(width) * 0.5));
  ObjectStandIn* obj = object;
  if (obj->objectClass == 0x1e && obj->fieldE4 == 0) return;
  const int32_t objectClass = obj->objectClass;
  // FIX (A): a class none of these is (no PU object's) leaves the share the stack's bytes; here 0.
  double share = 0;
  if (objectClass == 2 || objectClass == 3 || objectClass == 4 || objectClass == 8) {
    if (obj == nullptr) return;
    if (!(obj->field148 >= 0.0f)) return;
    if (obj->field148 > obj->field144) return;
    share = obj->getTotalEffectiveness();
  } else if (objectClass == 0x1e || objectClass == 0x1f) {
    int32_t damage = crt_ftol(obj->getDamage());
    const int32_t full = obj->standInType()->damageLevel;
    if (damage > full) damage = full;
    share = 1.0 - double(damage) / full;
  }
  uint32_t color;
  if (share >= 0.5)
    color = 0xb;
  else if (share > 0.2)
    color = 0xf2;
  else
    color = 0xef;
  const double product = share * width;
  float fill = float(product);
  if (!(product >= 1.0) && share > 0.001) fill = 1.0f;
  ElementList->openGroup(-50000, 1);
  PolyElementData data{};  // FIX (A): the fields the original leaves as stack bytes cleared (the draw reads none)
  data.statusBar = 1;
  data.statusBarColor = color;
  data.vertices[0].vx = uint32_t(crt_ftol(double(barX) - 1.0));
  data.vertices[0].vy = uint32_t(crt_ftol(double(barY) - 1.0));
  data.vertices[1].vx = uint32_t(crt_ftol(double(barX) + width + 1.0));
  data.vertices[1].vy = uint32_t(crt_ftol(double(barY) + height + 1.0));
  data.statusBarFill = crt_ftol(fill);
  if (data.statusBarFill > 0) ElementList->add(new PolygonElement(&data, -50000));
}
