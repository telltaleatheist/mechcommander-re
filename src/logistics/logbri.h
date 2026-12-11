#pragma once
// L:\mcx\logistics\logbri.cpp (docs/logistics.md, L11: MechBriefBlock)
#include <cstddef>
#include <cstdint>

#include "gui/aobject.h"
#include "gui/scrlpane.h"
#include "logistics/logistics.h"
#include "logistics/lport.h"

class BriefingBox;

// The fields of the briefing screen (*globalLogPtr +0x4e0) that L11 reads; L12 adds the rest of the class.
// FIX (A): docs/fixes.md (BriefingScreen).
class BriefingScreen : public lObject {
 public:
  uint8_t field4bc[0xc] = {};      // +0x4bc
  int32_t field4c8 = 0;            // +0x4c8
  uint8_t field4cc[0x1c] = {};     // +0x4cc
  aPort* slotPort = nullptr;       // +0x4e8
  uint8_t field4ec[0x10] = {};     // +0x4ec
  BriefingBox* shownBox = nullptr; // +0x4fc
  GuiRect slots[12] = {};          // +0x500 (3 rows of 4)
  ScrollPane* mechPane = nullptr;  // +0x5c0
};

// FIX (A): docs/fixes.md (BriefingHooks)
struct BriefingHooks {
  void (*setUpDeploy)() = nullptr;     // stands for BriefingScreen::setUpDeploy 0x006dd410
  void (*drawTonnageBar)() = nullptr;  // stands for BriefingScreen::drawTonnageBar 0x006dbee0
  void (*calcTonnages)() = nullptr;    // stands for BriefingScreen::calcTonnages 0x006dbb10
  void (*sendAddMech)(LogMech* mech, int32_t row, int32_t column) = nullptr;        // stands for Logistics::SendAddMechMessage 0x006fe1c0
  void (*sendAddVehicle)(LogVehicle* vehicle, int32_t row, int32_t column) = nullptr;  // stands for Logistics::SendAddVehicleMessage 0x006fe330
  void (*sendRemoveForce)(int32_t row, int32_t column) = nullptr;                   // stands for Logistics::SendRemoveForceMessage 0x006fe160
};
extern BriefingHooks briefingHooks;

struct MechBriefDrag {
  int32_t dragging = 0;  // 0x008080b4
  int32_t pressed = 0;   // 0x008080b8
  int32_t dragX = 0;     // 0x008080bc
  int32_t dragY = 0;     // 0x008080c0
  int32_t fromSlot = 0;  // 0x008080c4
};
extern MechBriefDrag mechBriefDrag;

// vtable 0x00781470 (0x4c4 bytes)
class MechBriefBlock : public lObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006dd760 ??0MechBriefBlock@@QAE@XZ (MechBriefBlock::MechBriefBlock)
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c4); }
  static void operator delete(void* p) { lObject::operator delete(p); }

  MechBriefBlock() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006dd780 ??_EMechBriefBlock@@UAEPAXI@Z (MechBriefBlock::`vector deleting destructor')
  ~MechBriefBlock() override { MechBriefBlock::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x006dd7c0 ?init@MechBriefBlock@@QAEXPAVLogMech@@PAVlObject@@JJ@Z (MechBriefBlock::init)
  void init(LogMech* newMech, lObject* owner, int32_t atX, int32_t atY);
  // MCX.EXE 2.99.7.2601 @ 0x006dd810 ?init@MechBriefBlock@@QAEXPAVLogVehicle@@PAVlObject@@JJ@Z (MechBriefBlock::init)
  void init(LogVehicle* newVehicle, lObject* owner, int32_t atX, int32_t atY);
  // MCX.EXE 2.99.7.2601 @ 0x006dd860 ?destroy@MechBriefBlock@@UAEXXZ (MechBriefBlock::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006dd880 ?handleEvent@MechBriefBlock@@UAEXPAVaEvent@@@Z (MechBriefBlock::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x006deb90 ?drawBackground@MechBriefBlock@@QAEXXZ (MechBriefBlock::drawBackground)
  void drawBackground();

  LogMech* mech = nullptr;        // +0x4bc
  LogVehicle* vehicle = nullptr;  // +0x4c0
};
