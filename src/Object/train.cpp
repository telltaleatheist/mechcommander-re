// The original's L:\mcx\Object\train.cpp: the trains, their cars and the cars' type. docs/trains.md.
#include "Object/train.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Camera/camlist.h"
#include "Engine/bitflag.h"
#include "Engine/ceglist.h"
#include "Engine/elements.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Object/artlry.h"
#include "Object/collsn.h"
#include "Object/explode.h"
#include "Object/objque.h"
#include "Object/team.h"
#include "Object/wchunk.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "Vfx/vfx.h"
#include "ai/move.h"
#include "crt/acos.h"
#include "fixes/fixes.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "main.h"
#include "sprite/gvactor.h"
#include "mission/scenario.h"

TrainHooks trainHooks;
float carOffset = 84.0f;
TrainManager* trainManager = nullptr;

namespace {

int32_t multiplayer() { return weaponChunkHooks.isMultiplayer != nullptr && weaponChunkHooks.isMultiplayer() != 0; }
int32_t multiplayerServer() { return weaponChunkHooks.isServer != nullptr && weaponChunkHooks.isServer() != 0; }

// The trains alive in the port, to tell one a split freed (trainIsLive).
Train* liveTrains[512];
int32_t liveCount = 0;

// The map's cell at a tile, or null where the original read outside the map's cells (FIX (A)).
MapTile* tileAt(int32_t tileRow, int32_t tileCol) {
  if (GameMap == nullptr || GameMap->map == nullptr) return nullptr;
  const int64_t i = int64_t(GameMap->width) * tileRow + tileCol;
  if (i < 0 || i >= int64_t(GameMap->width) * GameMap->height) return nullptr;
  return &GameMap->map[i];
}

// A car's three movement cells across its track, their lock bits (word1 bit 15 + k) set to `value`: down the rows
// for a track at -45 or 135 degrees (one column over), else along the columns (one row down). A step past a tile's
// last cell goes on into the next tile; the row or column put over isn't carried, so a cell 3 marks a bit of the
// next row's cells (from row 3, bit 24 and on).
void markTrack(int32_t direction, int32_t tileRow, int32_t tileCol, int32_t cellRow, int32_t cellCol,
               uint32_t value) {
  auto mark = [&] {
    MapTile* tile = tileAt(tileRow, tileCol);
    if (tile == nullptr) return;  // FIX (A), as tileAt
    const uint32_t k = uint32_t(cellCol + cellRow * 3);
    tile->word1 = (value << ((k + 15) & 31)) | (tile->word1 & ~(0x8000u << (k & 31)));
  };
  if (direction == -45 || direction == 135) {
    cellCol++;
    mark();
    for (int32_t n = 0; n < 2; n++) {
      if (cellRow == 2) {
        cellRow = 0;
        tileRow++;
      } else {
        cellRow++;
      }
      mark();
    }
  } else {
    cellRow++;
    mark();
    for (int32_t n = 0; n < 2; n++) {
      if (cellCol == 2) {
        cellCol = 0;
        tileCol++;
      } else {
        cellCol++;
      }
      mark();
    }
  }
}

// A frame turned by an angle about z: i' = i c + j s, j' = j c - i s, each product and sum a float, as the
// original's vector operators.
void turnFrame(frame_of_ref& f, float s, float c) {
  const vector_3d oldI = f.i;
  f.i = f.i * c + f.j * s;
  f.j = f.j * c - oldI * s;
}
void turn45(frame_of_ref& f) {
  turnFrame(f, float(std::sin(0.7853981633955001)), float(std::cos(0.7853981633955001)));
}

}  // namespace

bool trainIsLive(const Train* train) {
  for (int32_t i = 0; i < liveCount; i++)
    if (liveTrains[i] == train) return true;
  return false;
}

// ---- TrainListEntry

