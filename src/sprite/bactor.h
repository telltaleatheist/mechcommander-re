#pragma once
// Building appearances: a building's frames, its damage and tile frames first (the original's
// L:\mcx\sprite\Bactor.cpp and sprite\bactor.h). The appearances themselves are MC1-48's. docs/appearance.md.
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/actor.h"
#include "sprite/heaptable.h"

// An animation state (8 bytes, in the data heap): the FIT's AnimState<n>.
struct BuildingAnimData {
  uint32_t numFrames;  // +0x00
  float frameRate;     // +0x04
};

class VFXBuildingAppearanceType : public AppearanceType {
 public:
  HeapTable<Shape> shapes;                // +0x2c a frame for each packet of the shape packet
  uint32_t numFrames = 0;                 // +0x30 Main Info's NumFrames
  BuildingAnimData* animStates = nullptr; // +0x34 the AnimationInfo block's, in the data heap
  uint32_t numAnimStates = 0;             // +0x38
  uint32_t numShapes = 0;                 // +0x3c

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x40); }
  ~VFXBuildingAppearanceType() override { VFXBuildingAppearanceType::destroy(); }

  int32_t init(PacketFile* file, uint32_t size, int32_t keepIt) override;
  void destroy() override;
  void removeShape(Shape* shape) override;
  HeapTable<Shape>* frameTable() override { return &shapes; }

  int32_t loadIniFile(PacketFile* file, uint32_t size);
  Shape* getShape(uint32_t frame);
  Shape* getTileShape(uint32_t tile);

 private:
  Shape* frameAt(uint32_t packet);
};

// A building's appearance (0x98 bytes; vtable 0x0077cd50): its damage frame over its tile frame, from a
// VFXBuildingAppearanceType. Made only by Building::init (0x00652e90), for a class-0x10 object (a tree building's
// appearance is a VFXAppearance).
// docs/appearance.md, "Building appearances".
class VFXBuildingAppearance : public VFXAppearance {
 public:
  uint32_t damageFrame = 0;                     // +0x84 setDamageLvl's: the frame drawn (getShape's)
  // +0x88 the tile frame: nothing sets it but setDamageLvl, which makes 10 or more 0. Until a first hit it is the
  // heap block's word, so the port keeps it there (tile, setTile; docs/appearance.md, "A building's tile").
  VFXBuildingAppearanceType* buildingType = nullptr;  // +0x8c
  Shape* tileShape = nullptr;                   // +0x90 the tile frame render last drew
  int32_t field94 = -1;                         // +0x94 init's -1, never set: render's numbered-frame draw never runs

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x98); }
  // The constructor (inline in Building::init): the base's fields cleared, VFXAppearance's init(0, 0), then this
  // class's. The object then calls init with its type.
  VFXBuildingAppearance() { VFXBuildingAppearance::init(nullptr, nullptr); }
  // MCX.EXE 2.99.7.2601 @ 0x006531c0 ??_EVFXBuildingAppearance@@UAEPAXI@Z (the deleting destructor): this class's
  // destroy, then VFXAppearance's (the destructor chain), then the base's.
  ~VFXBuildingAppearance() override { VFXBuildingAppearance::destroy(); }

  // In the vtable's order (0x0077cd50). setTypeId (slot 13) is VFXAppearance's: nothing calls it on a building.
  // MCX.EXE 2.99.7.2601 @ 0x0063a0f0 ?init@VFXBuildingAppearance@@UAEJPAVAppearanceType@@PAVGameObject@@@Z
  int32_t init(AppearanceType* type, GameObject* obj) override;
  // MCX.EXE 2.99.7.2601 @ 0x0063a950 ?destroy@VFXBuildingAppearance@@UAEXXZ (VFXBuildingAppearance::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0063a130 ?update@VFXBuildingAppearance@@UAEJXZ (VFXBuildingAppearance::update)
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x0063a530 ?render@VFXBuildingAppearance@@UAEJJ@Z (VFXBuildingAppearance::render)
  int32_t render(int32_t depth) override;
  // MCX.EXE 2.99.7.2601 @ 0x006531b0 ?getAppearanceType@VFXBuildingAppearance@@UAEPAVAppearanceType@@XZ
  AppearanceType* getAppearanceType() override { return buildingType; }
  // MCX.EXE 2.99.7.2601 @ 0x0063a960 ?drawBars@VFXBuildingAppearance@@UAEXXZ (VFXBuildingAppearance::drawBars)
  void drawBars() override;
  // MCX.EXE 2.99.7.2601 @ 0x0063a1c0 ?recalcBounds@VFXBuildingAppearance@@UAEHPAVCamera@@@Z
  int32_t recalcBounds(Camera* camera) override;
  // MCX.EXE 2.99.7.2601 @ 0x0063a170 ?setDamageLvl@VFXBuildingAppearance@@UAEXK@Z (VFXBuildingAppearance::setDamageLvl)
  void setDamageLvl(uint32_t damage) override;

  // MCX.EXE 2.99.7.2601 @ 0x0063a460 ?calcCollideBounds@VFXBuildingAppearance@@QAEXXZ
  // (VFXBuildingAppearance::calcCollideBounds)
  void calcCollideBounds();

  uint32_t tile() const;
  void setTile(uint32_t tile);

 private:
  uint32_t tileWord = 0xffffffff;  // the tile, for an appearance outside the heap (the tests')
};