// MCX.EXE 2.99.7.2601 @ 0x0069c340 ??2TrainListEntry@@SAPAXI@Z (TrainListEntry::operator new)
void* TrainListEntry::operator new(size_t size) noexcept { return heapObjectNew(systemHeap, size, 0xc); }
// MCX.EXE 2.99.7.2601 @ 0x0069c360 ??3TrainListEntry@@SAXPAX@Z (TrainListEntry::operator delete)
void TrainListEntry::operator delete(void* p) noexcept { heapObjectDelete(systemHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x0069c390 ?init@TrainListEntry@@QAEXXZ (TrainListEntry::init)
void TrainListEntry::init() {
  car = nullptr;
  prev = nullptr;
  next = nullptr;
}

// ---- Train

// MCX.EXE 2.99.7.2601 @ 0x006991b0 ??2Train@@SAPAXI@Z (Train::operator new)
void* Train::operator new(size_t size) noexcept {
  void* p = heapObjectNew(systemHeap, size, 0x2c);
  if (p != nullptr && liveCount < int32_t(sizeof liveTrains / sizeof liveTrains[0]))
    liveTrains[liveCount++] = static_cast<Train*>(p);
  return p;
}
// MCX.EXE 2.99.7.2601 @ 0x006991d0 ??3Train@@SAXPAX@Z (Train::operator delete)
void Train::operator delete(void* p) noexcept {
  for (int32_t i = 0; i < liveCount; i++) {
    if (liveTrains[i] == p) {
      liveTrains[i] = liveTrains[--liveCount];
      break;
    }
  }
  heapObjectDelete(systemHeap, p);
}

Train::~Train() {
  while (head != nullptr) {
    TrainListEntry* entry = head;
    head = entry->next;
    delete entry;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00699210 ?init@Train@@QAEXXZ (Train::init)
// Everything but the direction (+0x1c), which keeps what the heap block held until the mission sets it.
void Train::init() {
  speed = 0;
  position = {0.0f, 0.0f, 0.0f};
  accel = 0;
  decel = 0;
  maxSpeed = 0;
  targetSpeed = 0;
  numCars = 0;
  head = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00699230 ?destroy@Train@@QAEXXZ (Train::destroy)
// Its cars' places let go (not the cars, nor the count).
void Train::destroy() {
  while (head != nullptr) {
    TrainListEntry* entry = head;
    head = entry->next;
    delete entry;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00699250 ?Update@Train@@QAEXXZ (Train::Update)
// The speed toward the target by the cars' acceleration (braking by their deceleration when the target is the
// other way); a train with a derailed car brakes to a stop. Then each car on the rails moves along the head car's
// facing turned 45 degrees (its j), unlocking its track's cells before and locking them after. docs/trains.md.
void Train::Update() {
  if (head == nullptr) return;
  int32_t derailed = 0;
  for (TrainListEntry* e = head; e != nullptr; e = e->next) {
    if (e->car->derailed != 0) {
      derailed = e->car->derailed;
      break;
    }
  }
  const double fl = shell.frameLength;
  float s = speed;
  if (derailed == 0) {
    if (accel > 0.0f) {
      if (targetSpeed > s) {
        if (s < 0.0f) {
          s = float(fl * decel + s);
          if (s > 0.0f) s = 0.0f;
        } else {
          s = float(fl * accel + s);
          if (s > targetSpeed) s = targetSpeed;
          if (s > maxSpeed) s = maxSpeed;
        }
      } else if (targetSpeed < s) {
        if (s > 0.0f) {
          s = float(s - fl * decel);
          if (s < 0.0f) s = 0.0f;
        } else {
          s = float(s - fl * accel);
          if (s < targetSpeed) s = targetSpeed;
          if (-s > maxSpeed) s = -maxSpeed;
        }
      }
    } else {
      if (s > 0.0f) {
        s = float(fl * accel + s);
        if (s < 0.0f) s = 0.0f;
      }
      if (s < 0.0f) {
        s = float(s - fl * accel);
        if (s > 0.0f) s = 0.0f;
      }
    }
  } else {
    if (s > 0.0f) {
      s = float(s - fl * decel);
      if (s < 0.0f) s = 0.0f;
    }
    if (s < 0.0f) {
      s = float(fl * decel + s);
      if (s > 0.0f) s = 0.0f;
    }
  }
  speed = s;
  float dx = 0.0f, dy = 0.0f, dz = 0.0f;
  if (s != 0.0f) {
    const float k = float(-(double(worldUnitsPerMeter) * s));
    frame_of_ref f = head->car->getFrame();
    turn45(f);
    dx = float(double(f.j.x) * k * fl);
    dy = float(double(float(double(f.j.y) * k)) * fl);
    dz = float(double(float(double(f.j.z) * k)) * fl);
  }
  if (GameMap == nullptr) return;  // FIX (A): with no map the original read through address 0
  for (TrainListEntry* e = head; e != nullptr; e = e->next) {
    TrainCar* car = e->car;
    if (car->derailed == 1) continue;
    int32_t tileRow, tileCol, cellRow, cellCol;
    GameMap->worldToMapPos(car->getPosition(), tileRow, tileCol, cellRow, cellCol);
    markTrack(direction, tileRow, tileCol, cellRow, cellCol, 0);
    car->speed = speed;
    const vector_3d at = car->getPosition();
    car->setPosition({at.x + dx, at.y + dy, at.z + dz});
    GameMap->worldToMapPos(car->getPosition(), tileRow, tileCol, cellRow, cellCol);
    markTrack(direction, tileRow, tileCol, cellRow, cellCol, 1);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00699c20 ?AddCar@Train@@QAEJPAVTrainCar@@@Z (Train::AddCar)
// At the tail: carOffset beyond the last car along the larger of x and y of the head car's facing turned 45
// degrees (its j). The count; 0xdefc0005 for an object that isn't a train car.
int32_t Train::AddCar(TrainCar* car) {
  if (car->objectClass != 0x1d) return int32_t(0xdefc0005);
  auto* entry = new TrainListEntry;
  Assert(entry != nullptr, 0, "Not enough memory to allocate new train entry.");
  if (entry == nullptr) return numCars;  // FIX (A): Assert returns; the original then wrote through 0
  entry->car = car;
  TrainListEntry* last = head;
  while (last != nullptr && last->next != nullptr) last = last->next;
  if (last == nullptr) {
    head = entry;
  } else {
    frame_of_ref f = head->car->getFrame();
    vector_3d at = last->car->getPosition();
    turn45(f);
    if (std::fabs(f.j.x) <= std::fabs(f.j.y)) {
      at.y = f.j.y <= 0.0f ? at.y - carOffset : carOffset + at.y;
    } else {
      at.x = f.j.x <= 0.0f ? at.x - carOffset : carOffset + at.x;
    }
    car->setPosition(at);
    last->next = entry;
    entry->prev = last;
  }
  car->train = this;
  numCars++;
  RecalcInfo();
  return numCars;
}

// MCX.EXE 2.99.7.2601 @ 0x00699ea0 ?RemoveCar@Train@@QAEJPAVTrainCar@@H@Z (Train::RemoveCar)
// keepTrain: the car's place let go; the last car gone, the train is removed and freed (0). Else the train splits:
// the car alone in a new train, the cars after it in another with this one's speed and target. The count, -1 when
// the car isn't on this train.
int32_t Train::RemoveCar(TrainCar* car, int32_t keepTrain) {
  TrainListEntry* entry = head;
  while (entry != nullptr && entry->car != car) entry = entry->next;
  if (entry == nullptr) return -1;
  if (keepTrain == 0) {
    Train* alone = trainManager != nullptr ? trainManager->CreateTrain() : nullptr;
    // FIX (A): the manager full (64 trains), the original added the car to a train at address 0. It stays here.
    if (alone == nullptr) return numCars;
    TrainListEntry* after = entry->next;
    alone->AddCar(car);
    // The original reads this train's speed, target and count after the last RemoveCar, which frees it when that
    // car was its last: the heap's free leaves +8 and +0x18 as they were, so they're kept from before it. FIX (A):
    // the freed train's count (a free-list link) is answered as 0.
    float keptSpeed = speed, keptTarget = targetSpeed;
    int32_t left = RemoveCar(car, 1);
    if (after != nullptr) {
      Train* rest = trainManager->CreateTrain();
      if (rest == nullptr) return left;  // FIX (A): as above; the later cars stay here
      do {
        TrainListEntry* next = after->next;
        rest->AddCar(after->car);
        keptSpeed = speed, keptTarget = targetSpeed;
        left = RemoveCar(after->car, 1);
        after = next;
      } while (after != nullptr);
      rest->speed = keptSpeed;
      rest->targetSpeed = keptTarget;
      rest->RecalcInfo();
    }
    return left == 0 ? 0 : numCars;
  }
  TrainListEntry* prev = entry->prev;
  TrainListEntry* next = entry->next;
  if (prev == nullptr) {
    head = next;
  } else {
    prev->next = next;
  }
  if (next != nullptr) next->prev = prev;
  delete entry;
  if (--numCars == 0) {
    if (trainManager != nullptr) trainManager->RemoveTrain(this);  // FIX (A): no manager
    destroy();
    delete this;
    return 0;
  }
  RecalcInfo();
  return numCars;
}

// MCX.EXE 2.99.7.2601 @ 0x00699fc0 ?RecalcInfo@Train@@QAEXXZ (Train::RecalcInfo)
// The head car's position; the cars' greatest acceleration and deceleration and least top speed; the target held
// within the top speed.
void Train::RecalcInfo() {
  decel = -9999999.0f;
  accel = -9999999.0f;
  maxSpeed = 9999999.0f;
  if (head != nullptr) {
    position = head->car->getPosition();
    for (TrainListEntry* e = head; e != nullptr; e = e->next) {
      if (accel < e->car->GetMaxAccel()) accel = e->car->GetMaxAccel();
      if (decel < e->car->GetMaxDecel()) decel = e->car->GetMaxDecel();
      if (e->car->GetMaxSpeed() < maxSpeed) maxSpeed = e->car->GetMaxSpeed();
    }
  }
  if (maxSpeed < std::fabs(targetSpeed)) targetSpeed = targetSpeed > 0.0f ? maxSpeed : -maxSpeed;
}

// MCX.EXE 2.99.7.2601 @ 0x0069a0a0 ?GetTotalTonnage@Train@@QAEMXZ (Train::GetTotalTonnage)
float Train::GetTotalTonnage() {
  float total = 0.0f;
  for (TrainListEntry* e = head; e != nullptr; e = e->next) total = e->car->getTonnage() + total;
  return total;
}

// ---- TrainManager

// MCX.EXE 2.99.7.2601 @ 0x0069c3a0 ??2TrainManager@@SAPAXI@Z (TrainManager::operator new)
void* TrainManager::operator new(size_t size) noexcept { return heapObjectNew(systemHeap, size, 0x104); }
// MCX.EXE 2.99.7.2601 @ 0x0069c3c0 ??3TrainManager@@SAXPAX@Z (TrainManager::operator delete)
void TrainManager::operator delete(void* p) noexcept { heapObjectDelete(systemHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x0069c3e0 ?init@TrainManager@@QAEXXZ (TrainManager::init)
void TrainManager::init() {
  for (Train*& train : trains) train = nullptr;
  count = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0069c400 ?destroy@TrainManager@@QAEXXZ (TrainManager::destroy)
// Every slot's train let go: its cars' places, then its block (no destructor).
void TrainManager::destroy() {
  for (Train*& train : trains) {
    if (train != nullptr) {
      train->destroy();
      delete train;
      train = nullptr;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0069c440 ?CreateTrain@TrainManager@@QAEPAVTrain@@XZ (TrainManager::CreateTrain)
// A new train in the next slot; null with 64 already.
Train* TrainManager::CreateTrain() {
  if (count >= 64) return nullptr;
  auto* train = new Train;
  // FIX (A): at a count of -1 (RemoveTrain's quirk) the original put the train in the word before the manager
  // (a heap block's header). It is lost from the slots here too.
  if (count >= 0) trains[count] = train;
  if (train != nullptr) count++;
  return train;
}

// MCX.EXE 2.99.7.2601 @ 0x0069c480 ?RemoveTrain@TrainManager@@QAEXPAVTrain@@@Z (TrainManager::RemoveTrain)
// The slots after it moved down one; then the slot at the count cleared and the count taken down, whether or not
// the train was found. With 64 trains the clear is of slot 64, which is the count: it goes to 0, then -1.
void TrainManager::RemoveTrain(Train* train) {
  int32_t i = 0;
  while (i < count && trains[i] != train) i++;
  if (i < count) {
    do {
      // FIX (A): slot 64 is the count: the original moved it into slot 63 as a train, which destroy then freed.
      trains[i] = i + 1 < 64 ? trains[i + 1] : nullptr;
      i++;
    } while (i < count);
  }
  if (count == 64) {
    count = 0;  // slot 64
  } else if (count >= 0 && count < 64) {
    trains[count] = nullptr;
  }
  // FIX (A): below 0 the original cleared a word before the manager.
  count--;
}

// MCX.EXE 2.99.7.2601 @ 0x0069c4e0 ?UpdateTrains@TrainManager@@QAEXXZ (TrainManager::UpdateTrains)
void TrainManager::UpdateTrains() {
  for (int32_t i = 0; i < count; i++) trains[i]->Update();
}

// ---- TrainCar

// MCX.EXE 2.99.7.2601 @ 0x0069a1e0 ?init@TrainCar@@UAEXXZ (TrainCar::init)
void TrainCar::init() {
  appearance = nullptr;
  train = nullptr;
  name = nullptr;
  speed = 0;
  removed = 0;
  onMap = 1;
  damageTaken = 0;
  sound = -1;
  firstUpdate = 1;
}

// MCX.EXE 2.99.7.2601 @ 0x0069a980 ?init@TrainCar@@UAEJPAVObjectType@@@Z (TrainCar::init)
// The type's name (a copy), health and tonnage; a GVAppearance of a ground-vehicle appearance type.
int32_t TrainCar::init(ObjectType* type) {
  // FIX (A): a null type, which the original's GameObject::init read through.
  if (type == nullptr) return int32_t(0xdefc0003);
  int32_t result = GameObject::init(type);
  if (result != 0) return result;
  objectClass = 0x1d;
  auto* carType = static_cast<TrainCarType*>(type);
  char text[0xfe];
  cLoadString(nullptr, uint32_t(carType->name), text, 0xfe);
  const size_t length = std::strlen(text) + 1;
  name = systemHeap != nullptr ? static_cast<char*>(systemHeap->malloc(uint32_t(length))) : nullptr;
  if (name != nullptr) std::memcpy(name, text, length);  // FIX (A): no heap or a full one
  damage = float(carType->damage);
  setTonnage(carType->tonnageClass);
  field24 = 1;
  derailed = 0;
  AppearanceType* appType =
      appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
  if (appType == nullptr) return int32_t(0xdefc0003);
  appearance = new GVAppearance;
  if (appearance == nullptr) return int32_t(0xdefc0001);
  if ((appType->appearanceNum & 0xff000000u) != 0x5000000u) return -0x2fff6;
  result = appearance->init(appType, this);
  if (result == 0) {
    setPotentialContact(1);
    firstUpdate = 1;
  }
  return result;
}

// MCX.EXE 2.99.7.2601 @ 0x0069ab20 ?destroy@TrainCar@@UAEXXZ (TrainCar::destroy)
void TrainCar::destroy() {
  if (name != nullptr && systemHeap != nullptr) systemHeap->free(name);
  name = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0069a230 ?getFrame@TrainCar@@UAE?AVframe_of_ref@@XZ (TrainCar::getFrame)
frame_of_ref TrainCar::getFrame() { return frame; }
// MCX.EXE 2.99.7.2601 @ 0x0069a290 ?setFrame@TrainCar@@UAEXAAVframe_of_ref@@@Z (TrainCar::setFrame)
void TrainCar::setFrame(const frame_of_ref& newFrame) { frame = newFrame; }

// MCX.EXE 2.99.7.2601 @ 0x0069ab50 ?setPartId@TrainCar@@UAEXJJ@Z (TrainCar::setPartId)
// Part ids from 0x7d000: 100 for each train ((0x6400 + train * 5) * 0x14), one for each car.
void TrainCar::setPartId(int32_t trainNumber, int32_t carNumber) {
  partId = int32_t(uint32_t(carNumber) + (uint32_t(trainNumber) * 5 + 0x6400) * 0x14);
}

// MCX.EXE 2.99.7.2601 @ 0x0069c310 ?GetMaxAccel@TrainCar@@QAEMXZ (TrainCar::GetMaxAccel)
float TrainCar::GetMaxAccel() { return static_cast<TrainCarType*>(objectType)->acceleration; }
// MCX.EXE 2.99.7.2601 @ 0x0069c320 ?GetMaxDecel@TrainCar@@QAEMXZ (TrainCar::GetMaxDecel)
float TrainCar::GetMaxDecel() { return static_cast<TrainCarType*>(objectType)->deceleration; }
// MCX.EXE 2.99.7.2601 @ 0x0069c330 ?GetMaxSpeed@TrainCar@@QAEMXZ (TrainCar::GetMaxSpeed)
float TrainCar::GetMaxSpeed() { return static_cast<TrainCarType*>(objectType)->topSpeed; }

// MCX.EXE 2.99.7.2601 @ 0x0069ab70 ?isRevealed@TrainCar@@UAEHXZ (TrainCar::isRevealed)
// Whether the home side sees any of the four vertices from the car's to the next row and column.
int32_t TrainCar::isRevealed() {
  ByteFlag* bits =
      homeTeam != nullptr && homeTeam->alignment != -1 ? Terrain::terrainVisibleBits : Terrain::ClanVisibleBits;
  int32_t block = 0, vertex = 0;
  getBlockAndVertexNumber(block, vertex);
  const int32_t bms = Terrain::blocksMapSide, vbs = Terrain::verticesBlockSide;
  // FIX (A): no terrain (a side of 0 to divide by) or no visibility map.
  if (bits == nullptr || bms == 0 || vbs == 0) return 0;
  const int32_t col = (block % bms) * vbs + vertex % vbs;
  const int32_t row = (block / bms) * vbs + vertex / vbs;
  return bits->getFlag(uint32_t(row), uint32_t(col)) != 0 || bits->getFlag(uint32_t(row + 1), uint32_t(col)) != 0 ||
         bits->getFlag(uint32_t(row + 1), uint32_t(col + 1)) != 0 ||
         bits->getFlag(uint32_t(row), uint32_t(col + 1)) != 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0069ac60 ?onScreen@TrainCar@@UAEHXZ (TrainCar::onScreen)
int32_t TrainCar::onScreen() {
  if (onMap == 0) return 0;
  Camera* camera = projectOnScreen(this);
  if (camera == nullptr) return 0;
  // FIX (A): no appearance (its init failed): the original called through the null one.
  if (appearance == nullptr || appearance->recalcBounds(camera) == 0) return 0;
  windowsVisible = events.turn;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x0069ad10 ?update@TrainCar@@UAEJXZ (TrainCar::update)
// A car with half its health taken in hits, or at random as hits pass 10 points, is destroyed and derails. One on
// a mined overlay (0x38 or 0x3a) blows up and is gone. Then the mines under it; its appearance shown while seen.
int32_t TrainCar::update() {
  firstUpdate = 0;
  int32_t visible = 0;
  if (removed == 0) {
    auto* type = static_cast<TrainCarType*>(objectType);
    const int32_t health = type->damage;
    if ((double(health / 2) <= damageTaken ||
         (!(damageTaken < 10.0f) && damageTaken * 100.0 / health < double(RandomNumber(100)))) &&
        derailed != 1) {
      damage = 0.0f;
      status = 2;
      type->handleDestruction(this, nullptr);
      derail(lastHitAngle);
    }
    if (GameMap == nullptr) {  // FIX (A): with no map the original read through address 0
      onMap = 0;
    } else {
      int32_t tileRow, tileCol, cellRow, cellCol;
      GameMap->worldToMapPos(getPosition(), tileRow, tileCol, cellRow, cellCol);
      onMap = tileRow > -1 && tileRow < GameMap->height && tileCol > -1 && tileCol < GameMap->width;
      if (onMap != 0) {
        const uint32_t overlay = GameMap->map[GameMap->width * tileRow + tileCol].word1 & 0x7f;
        if (overlay == 0x38 || overlay == 0x3a) {
          removed = 1;
          derailed = 1;
          field24 = 0;
          vector_3d at = getPosition();
          CreateExplosion(MineExplosion, at, 0.0f, 0.0f);
          status = 2;
          if (train != nullptr) {  // FIX (A): no train
            train->RemoveCar(this, 0);
            speed = 0.0f;
            train->RecalcInfo();
          }
          type->handleDestruction(this, nullptr);
        }
      }
      visible = onMap != 0 && onScreen() != 0;
    }
  }
  if (removed != 0) visible = 0;
  mineCheck();
  // FIX (A): no appearance: the original called through the null one.
  if (appearance != nullptr) {
    appearance->field08 = visible;
    if (isDestroyed()) appearance->setTypeId(2);
    appearance->update();
  }
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x0069af10 ?render@TrainCar@@UAEXXZ (TrainCar::render)
// Seen and not destroyed: its appearance, and its type's sound started (stopped once out of sight, and, quirk,
// also the frame after it starts). Destroyed: a fire from the sensor shapes by its tonnage. docs/trains.md.
void TrainCar::render() {
  if (removed != 0) return;
  auto* type = static_cast<TrainCarType*>(objectType);
  // Before its first update only the extent's circle.
  if (firstUpdate == 0) {
    if (appearance != nullptr) {  // FIX (A): no appearance (its init failed): the original called through 0
      appearance->field08 = onScreen() != 0 && onMap != 0;
      appearance->update();
    }
    const int32_t contact = homeTeam != nullptr ? getContactType(homeTeam->id) : 0;  // FIX (A): no home team
    if (contact == 2) {
      const float tons = getTonnage();
      uint8_t* shape = events.scenario == nullptr ? nullptr  // FIX (A): no mission
                       : tons > 50.0f                      ? events.scenario->sensorShapes[0]
                       : tons > 35.0f                      ? events.scenario->sensorShapes[2]
                                                           : events.scenario->sensorShapes[4];
      if (shape != nullptr && ElementList != nullptr) {  // FIX (A): no element list
        if (VFX_shape_count(shape) < field78) {
          if (soundSystem != nullptr) soundSystem->playDigitalSample(0x14, 1, this, 0, 1);
          field78 = 0;
        }
        ElementList->openGroup(-100000, 1);
        ElementList->add(new VFXElement(shape, screenPos.x, screenPos.y, field78, 0, nullptr, 0, 0));
        field78++;
      }
    } else if (contact == 1) {
      if (windowsVisible == events.turn) {
        if (appearance != nullptr) {  // FIX (A), as above
          appearance->field84 = 0;
          appearance->render(0);
        }
        if (sound == -1) {
          // FIX (A): no sound system: the original called through 0 (the fire's sample above checks).
          if (type->field48 != -1 && soundSystem != nullptr)
            sound = soundSystem->playDigitalSample(uint32_t(type->field48), 0, this, 1, 0);
        } else {
          if (soundSystem != nullptr) soundSystem->stopDigitalSample(uint32_t(sound));  // FIX (A), as above
          sound = -1;
        }
      } else if (sound != -1) {
        if (soundSystem != nullptr) soundSystem->stopDigitalSample(uint32_t(sound));  // FIX (A), as above
        sound = -1;
      }
    }
  }
  if (drawExtents == 0 || eye == nullptr || ElementList == nullptr) return;  // FIX (A): no camera or list
  float radius = type->extentRadius;
  vector_2d axes{radius, radius};
  if (eye->cameraScale == 1) {
    radius = float(radius * 0.5f);
    axes = {radius, radius};
  }
  const vector_3d eyeAt = eye->position;
  const double scale = eye->cameraScale == 1 ? 0.5 : 1.0;
  const double dx = double(position.x) - eyeAt.x;
  const float dy = position.y - eyeAt.y;
  const float dz = position.z - eyeAt.z;
  const float x = float(dx * scale);
  const float y = float(double(dy) * scale);
  const double z = scale * dz;
  vector_2d center;
  center.x = float(double(y) * eye->projCos + double(x) * eye->projCos + eye->halfWidth);
  center.y = float(((double(x) * eye->projSin + eye->halfHeight) - double(y) * eye->projSin) - z);
  ElementList->openGroup(-50000, 1);
  ElementList->add(new EllipseElement(center, axes, 0xfe, -50000));
}

// MCX.EXE 2.99.7.2601 @ 0x0069b300 ?handleWeaponHit@TrainCar@@UAEJPAU_WeaponShotInfo@@H@Z (TrainCar::handleWeaponHit)
// The hit's damage taken from its health; at 0 it's destroyed, derails at a random angle and leaves its train.
int32_t TrainCar::handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) {
  if (shot == nullptr) return 0;
  if (addMultiplayChunk != 0 && trainHooks.addWeaponHitChunk != nullptr) trainHooks.addWeaponHitChunk(this, shot, 0);
  if (!(shot->damage > 0.0f) || isDestroyed()) return 0;
  damageTaken = shot->damage + damageTaken;
  lastHitAngle = shot->entryAngle;
  damage = damage - shot->damage;
  if (damage > 0.0f) return 0;
  status = 2;
  derail(float(RandomNumber(10) - 20));
  if (train != nullptr) {  // FIX (A): no train
    train->RemoveCar(this, 0);
    speed = 0.0f;
    train->RecalcInfo();
  }
  objectType->handleDestruction(this, nullptr);
  field24 = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0069b3e0 ?derail@TrainCar@@QAEXM@Z (TrainCar::derail)
// Off the rails: its track cells unlocked, a neighbor derailed too (the one ahead or behind as it moves, or either
// when the train is fast), the train split at it, the car turned off the track. Into the water (overlay 0x2b) it
// sinks with its train; onto a bridge (0x3e) it hits the bridge with a tenth of its train's tonnage.
void TrainCar::derail(float angle) {
  if (derailed == 1) return;
  // FIX (A): no train (the original read its direction through 0 before its Assert) or no map.
  if (train == nullptr || GameMap == nullptr) return;
  int32_t tileRow, tileCol, cellRow, cellCol;
  GameMap->worldToMapPos(getPosition(), tileRow, tileCol, cellRow, cellCol);
  markTrack(train->direction, tileRow, tileCol, cellRow, cellCol, 0);
  Assert(train != nullptr, 0, "Car must have a train to derail (or do anything else)");
  TrainListEntry* entry = train->head;
  while (entry != nullptr && entry->car != this) entry = entry->next;
  Assert(entry != nullptr, 0, "Can't find carEntry for this car");
  if (entry == nullptr) return;  // FIX (A): Assert returns; the original read through 0
  derailed = 1;
  const int32_t roll = RandomNumber(100);
  Train* was = train;
  const bool fast = !(std::fabs(was->speed) * 5.0 <= double(float(roll)));
  if ((speed > 0.0f || fast) && entry->next != nullptr) {
    entry->next->car->derail(-angle);
  } else if ((speed < 0.0f || fast) && entry->prev != nullptr) {
    entry->prev->car->derail(-angle);
  }
  // FIX (A): the car behind derailing first can split the train before this car and free it, when this car was
  // second; the original then called RemoveCar on the freed train (its head a free-list link, or 0).
  if (trainIsLive(was)) was->RemoveCar(this, 0);
  frame_of_ref f = getFrame();
  double turn;
  if (angle > 0.0f || angle < 0.0f) {
    turn = -double(RandomNumber(50));
  } else {
    turn = 50.0 - double(RandomNumber(100));
  }
  const double radians = turn * 0.0174532925199;
  turnFrame(f, float(std::sin(radians)), float(std::cos(radians)));
  setFrame(f);
  _ObjectPosition* at = getObjPosition();
  if (at == nullptr) {  // FIX (A): no map position: the original read through 0
    vector_3d here = getPosition();
    CreateExplosion(MineExplosion, here, 0.0f, 0.0f);
    return;
  }
  const int32_t row = at->row, col = at->col;
  MapTile* tile = tileAt(row, col);  // FIX (A): off the map
  if (tile != nullptr && (tile->word0 & 0x7f) == 0x2b) {
    if (trainManager != nullptr) trainManager->RemoveTrain(train);  // FIX (A): no manager
    train->destroy();
    removed = 1;
    field24 = 0;
    return;
  }
  if (tile != nullptr && (tile->word1 & 0x7f) == 0x3e) {
    const int32_t vbs = Terrain::verticesBlockSide, bms = Terrain::blocksMapSide;
    if (vbs != 0 && objectList != nullptr) {  // FIX (A): no terrain (a side of 0 to divide by) or object list
      const int32_t part =
          ((bms * (row / vbs) + col / vbs) * 400 + col + ((row - vbs * (row / vbs)) - col / vbs) * vbs) * 8 + 0x1000;
      auto* bridge = static_cast<GameObject*>(objectList->findObjectFromPart(part));
      if (bridge != nullptr && bridge->objectClass == 0x18) {  // FIX (A): no object there
        _WeaponShotInfo shot;
        shot.init(nullptr, 0, float(double(train->GetTotalTonnage()) * 0.1 + 0.5), 0, 0.0f);
        if (!multiplayer()) {
          bridge->handleWeaponHit(&shot, 0);
        } else if (multiplayerServer()) {
          bridge->handleWeaponHit(&shot, 1);
        }
      }
    }
  }
  vector_3d here = getPosition();
  CreateExplosion(MineExplosion, here, 0.0f, 0.0f);
}

// MCX.EXE 2.99.7.2601 @ 0x0069baa0 ?mineCheck@TrainCar@@QAEXXZ (TrainCar::mineCheck)
// A mine of the other side's in the car's movement cell goes off: its explosion, a hit on the car, the tile's mine
// field marked gone off (the car's side's bits).
void TrainCar::mineCheck() {
  if (multiplayer() && !multiplayerServer()) return;
  if (GameMap == nullptr) return;  // FIX (A): with no map the original read through address 0
  int32_t tileRow, tileCol, cellRow, cellCol;
  GameMap->worldToMapPos(getPosition(), tileRow, tileCol, cellRow, cellCol);
  const uint32_t mine = alignment == -1 || alignment == 0
                            ? GameMap->getInnerSphereMine(tileRow, tileCol, cellRow, cellCol)
                            : GameMap->getClanMine(tileRow, tileCol, cellRow, cellCol);
  if (mine == 0) return;
  vector_3d at = getPosition();
  CreateExplosion(MineExplosion, at, MineSplashDamage, float(double(worldUnitsPerMeter) * MineSplashRange));
  _WeaponShotInfo shot;
  shot.init(nullptr, -2, MineDamage, calcHitLocation(nullptr, -1, 3, 0), 0.0f);
  handleWeaponHit(&shot, multiplayer());
  const uint32_t bits = getAlignment() == -1 || getAlignment() == 0 ? 0x1800u : 0x6000u;
  MapTile* tile = tileAt(tileRow, tileCol);
  if (tile != nullptr) tile->word1 |= bits;  // FIX (A): off the map
  if (multiplayer() && trainHooks.addMineChunk != nullptr)
    trainHooks.addMineChunk(cellRow + tileRow * 3, cellCol + tileCol * 3, alignment == 0 ? 1 : 0, 3, 2);
}

// MCX.EXE 2.99.7.2601 @ 0x0069a830 ?handleStaticCollision@TrainCar@@UAEXXZ (TrainCar::handleStaticCollision)
// The objects of its terrain block on its vertex: turrets, buildings, gates and the like (classes 0x10, 0x15,
// 0x16, 0x1b) by their own vertex; a bridge (0x18) by the car's, so always.
void TrainCar::handleStaticCollision() {
  if (field24 == 0 || onMap == 0) return;
  int32_t block = 0, vertex = 0;
  getBlockAndVertexNumber(block, vertex);
  char name[32];
  std::snprintf(name, sizeof name, "TBlk%d", block);
  ObjectQueueNode* list = objectList != nullptr ? objectList->findList(name) : nullptr;
  if (list == nullptr) return;  // FIX (A): no list of that name: the original read through 0
  for (BaseObject* other = list->head; other != nullptr;) {
    auto* object = static_cast<GameObject*>(other);
    if (object->getObjectType() == nullptr) {
      // An object with no type: the original's loop never moved on and the game hung. FIX (bug): on to the next.
      if (!mcfix::bugFixes()) continue;
      other = other->queueNext;
      continue;
    }
    int32_t otherBlock = -1, otherVertex = -1;
    switch (object->objectClass) {
      case 0x10:
      case 0x15:
      case 0x16:
      case 0x1b:
        object->getBlockAndVertexNumber(otherBlock, otherVertex);
        break;
      case 0x18:
        getBlockAndVertexNumber(otherBlock, otherVertex);
        break;
      default:
        break;
    }
    if (vertex == otherVertex) CollisionSystem::detectStaticCollision(this, object);
    other = other->queueNext;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0069bc50 ?relFacingTo@TrainCar@@UAEMVvector_3d@@J@Z (TrainCar::relFacingTo)
// GameObject::relFacingTo from the car's own facing (its frame turned 45 degrees), not the map's.
float TrainCar::relFacingTo(vector_3d goal, int32_t) {
  const float x0 = position.x, y0 = position.y;
  frame_of_ref f = frame;
  turn45(f);
  const vector_3d up{-f.j.x, -f.j.y, -f.j.z};
  vector_3d d{goal.x - x0, goal.y - y0, 0.0f};
  const double length = std::sqrt(double(d.z) * d.z + double(d.y) * d.y + double(d.x) * d.x);
  if (length != 0.0) {
    d.x = float(d.x / length);
    d.y = float(d.y / length);
    d.z = float(d.z / length);
  }
  const double dot = double(d.z) * up.z + double(d.y) * up.y + double(d.x) * up.x;
  const float angle = float(crt_acos(dot) * 57.29578018188477);
  const float crossZ = float(double(d.y) * up.x - double(d.x) * up.y);
  return crossZ < 0.0f ? angle : -angle;
}

// MCX.EXE 2.99.7.2601 @ 0x0069be10 ?relativePosition@TrainCar@@UAE?AVvector_3d@@MMK@Z (TrainCar::relativePosition)
// GameObject::relativePosition, with flags bit 0 clear measured from the car's facing (its frame turned by the angle
// in degrees and 45 more); off the map, -999999 on each axis. Its arithmetic is its own (the reach a float, the
// direction's x left unrounded).
vector_3d TrainCar::relativePosition(float angle, float distance, uint32_t flags) {
  if (onMap == 0) return {-999999.0f, -999999.0f, -999999.0f};
  const float x0 = position.x, y0 = position.y;
  const float reach = float(-(double(worldUnitsPerMeter) * distance));
  float endX, endY;
  if ((flags & 1) != 0) {
    const double sine = std::sin(double(angle)) + 0.0;
    const float c = float(std::cos(double(angle)));
    endX = float(sine * reach + x0);
    endY = float(double(float(double(c) * reach)) + y0);
  } else {
    frame_of_ref f = frame;
    const double radians = (double(angle) + 45.0) * 0.0174532925199;
    turnFrame(f, float(std::sin(radians)), float(std::cos(radians)));
    const float offX = float(double(f.j.x) * reach);
    const float offY = float(double(f.j.y) * reach);
    endX = float(double(offX) + x0);
    endY = float(double(offY) + y0);
  }
  const uint32_t toward = flags & 2;
  vector_2d start, goal;  // walked from goal toward start
  if (toward) {
    start = {endX, endY}, goal = {x0, y0};
  } else {
    start = {x0, y0}, goal = {endX, endY};
  }
  double dirX = double(start.x) - goal.x;
  const float dirXf = float(dirX);
  float dirY = start.y - goal.y;
  const double rootLength = std::sqrt(double(dirY) * dirY + double(dirXf) * dirXf);
  const float length = float(rootLength);
  if (rootLength != 0.0) {
    dirX = double(dirXf) / length;
    dirY = float(double(dirY) / length);
  }
  const float step = float(double(float(double(Terrain::metersPerVertex) * double(0.33333334f))) * 0.5);
  const float stepX = float(dirX * step);
  const double stepYd = double(dirY) * step;
  const float stepY = float(stepYd);
  if (std::sqrt(stepYd * stepY + double(stepX) * stepX) == 0.0) return {x0, y0, 0.0f};
  if (GameMap == nullptr) return {x0, y0, 0.0f};  // FIX (A): with no map the original read through address 0
  const float totalX = start.x - goal.x, totalY = start.y - goal.y;
  const float total = float(std::sqrt(double(totalY) * totalY + double(totalX) * totalX));
  vector_2d cur = goal, prev = goal;
  float walked = 0.0f;
  auto lineBit = [](vector_2d at) {
    int32_t tileRow, tileCol, cellRow, cellCol;
    GameMap->worldToMapPos({at.x, at.y, 0.0f}, tileRow, tileCol, cellRow, cellCol);
    const uint32_t bit = uint32_t(cellRow * 3 + cellCol) * 2;
    return (GameMap->cellAt(tileRow, tileCol).word0 & (0x4000u << (bit & 31))) >> ((bit + 0xe) & 31);
  };
  uint32_t set = lineBit(cur);
  while ((toward ? set != 0 : set == 0) && walked < total) {
    prev = cur;
    cur = {float(double(stepX) + cur.x), float(double(stepY) + cur.y)};
    const double ddx = double(cur.x) - goal.x, ddy = double(cur.y) - goal.y;
    walked = float(std::sqrt(ddy * ddy + ddx * ddx));
    set = lineBit(cur);
  }
  const vector_3d at{prev.x, prev.y, 0.0f};
  return {prev.x, prev.y, GameMap->getTerrainElevation(at)};
}

// ---- TrainCarType

// MCX.EXE 2.99.7.2601 @ 0x0069a0e0 ?createInstance@TrainCarType@@UAEPAVBaseObject@@XZ (TrainCarType::createInstance)
GameObject* TrainCarType::createInstance() {
  auto* car = new (0xd4) TrainCar;
  if (car == nullptr) return nullptr;
  car->BaseObject::init();
  car->GameObject::init();
  car->BigGameObject::init();
  car->frame = {UnitX, UnitY, UnitZ};
  car->onMap = 1;
  car->firstUpdate = 1;
  car->name = nullptr;
  car->appearance = nullptr;
  car->train = nullptr;
  car->speed = 0;
  car->removed = 0;
  car->damageTaken = 0;
  car->sound = -1;
  if (car->init(this) != 0) return nullptr;
  car->field08 = int32_t(NextIdNumber++);
  return car;
}

// MCX.EXE 2.99.7.2601 @ 0x0069a580 ?handleCollision@TrainCarType@@UAEHPAVGameObject@@0@Z (TrainCarType::handleCollision)
// A car on the rails hitting a mech, vehicle or elemental (classes 2 to 4): its train stops (for 20 tons and up),
// the unit takes a fifth of the train's tonnage and the car the unit's half; a building or turret (0x10, 0x1b): the
// train stops, the same hits from no angle. A derailed car only takes the unit's half.
int32_t TrainCarType::handleCollision(GameObject* collidee, GameObject* collider) {
  if (multiplayer() && !multiplayerServer()) return 0;
  auto* car = static_cast<TrainCar*>(collidee);
  Train* train = car->train;
  const int32_t mp = multiplayer();
  _WeaponShotInfo shot;
  auto unitsHalf = [&] { return float((double(collider->getTonnage()) + 1.0) * 0.5); };
  if (car->derailed == 1) {
    if (collider->objectClass >= 2 && collider->objectClass <= 4) {
      shot.init(collider, -1, unitsHalf(), -1, car->relFacingTo(collider->getPosition(), -1));
      car->handleWeaponHit(&shot, mp);
    }
    return 0;
  }
  if (train == nullptr) return 0;  // FIX (A): no train
  if (!(collider->getTonnage() < 20.0f)) train->speed = 0.0f;
  switch (collider->objectClass) {
    case 2:
    case 3:
    case 4: {
      const int32_t hit = collider->calcHitLocation(car, -1, 1, 0);
      const float facing = collider->relFacingTo(car->getPosition(), -1);
      shot.init(car, -1, float(double(train->GetTotalTonnage()) * 0.2 + 0.5), hit, facing);
      collider->handleWeaponHit(&shot, mp);
      shot.init(collider, -1, unitsHalf(), hit, car->relFacingTo(collider->getPosition(), -1));
      car->handleWeaponHit(&shot, mp);
      break;
    }
    case 0x10:
    case 0x1b:
      train->speed = 0.0f;
      shot.init(car, -1, float(double(train->GetTotalTonnage()) * 0.2 + 0.5), -1, -1.0f);
      collider->handleWeaponHit(&shot, mp);
      shot.init(collider, -1, unitsHalf(), -1, car->relFacingTo(collider->getPosition(), -1));
      car->handleWeaponHit(&shot, mp);
      break;
    default:
      break;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0069a7f0 ?handleDestruction@TrainCarType@@UAEHPAVGameObject@@0@Z (TrainCarType::handleDestruction)
// The wreck's explosion: Explosion Damage for both its damage and its radius.
int32_t TrainCarType::handleDestruction(GameObject* collidee, GameObject*) {
  const float size = float(explosionDamage);
  createExplosion(collidee->getPosition(), size, size);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0069a370 ?init@TrainCarType@@UAEJPAVFile@@K@Z (TrainCarType::init)
int32_t TrainCarType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("Train")) != 0) return result;
  if ((result = fit.readIdLong("Name", name)) != 0) return result;
  if ((result = fit.readIdUChar("Explosion Chance", explosionChance)) != 0) return result;
  if ((result = fit.readIdUChar("Explosion Damage", explosionDamage)) != 0) return result;
  if ((result = fit.readIdUChar("Velocity Multiplier", velocityMultiplier)) != 0) return result;
  if ((result = fit.readIdFloat("Acceleration", acceleration)) != 0) return result;
  if ((result = fit.readIdFloat("Deceleration", deceleration)) != 0) return result;
  if ((result = fit.readIdFloat("TopSpeed", topSpeed)) != 0) return result;
  if ((result = fit.readIdLong("Damage", damage)) != 0) return result;
  if ((result = fit.readIdFloat("TonnageClass", tonnageClass)) != 0) return result;
  if ((result = ObjectType::init(&fit)) != 0) return result;
  return 0;
}
