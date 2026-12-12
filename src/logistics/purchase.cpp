#include "logistics/purchase.h"

#include <cstdio>
#include <cstring>
#include <new>

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Object/cmponent.h"
#include "Object/mover.h"
#include "Object/objtype.h"
#include "Sound/soundsys.h"
#include "Vfx/sprites.h"
#include "Vfx/vfx.h"
#include "gui/afont.h"
#include "gui/aport.h"
#include "gui/events.h"
#include "gui/scrlpane.h"
#include "mission/mission.h"
#include "mission/scenario.h"
#include "crt/ftol.h"
#include "gui/asystem.h"
#include "logistics/invblock.h"
#include "logistics/logbri.h"
#include "logistics/logdlg.h"
#include "logistics/loggen.h"
#include "logistics/logistics.h"
#include "logistics/misslog.h"
#include "logistics/ticker.h"
#include "main.h"

using namespace InvDialog;

MechPurchaseDrag mechPurchaseDrag;
PurchaseBlockHooks purchaseBlockHooks;
MechPurchaseBlock* globalPurchaseMechBlock = nullptr;
VehiclePurchaseDrag vehiclePurchaseDrag;
VehiclePurchaseBlock* globalVehiclePurchaseBlock = nullptr;

namespace {
LogInvScreen* labScreen() { return static_cast<LogInvScreen*>(logFields.labScreen); }
const MasterComponent& master(uint8_t id) { return MasterComponentList[id]; }

lPort* newPort() {
  auto* port = new lPort;
  return port;
}
void freePort(lPort* port) {
  if (port != nullptr) {
    port->destroy();
    delete port;
  }
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00726f90 ?loadDescription@PurMechData@@QAEXJ@Z
void PurMechData::loadDescription(int32_t index) {
  if (index < 0) return;
  for (int32_t pass = 0; pass < 3; ++pass) {
    if (description != nullptr) continue;
    auto* file = new FitIniFile;
    char buffer[1024];
    std::snprintf(buffer, sizeof buffer, "%s%s", objectPath, objectDesc);
    uint32_t result = uint32_t(file->open(buffer, READ, 0x32));
    Assert(result == 0, result, "Could not open description file", nullptr);
    const int32_t block = descIndex;
    std::snprintf(buffer, sizeof buffer, "Desc%d", block);
    if (file->seekBlock(buffer) != 0) {
      delete file;
      return;
    }
    result = uint32_t(file->readIdString("DescString", buffer, 0x3ff));
    Assert(result == 0 || result == 0xfada0003, uint32_t(block), "Could not read description string", nullptr);
    const size_t length = std::strlen(buffer);
    char* text = static_cast<char*>(logisticsHeap->malloc(uint32_t(length + 4 + 1)));
    description = text;
    std::snprintf(text, length + 5, "%%fc4%s", buffer);
    text[length + 4] = 0;
    delete file;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00727140 ?calcBR@PurMechData@@QAEJXZ
int32_t PurMechData::calcBR() {
  battleValue = chassisBR;
  for (const LogInventoryItem* item = inventory->head; item != nullptr; item = item->next)
    battleValue = crt_ftol(double(master(item->masterId).CV) * double(item->count) + double(battleValue));
  return battleValue;
}

// MCX.EXE 2.99.7.2601 @ 0x0071fb00 ?init@PurMechList@@QAEXXZ
void PurMechList::init() {
  head = nullptr;
  count = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0071fb10 ?destroy@PurMechList@@QAEXXZ
void PurMechList::destroy() {
  while (head != nullptr) {
    PurMechNode* node = head;
    head = node->next;
    for (PurMechData*& data : node->variant) {
      if (data != nullptr) {
        if (data->inventory != nullptr) {
          data->inventory->destroy();
          delete data->inventory;
          data->inventory = nullptr;
        }
        if (data->description != nullptr) {
          logisticsHeap->free(data->description);
          data->description = nullptr;
        }
        heapObjectDelete(logisticsHeap, data);
        data = nullptr;
      }
    }
    if (node->block != nullptr) {
      delete node->block;
      node->block = nullptr;
    }
    delete node;
  }
  head = nullptr;
  count = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0071fc10 ?addMech@PurMechList@@QAEJPAVPurMech@@PADJ@Z
int32_t PurMechList::addMech(PurMechNode* node, const char* name, int32_t slot) {
  FullPathFileName path;
  FitIniFile file;
  path.init(profilePath, name, ".fit");
  if (file.open(path.fullName, READ, 0x32) != 0) {
    path.init(profilePath, name, ".fit");
    if (file.open(path.fullName, READ, 0x32) != 0) {
      path.init(saveTempPath, name, ".fit");
      if (file.open(path.fullName, READ, 0x32) != 0) {
        path.init(saveTempPath, name, nullptr);
        const uint32_t result = uint32_t(file.open(path.fullName, READ, 0x32));
        Assert(result == 0, result, " could not open mech file ", nullptr);
      }
    }
  }
  auto* data = static_cast<PurMechData*>(heapObjectNew(logisticsHeap, sizeof(PurMechData), 0x148));
  Assert(data != nullptr, 0, "Not enough memory for LogMech", nullptr);
  // FIX (A): docs/fixes.md (PurMechData)
  std::memset(static_cast<void*>(data), 0, sizeof(PurMechData));
  std::strncpy(data->file, name, 0xb);
  data->inventory = new InventoryList;
  Assert(data != nullptr, 0, "Not enough memory for InventoryList", nullptr);
  static const char* const locations[8] = {"Head", "CenterTorso", "LeftTorso", "RightTorso",
                                           "LeftArm", "RightArm", "LeftLeg", "RightLeg"};
  uint32_t result = uint32_t(file.seekBlock("Header"));
  Assert(result == 0, result, "Could not find header in mech file", nullptr);
  char fileType[0x14];
  result = uint32_t(file.readIdString("FileType", fileType, 0x14));
  Assert(result == 0, result, "Could not find filetype string in mech file", nullptr);
  Assert(std::strcmp(fileType, "MechProfile") == 0, 0, "File is not a mech file", nullptr);
  result = uint32_t(file.seekBlock("General"));
  Assert(result == 0, result, "Could not find general block in mech file", nullptr);
  result = uint32_t(file.readIdFloat("CurTonnage", data->tonnage));
  Assert(result == 0, result, "Could not find curTonnage in mech file", nullptr);
  char mechType[0x2c];
  result = uint32_t(file.readIdString("MechType", mechType, 0x28));
  Assert(result == 0, result, "Could not read MechType in mech file", nullptr);
  result = uint32_t(file.readIdLong("NameIndex", data->nameIndex));
  Assert(result == 0, result, "(AddPurMech) could not find NameIndex", nullptr);
  std::memcpy(data->name, mechType, std::strlen(mechType) + 1);
  if (file.readIdLong("ResourcePoints", data->cost) != 0) data->cost = 100;
  if (file.readIdLong("ChassisBR", data->chassisBR) != 0) data->chassisBR = 100;
  data->description = nullptr;
  data->descIndex = -1;
  file.readIdLong("DescIndex", data->descIndex);
  data->loadDescription(data->descIndex);
  char text[0x2c];
  cLoadString(thisInstance, uint32_t(data->descIndex + 300), text, 0x28);
  std::strncpy(data->name, text, 0x28);
  data->name[0x28] = 0;
  result = uint32_t(file.seekBlock("Engine"));
  Assert(result == 0, result, "Could not find Engine block in mech file", nullptr);
  result = uint32_t(file.readIdUChar("MaxRunSpeed", data->maxRunSpeed));
  Assert(result == 0, result, "Could not read MaxRunSpeed in mech file", nullptr);
  result = uint32_t(file.seekBlock("Armor"));
  Assert(result == 0, result, "Could not find Armor block in mech file", nullptr);
  result = uint32_t(file.readIdFloat("Tonnage", data->armorTonnage));
  Assert(result == 0, result, "Could not read Tonnage in mech file", nullptr);
  static const char* const plates[11] = {"Head", "CenterTorso", "LeftTorso", "RightTorso", "LeftArm", "RightArm",
                                         "LeftLeg", "RightLeg", "RearCenterTorso", "RearLeftTorso", "RearRightTorso"};
  result = uint32_t(file.seekBlock("MaxArmorPoints"));
  Assert(result == 0, result, "Could not find MaxArmorPoints block in mech file", nullptr);
  for (int32_t i = 0; i < 11; ++i) {
    char message[96];
    std::snprintf(message, sizeof message, "Could not read %s in maxArmor block in mech file", plates[i]);
    result = uint32_t(file.readIdUChar(plates[i], data->armor[2 * i]));
    Assert(result == 0, result, message, nullptr);
  }
  result = uint32_t(file.seekBlock("CurArmorPoints"));
  Assert(result == 0, result, "Could not find CurArmorPoints block in mech file", nullptr);
  uint8_t last = 0;
  for (int32_t i = 0; i < 11; ++i) {
    char message[96];
    std::snprintf(message, sizeof message, "Could not read %s in curArmorPoins block in mech file", plates[i]);
    result = uint32_t(file.readIdUChar(plates[i], last));
    Assert(result == 0, result, message, nullptr);
    data->armor[2 * i + 1] = last;
  }
  int32_t curArmor = 0;
  for (int32_t i = 0; i < 11; ++i) curArmor += data->armor[2 * i + 1];
  data->cost += curArmor * 0x28;
  result = uint32_t(file.seekBlock("InventoryInfo"));
  Assert(result == 0, result, "Could not find InventoryInfo block in mech file", nullptr);
  result = uint32_t(file.readIdUChar("NumOther", data->numOther));
  Assert(result == 0, result, "Could not read NumOther in mech file", nullptr);
  result = uint32_t(file.readIdUChar("NumWeapons", data->numWeapons));
  Assert(result == 0, result, "Could not read NumWeapons in mech file", nullptr);
  result = uint32_t(file.readIdUChar("NumAmmo", data->numAmmo));
  Assert(result == 0, result, "Could not read NumAmmo in mech file", nullptr);
  std::memset(data->slots, 0xff, sizeof data->slots);
  const int32_t others = data->numOther;
  const int32_t weaponsEnd = others + data->numWeapons;
  const int32_t ammoEnd = weaponsEnd + data->numAmmo;
  int32_t item = 0;
  char key[0x80];
  uint8_t masterId = 0;
  for (; item < others; ++item) {
    std::snprintf(key, sizeof key, "Item:%d", item);
    result = uint32_t(file.seekBlock(key));
    Assert(result == 0, result, "Could not read 'other' item in mech file", nullptr);
    result = uint32_t(file.readIdUChar("MasterID", masterId));
    Assert(result == 0, result, "Could not read 'other' item's MasterID in mech file", nullptr);
    LogInventoryStat* stat = data->inventory->createStat(uint8_t(item), 0, 0, 0, 0, 1, 0xff);
    data->inventory->addItem(masterId, stat, -1);
    data->cost += master(masterId).resourcePoints;
  }
  for (; item < weaponsEnd; ++item) {
    std::snprintf(key, sizeof key, "Item:%d", item);
    result = uint32_t(file.seekBlock(key));
    Assert(result == 0, result, "Could not read 'weapon' item in mech file", nullptr);
    result = uint32_t(file.readIdUChar("MasterID", masterId));
    Assert(result == 0, result, "Could not read 'weapon' item's MasterID in mech file", nullptr);
    uint8_t faces = 0;
    result = uint32_t(file.readIdUChar("FacesForward", faces));
    Assert(result == 0, result, "Could not read 'weapon' item's FacesForward in mech file", nullptr);
    LogInventoryStat* stat = data->inventory->createStat(uint8_t(item), 0, 0, faces, 0, 1, 0xff);
    data->inventory->addItem(masterId, stat, -1);
    data->cost += master(masterId).resourcePoints;
  }
  for (; item < ammoEnd; ++item) {
    std::snprintf(key, sizeof key, "Item:%d", item);
    result = uint32_t(file.seekBlock(key));
    Assert(result == 0, result, "Could not read 'ammo' item in mech file", nullptr);
    result = uint32_t(file.readIdUChar("MasterID", masterId));
    Assert(result == 0, result, "Could not read 'ammo' item's MasterID in mech file", nullptr);
    int32_t amount = 0;
    if (file.readIdLong("Amount", amount) != 0) {
      uint8_t byteAmount = 0;
      result = uint32_t(file.readIdUChar("Amount", byteAmount));
      Assert(result == 0, result, "Could not read 'ammo' item's Amount in mech file", nullptr);
      amount = byteAmount;
    }
    LogInventoryStat* stat = data->inventory->createStat(uint8_t(item), 0, 0, 0, 0, int16_t(amount), 0xff);
    data->inventory->addItem(masterId, stat, -1);
    data->cost += master(masterId).resourcePoints;
  }
  float internalSum = 0.0f;
  for (int32_t loc = 0; loc < 8; ++loc) {
    result = uint32_t(file.seekBlock(locations[loc]));
    Assert(result == 0, result, "Could not find BodyLocation block in mech file", nullptr);
    result = uint32_t(file.readIdUChar("CurInternalStructure", data->internal[loc]));
    Assert(result == 0, result, "Could not read CurInternalStructure in mech file", nullptr);
    internalSum = float(double(data->internal[loc]) + double(internalSum));
    for (int32_t slot = 0; slot < NumLocationCriticalSpaces[loc]; ++slot) {
      char component[0x20];
      std::snprintf(component, sizeof component, "Component:%d", slot);
      uint8_t pair[2] = {0, 0};
      result = uint32_t(file.readIdUCharArray(component, pair, 2));
      Assert(result == 0, result, "Could not read component in mech file", nullptr);
      data->slots[loc][slot][0] = pair[0];
      data->slots[loc][slot][1] = pair[1];
      if (pair[0] < 0xff) {
        if (pair[1] != 0) data->inventory->hitItem(pair[0], pair[1]);
        data->inventory->setStatLoc(pair[0], slot);
      }
    }
  }
  data->cost = crt_ftol(double(internalSum) * 50.0 + double(data->cost));
  data->calcBR();
  node->variant[slot] = data;
  file.close();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x007209e0 ?addMech@PurMechList@@QAEJPADJ0J0J@Z
int32_t PurMechList::addMech(const char* a, int32_t aCount, const char* j, int32_t jCount, const char* w, int32_t wCount) {
  auto* node = new PurMechNode{};
  Assert(node != nullptr, 0, " Not enough memory to allocate PurMech", nullptr);
  auto* block = new MechPurchaseBlock;
  node->block = block;
  Assert(block != nullptr, 0, " Not enough memory for repair block ", nullptr);
  block->state = -1;
  addMech(node, a, 0);
  node->variant[0]->stock = aCount;
  addMech(node, w, 1);
  node->variant[1]->stock = wCount;
  addMech(node, j, 2);
  node->variant[2]->stock = jCount;
  if (aCount == 0) {
    if (wCount != 0) {
      block->state = 1;
    } else if (jCount != 0) {
      block->state = 2;
    } else {
      block->state = 0;
    }
  } else {
    block->state = 0;
  }
  block->init(node);
  node->next = head;
  head = node;
  ++count;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00720b40 ?modMech@PurMechList@@QAEJPADJJJ@Z
int32_t PurMechList::modMech(const char* a, int32_t aCount, int32_t jCount, int32_t wCount) {
  for (int32_t i = 0; i < count; ++i) {
    PurMechNode* node = nullptr;
    getMechInfo(i, node);
    if (std::strcmp(node->variant[0]->file, a) != 0) continue;
    node->variant[0]->stock += aCount;
    if (node->variant[0]->stock < 0) node->variant[0]->stock = 0;
    node->variant[1]->stock += wCount;
    if (node->variant[1]->stock < 0) node->variant[1]->stock = 0;
    node->variant[2]->stock += jCount;
    if (node->variant[2]->stock < 0) node->variant[2]->stock = 0;
    return 0;
  }
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x00720c40 ?removeMech@PurMechList@@QAEJE@Z (never called; preserved)
int32_t PurMechList::removeMech(uint8_t) { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x00720c50 ?getMechInfo@PurMechList@@QAEJJAAPAVPurMech@@@Z
int32_t PurMechList::getMechInfo(int32_t index, PurMechNode*& out) {
  if (count <= index) return -1;
  PurMechNode* node = head;
  for (; index > 0; --index) node = node->next;
  out = node;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00720c90 ?init@MechPurchaseBlock@@QAEXPAVPurMech@@@Z
void MechPurchaseBlock::init(PurMechNode* node) {
  picture = nullptr;
  mask = nullptr;
  mech = node;
  lObject::init(0, 0, 0x19a, 0x70, nullptr, logFields.purchaseScreen->lport());
  nameIndex = mech->variant[state]->nameIndex;
}

// MCX.EXE 2.99.7.2601 @ 0x00720d00 ?destroy@MechPurchaseBlock@@UAEXXZ
void MechPurchaseBlock::destroy() {
  mech = nullptr;
  freePort(picture);
  picture = nullptr;
  freePort(mask);
  mask = nullptr;
  for (char** text : {&weightClass, &armorClass, &speedClass}) {
    if (*text != nullptr) {
      logisticsHeap->free(*text);
      *text = nullptr;
    }
  }
  lObject::destroy();
}

namespace {
char* heapCopy(const char* text) {
  char* copy = static_cast<char*>(logisticsHeap->malloc(uint32_t(std::strlen(text) + 1)));
  std::memcpy(copy, text, std::strlen(text) + 1);
  return copy;
}

// 0x0071faf0's neighbors: the tonnage classes, in string ids 0x4f..0x52
uint32_t classString(float value, float low, float mid, float high) {
  if (low <= value) {
    if (mid <= value) return high <= value ? 0x52 : 0x51;
    return 0x50;
  }
  return 0x4f;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00721810 ?drawBackground@MechPurchaseBlock@@QAEXJ@Z
void MechPurchaseBlock::drawBackground(int32_t atRow) {
  char text[0x100];
  LogInvScreen* screen = logFields.purchaseScreen;
  lPort* art = newPort();
  lPort* work = newPort();
  lportValue = work;
  work->init(screen->infoPort[0]->width(), screen->infoPort[0]->height(), 1);
  screen->infoPort[0]->copyTo(work->frame(), 0, 0, 0);
  PurMechData** variants = mech->variant;
  PurMechData* v = variants[state];
  std::snprintf(text, sizeof text, "%slogart\\lspflma%02d.tga", artPath, v->nameIndex);
  art->init(text);
  art->copyTo(work->frame(), 5, 4, 1);
  art->destroy();
  std::snprintf(text, sizeof text, "%slogart\\lscdsm%02d.tga", artPath, v->nameIndex);
  art->init(text);
  art->copyTo(work->frame(), 0x13a, 6, 1);
  freePort(art);
  lPort* shape = picture;
  if (shape == nullptr) {
    shape = newPort();
    picture = shape;
    shape->init(0x4b, 100, 1);
    VFX_pane_wipe(shape->frame(), 0x10);
    VFX_shape_lookaside(logFields.lookasideArmor[0]);
    for (int32_t i = 0; i < 8; ++i)
      VFX_shape_translate_draw(shape->frame(), static_cast<const uint8_t*>(logFields.shapes510[v->nameIndex]), i + 0xb, 0, 0);
    VFX_shape_lookaside(logFields.lookasideInternal[0]);
    for (int32_t i = 0; i < 8; ++i)
      VFX_shape_translate_draw(shape->frame(), static_cast<const uint8_t*>(logFields.shapes510[v->nameIndex]), i, 0, 0);
  }
  lPort* temp = newPort();
  if (mask == nullptr) {
    lPort* body = newPort();
    mask = body;
    body->init(0x1e, 0x1e, 1);
    VFX_pane_wipe(body->frame(), 0x10);
    static const int32_t bodyTrans[8] = {7, 6, 4, 5, 0, 1, 2, 3};  // 0x00797758
    for (int32_t number : bodyTrans) AG_shape_draw(body->frame(), logFields.mechShapes[v->nameIndex], number, 3, 0);
  }
  shape->copyTo(work->frame(), 0xed, 6, 1);
  v = variants[state];
  cLoadString(thisInstance, classString(v->tonnage, 40.0f, 60.0f, 80.0f), text, 0xfe);
  weightClass = heapCopy(text);
  v = variants[state];
  {
    const float tons = v->armorTonnage;
    uint32_t id = tons > 2.0f ? (tons > 7.0f ? (tons > 12.0f ? (tons > 17.0f ? 0x66 : 0x51) : 0x65) : 0x4f) : 100;
    cLoadString(thisInstance, id, text, 0xfe);
    armorClass = heapCopy(text);
  }
  {
    int32_t sum = 0;
    for (int32_t i = 0; i < 8; ++i) sum += variants[state]->internal[i];
    uint32_t id = sum < 0x24 ? 100 : sum < 0x38 ? 0x4f : sum < 0x51 ? 0x65 : sum < 0x79 ? 0x51 : 0x66;
    cLoadString(thisInstance, id, text, 0xfe);
    speedClass = heapCopy(text);
  }
  char tons[0x20];
  cLoadString(thisInstance, 0x6e, tons, 0x1e);
  v = variants[state];
  std::snprintf(text, sizeof text, "%.0f %s", double(v->tonnage), tons);
  aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0x51, 0x23, reinterpret_cast<uint8_t*>(text), -1);
  aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0x51, 0x2c, reinterpret_cast<uint8_t*>(weightClass), -1);
  aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0xa7, 0x23, reinterpret_cast<uint8_t*>(armorClass), -1);
  aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0xa7, 0x2c, reinterpret_cast<uint8_t*>(speedClass), -1);
  std::snprintf(text, sizeof text, "%d m/s", int32_t(v->maxRunSpeed));
  aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0x51, 0x35, reinterpret_cast<uint8_t*>(text), -1);
  setBar();
  // range[3] +0x74
  // FIX (A): docs/fixes.md (MechPurchaseBlock): the original's three index arrays hold 49 entries.
  int32_t shorts[256], mediums[256], longs[256];
  int32_t shortCount = 0, mediumCount = 0, longCount = 0;
  int32_t ammo = 0;
  int32_t position = 0;
  for (LogInventoryItem* item = v->inventory->head; item != nullptr; item = item->next, ++position) {
    const MasterComponent& m = master(item->masterId);
    if (m.form == 0xb) {
      ammo = item->count;
    } else if (m.form == 7 || m.form == 8 || m.form == 9 || m.form == 6) {
      if (!(m.weapon.range[3] >= 76.0f)) {
        if (shortCount < 256) shorts[shortCount++] = position;
      } else if (!(m.weapon.range[3] >= 151.0f)) {
        if (mediumCount < 256) mediums[mediumCount++] = position;
      } else {
        if (longCount < 256) longs[longCount++] = position;
      }
    }
  }
  int32_t line = 0;
  const auto writeItem = [&](const LogInventoryItem* item) {
    std::snprintf(text, sizeof text, "%d %s", item->count, item->name);
    const int32_t y = (guiFonts.greenFont->height() + 1) * line + 4;
    aFont::writeString(guiFonts.greenFont, work->frame(), 0x14a, y, reinterpret_cast<uint8_t*>(text), -1);
    ++line;
  };
  for (int32_t i = 0; i < shortCount; ++i) writeItem(v->inventory->getItemInfo(shorts[i]));
  for (int32_t i = 0; i < mediumCount; ++i) writeItem(v->inventory->getItemInfo(mediums[i]));
  for (int32_t i = 0; i < longCount; ++i) writeItem(v->inventory->getItemInfo(longs[i]));
  for (LogInventoryItem* item = v->inventory->head; item != nullptr; item = item->next) {
    const int32_t form = master(item->masterId).form;
    if (form == 2 || form == 0x10 || form == 0x11) writeItem(item);
  }
  uint32_t ammoString = 0;
  bool ammoText = true;
  if (ammo == 0) {
    ammoString = 0x6c;
  } else {
    switch ((ammo * 2) / 3) {
      case 0:
      case 1: ammoString = 0x56; break;
      case 2:
      case 3: ammoString = 0x55; break;
      case 4: ammoString = 0x50; break;
      case 5: ammoString = 0x6d; break;
      default: ammoText = false; break;
    }
  }
  if (ammoText) cLoadString(thisInstance, ammoString, text, 0xfe);
  aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0xa7, 0x35, reinterpret_cast<uint8_t*>(text), -1);
  // 0x007811c0
  const int32_t h = crt_ftol(double(variants[state]->battleValue) * 5.55247084952804e-05 * 80.0);
  PANE* pane = work->frame();
  VFX_line_draw(pane, 0xdb, 0x58, 0xdf, 0x58, 0, 0xe5);
  const int32_t top = 0x57 - h;
  VFX_line_draw(pane, 0xda, top, 0xe0, top, 0, 0xe3);
  const int32_t base = 0x58 - h;
  VFX_line_draw(pane, 0xda, 0x57, 0xda, base, 0, 0xe3);
  VFX_line_draw(pane, 0xe0, 0x57, 0xe0, base, 0, 0xe5);
  for (int32_t x = 0xdb; x <= 0xdf; ++x) VFX_line_draw(pane, x, 0x57, x, base, 0, 0xe4);
  VFX_line_draw(pane, 0xdb, 0x56 - h, 0xdf, 0x56 - h, 0, 0x10);
  VFX_pixel_write(pane, 0xdf, 0x57, 0xe5);
  VFX_pixel_write(pane, 0xdb, base, 0xe3);
  VFX_pixel_write(pane, 0xda, top, 0x10);
  VFX_pixel_write(pane, 0xe0, top, 0x10);
  lPort* display = nullptr;
  screen->pane->getDisplayPort(display);
  VFX_pane_copy(work->frame(), 0, 0, display->frame(), 0, height() * atRow, -1);
  freePort(work);
  lportValue = nullptr;
  screen->pane->getDisplayPort(display);
  const int32_t s = state;
  PurMechNode* node = mech;
  const int32_t rowY = atRow * 0x70;
  if (s == 0) {
    std::snprintf(text, sizeof text, "%slogart\\lspflma%02d.tga", artPath, v->nameIndex);
    temp->init(text);
    temp->copyTo(display->frame(), 5, rowY + 4, 1);
    temp->destroy();
    std::snprintf(text, sizeof text, "%slogart\\lspbim04.tga", artPath);
  } else {
    std::snprintf(text, sizeof text, node->variant[0]->stock == 0 ? "%slogart\\lspbim07.tga" : "%slogart\\lspbim01.tga", artPath);
  }
  temp->init(text);
  temp->copyTo(display->frame(), 0x9a, rowY + 5, 1);
  if (s == 2) {
    std::snprintf(text, sizeof text, "%slogart\\lspflmj%02d.tga", artPath, v->nameIndex);
    temp->init(text);
    temp->copyTo(display->frame(), 5, rowY + 4, 1);
    temp->destroy();
    std::snprintf(text, sizeof text, "%slogart\\lspbim06.tga", artPath);
  } else {
    std::snprintf(text, sizeof text, node->variant[2]->stock == 0 ? "%slogart\\lspbim09.tga" : "%slogart\\lspbim03.tga", artPath);
  }
  temp->init(text);
  temp->copyTo(display->frame(), 0xbe, rowY + 5, 1);
  if (s == 1) {
    std::snprintf(text, sizeof text, "%slogart\\lspflmw%02d.tga", artPath, v->nameIndex);
    temp->init(text);
    temp->copyTo(display->frame(), 5, rowY + 4, 1);
    temp->destroy();
    std::snprintf(text, sizeof text, "%slogart\\lspbim05.tga", artPath);
  } else {
    std::snprintf(text, sizeof text, node->variant[1]->stock == 0 ? "%slogart\\lspbim08.tga" : "%slogart\\lspbim02.tga", artPath);
  }
  temp->init(text);
  temp->copyTo(display->frame(), 0xac, rowY + 5, 1);
  temp->destroy();
  v = node->variant[s];
  if (v->stock != 0) {
    VFX_pane_copy(mask->frame(), 0, 0, display->frame(), 7, rowY + 0x22, -1);
  } else {
    std::snprintf(text, sizeof text, "%slogart\\lspfdm%02d.tga", artPath, v->nameIndex);
    if (s == 0) {
      std::snprintf(text, sizeof text, "%slogart\\lspfdma%02d.tga", artPath, v->nameIndex);
    } else if (s == 1) {
      std::snprintf(text, sizeof text, "%slogart\\lspfdmw%02d.tga", artPath, v->nameIndex);
    } else if (s == 2) {
      std::snprintf(text, sizeof text, "%slogart\\lspfdmj%02d.tga", artPath, v->nameIndex);
    }
    temp->init(text);
    temp->copyTo(display->frame(), 5, rowY + 4, 1);
    temp->destroy();
    lPort* a = newPort();
    lPort* b = newPort();
    a->init(0x1e, 0x1e, 1);
    VFX_pane_wipe(a->frame(), 0x10);
    VFX_pane_copy(a->frame(), 0, 0, display->frame(), 7, rowY + 0x22, -1);
    a->destroy();
    a->init(0x4b, 100, 1);
    VFX_pane_wipe(a->frame(), 0x10);
    VFX_pane_copy(a->frame(), 0, 0, display->frame(), 0xed, rowY + 5, -1);
    a->destroy();
    AG_shape_draw(display->frame(), logFields.shapes510[v->nameIndex], 0x13, 0xed, rowY + 6);
    freePort(b);
    freePort(a);
  }
  if (v->stock < 0) {
    char format[0x100];
    cLoadString(thisInstance, 0x385, format, 0xfe);
    std::snprintf(text, sizeof text, format, v->stock);
  } else {
    std::snprintf(text, sizeof text, "%d", v->stock);
  }
  aFont::writeString(guiFonts.yellowDropFont, display->frame(), 0x29, rowY + 0x12, reinterpret_cast<uint8_t*>(text), -1);
  std::snprintf(text, sizeof text, "%d", v->cost);
  aFont::writeString(guiFonts.yellowDropFont, display->frame(), 0x52, rowY + 0x12, reinterpret_cast<uint8_t*>(text), -1);
  v = node->variant[s];
  if (v->description == nullptr && v->descIndex >= 0) v->loadDescription(v->descIndex);
  if (node->variant[s]->description != nullptr) {
    temp->destroy();
    temp->init(0xc6, 0x25, 1);
    VFX_pane_wipe(temp->frame(), 0xff);
    char* description = node->variant[s]->description;
    description[3] = '9';
    application->smuti.process(reinterpret_cast<uint8_t*>(description), temp, 0, 0);
    temp->copyTo(display->frame(), 6, rowY + 0x44, 1);
  }
  freePort(temp);
}

// MCX.EXE 2.99.7.2601 @ 0x00720dd0 ?handleEvent@MechPurchaseBlock@@UAEXPAVaEvent@@@Z
void MechPurchaseBlock::handleEvent(aEvent* event) {
  MechPurchaseDrag& drag = mechPurchaseDrag;
  const int32_t localX = event->x - globalX();
  const int32_t localY = event->y - globalY();
  if (logFields.currentScreen == logFields.labScreen) return;
  LogInvScreen* screen = logFields.purchaseScreen;
  const auto sample = [](uint32_t id) { logGenHooks.playSample(id); };
  const auto inRect = [&](int32_t left, int32_t top, int32_t right, int32_t bottom) {
    return localX >= left && localX < right && localY >= top && localY < bottom;
  };
  bool hover = drag.dragging == 0;
  if (parent != nullptr && drag.dragging == 0 && drag.pressed == 0 && (event->type == 8 || event->type == 9)) {
    parent->handleEvent(event);
    return;
  }
  if (hover && event->key == 0) {
    char text[0x100];
    uint32_t id = 0x30;
    if (inRect(0x9a, 5, 0xab, 0x15)) id = 0x44;
    else if (inRect(0xac, 5, 0xbd, 0x15)) id = 0x45;
    else if (inRect(0xbe, 5, 0xd0, 0x15)) id = 0x46;
    else if (inRect(0xd9, 5, 0xe1, 0x6a)) id = 0x37;
    cLoadString(thisInstance, id, text, 0xfe);
    logFields.ticker->setString(text);
  }
  const auto dropIcon = [&]() {
    if (logFields.dragIcon != nullptr) delete logFields.dragIcon;
    logFields.dragIcon = nullptr;
  };
  const auto message = [&](uint32_t id) {
    char text[0x100];
    cLoadString(thisInstance, id, text, 0xfe);
    invBlockDialog(kText, 0, 0, 0, text);
    invBlockDialog(kTwoButton, 0);
    invBlockDialog(kClearRoutine);
    invBlockDialog(kOkButton);
    invBlockDialog(kReusableActivate);
  };
  switch (event->type) {
    case 1:
      if (drag.pressed != 0) return;
      [[fallthrough]];
    case 3: {
      if (drag.dragging != 0) return;
      if (purchaseBlockHooks.checkMaxUnits != nullptr && purchaseBlockHooks.checkMaxUnits() != 0) return;
      if (localX > 0x9a && localX < 0xd0 && localY > 5 && localY < 0x16) {
        state = localX < 0xac ? 0 : localX < 0xbe ? 1 : 2;
        drawBackground(row);
        sample(0xf);
        return;
      }
      if (globalX() <= event->x && event->x <= globalX() + width() && globalY() <= event->y &&
          event->y <= globalY() + height() && mech->variant[state]->stock != 0) {
        if (event->type == 1) drag.dragging = 1;
        else drag.pressed = 1;
        sample(0x35);
        application->showCursor(0);
        application->grab(this);
        drag.x = event->x - 0x10;
        drag.y = event->y - 0x10;
        auto* icon = new DragIcon;
        logFields.dragIcon = icon;
        icon->lObject::init(drag.x, drag.y, 0x20, 0x20, nullptr, nullptr);
        lPort* display = nullptr;
        screen->pane->getDisplayPort(display);
        VFX_pane_copy(display->frame(), 6, row * 0x70 + 0x21, icon->lport()->frame(), 0, 0, -1);
        VFX_line_draw(icon->lport()->frame(), 0, 0, 0x1f, 0, 0, 0xea);
        VFX_line_draw(icon->lport()->frame(), 0, 1, 0, 0x1e, 0, 0xea);
        VFX_line_draw(icon->lport()->frame(), 0x1f, 1, 0x1f, 0x1e, 0, 0xea);
        VFX_line_draw(icon->lport()->frame(), 0, 0x1f, 0x1f, 0x1f, 0, 0xea);
        screen->addChild(icon);
        icon->ShowGUIWindow(-1);
        icon->setDepth(100);
        icon->moveTo(drag.x, drag.y, 0);
        return;
      }
      sample(0x33);
      return;
    }
    case 4:
      if (drag.pressed != 0) return;
      [[fallthrough]];
    case 6: {
      if (drag.dragging != 0 && event->type == 6) return;
      if (application->grabbedObject() == nullptr) return;
      application->showCursor(1);
      application->release();
      drag.pressed = 0;
      drag.dragging = 0;
      dropIcon();
      if (event->type != 6) {
        LogInvScreen* lab = labScreen();
        ScrollPane* list = screen->inventoryPane;
        if (list->globalX() < event->x && event->x < list->globalX() - 0xd + lab->inventoryPane->width() &&
            list->globalY() < event->y && event->y < list->globalY() + lab->inventoryPane->height()) {
        } else {
          ScrollPane* pane = screen->pane;
          if (pane->globalX() < event->x && event->x < pane->globalX() - 0xd + lab->pane->width() && pane->globalY() < event->y &&
              event->y < lab->pane->height() + pane->globalY()) {
            sample(0x34);
            return;
          }
          sample(0x33);
          return;
        }
      }
      PurMechData* v = mech->variant[state];
      if (ResourcePoints < v->cost) {
        sample(0x33);
        message(0x4d);
        return;
      }
      sample(0x34);
      char tonnage[0x100], title[0x100];
      cLoadString(thisInstance, classString(v->tonnage, 40.0f, 60.0f, 80.0f), tonnage, 0xfe);
      globalPurchaseMechBlock = this;
      std::snprintf(title, sizeof title, "%.0f Ton %s 'Mech", double(v->tonnage), tonnage);
      int32_t units = 0x32 - logFields.vehiclesB->count - logFields.mechsB->count - logFields.vehiclesA->count - logFields.mechsA->count;
      if (v->stock < units && v->stock > -1) units = v->stock;
      invBlockDialog(kPurchaseInit, 0, v->cost, units, v->name, title, mask);
      invBlockDialog(kSetPort);
      invBlockDialog(kSetCallback, kMechPurchaseCallback);
      invBlockDialog(kActivate);
      return;
    }
    case 7:
      if (drag.dragging != 0) {
        drag.x = event->x - 0xf;
        drag.y = event->y - 0xf;
        logFields.dragIcon->moveTo(drag.x, drag.y, 0);
      }
      return;
    default: return;
  }
}


// MCX.EXE 2.99.7.2601 @ 0x00722d70 ?init@PurVehicleList@@QAEXXZ
void PurVehicleList::init() {
  head = nullptr;
  count = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00722d80 ?destroy@PurVehicleList@@QAEXXZ
void PurVehicleList::destroy() {
  while (head != nullptr) {
    PurVehicleNode* node = head;
    head = node->next;
    PurVehicleData* data = node->data;
    if (data != nullptr) {
      if (data->name != nullptr) {
        logisticsHeap->free(data->name);
        data->name = nullptr;
      }
      if (data->inventory != nullptr) {
        data->inventory->destroy();
        delete data->inventory;
        data->inventory = nullptr;
      }
      if (data->description != nullptr) {
        logisticsHeap->free(data->description);
        data->description = nullptr;
      }
    }
    if (node->block != nullptr) {
      delete node->block;
      node->block = nullptr;
    }
    delete data;
    heapObjectDelete(logisticsHeap, node);
  }
  head = nullptr;
  count = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00722e60 ?modVehicle@PurVehicleList@@QAEJPADJ@Z
int32_t PurVehicleList::modVehicle(const char* name, int32_t delta) {
  for (int32_t i = 0; i < count; ++i) {
    PurVehicleNode* node = nullptr;
    getVehicleInfo(i, node);
    if (std::strcmp(node->data->file, name) == 0) {
      node->data->stock += delta;
      if (node->data->stock < 0) node->data->stock = 0;
      return 0;
    }
  }
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x007237a0 ?removeVehicle@PurVehicleList@@QAEJE@Z (never called; preserved)
int32_t PurVehicleList::removeVehicle(uint8_t) { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x007237b0 ?getVehicleInfo@PurVehicleList@@QAEJJAAPAVPurVehicle@@@Z
int32_t PurVehicleList::getVehicleInfo(int32_t index, PurVehicleNode*& out) {
  if (count <= index) return -1;
  PurVehicleNode* node = head;
  for (; index > 0; --index) node = node->next;
  out = node;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x007273d0 ?calcVehicleCost@PurVehicle@@QAEXXZ
void PurVehicleNode::calcVehicleCost() {
  PurVehicleData* d = data;
  d->cost = d->points;
  for (LogInventoryItem* item = d->inventory->head; item != nullptr; item = item->next)
    d->cost += master(item->masterId).resourcePoints * item->count;
}

// MCX.EXE 2.99.7.2601 @ 0x00727410 ?loadDescription@PurVehicleData@@QAEXJ@Z
void PurVehicleData::loadDescription(int32_t index) {
  if (index < 0 || description != nullptr) return;
  auto* file = new FitIniFile;
  char buffer[1024];
  std::snprintf(buffer, sizeof buffer, "%s%s", objectPath, objectDesc);
  uint32_t result = uint32_t(file->open(buffer, READ, 0x32));
  Assert(result == 0, result, "Could not open description file", nullptr);
  std::snprintf(buffer, sizeof buffer, "Desc%d", descIndex);
  if (file->seekBlock(buffer) == 0) {
    result = uint32_t(file->readIdString("DescString", buffer, 0x3ff));
    Assert(result == 0 || result == 0xfada0003, result, "Could not read description string", nullptr);
    const size_t length = std::strlen(buffer);
    char* text = static_cast<char*>(logisticsHeap->malloc(uint32_t(length + 4 + 1)));
    description = text;
    std::snprintf(text, length + 5, "%%fc4%s", buffer);
    text[length + 4] = 0;
  }
  delete file;
}

// MCX.EXE 2.99.7.2601 @ 0x00722f00 ?addVehicle@PurVehicleList@@QAEJPADJ@Z
int32_t PurVehicleList::addVehicle(const char* name, int32_t stock) {
  FullPathFileName path;
  path.init(profilePath, name, ".fit");
  auto* file = new FitIniFile;
  Assert(file != nullptr, 0, " no RAM for scenario file ", nullptr);
  if (file->open(path.fullName, READ, 0x32) != 0) {
    path.init(profilePath, name, ".fit");
    if (file->open(path.fullName, READ, 0x32) != 0) {
      path.init(saveTempPath, name, ".fit");
      const uint32_t opened = uint32_t(file->open(path.fullName, READ, 0x32));
      Assert(opened == 0, opened, " could not open vehicle file in scenario ", nullptr);
    }
  }
  auto* node = static_cast<PurVehicleNode*>(heapObjectNew(logisticsHeap, sizeof(PurVehicleNode), 0xc));
  Assert(node != nullptr, 0, "Not enough memory for LogVehicle", nullptr);
  std::memset(static_cast<void*>(node), 0, sizeof(PurVehicleNode));
  auto* data = new PurVehicleData;
  std::memset(static_cast<void*>(data), 0, sizeof(PurVehicleData));
  node->data = data;
  uint32_t result = 0;
  if (file->seekBlock("General") != 0) {
    // FIX (A): docs/fixes.md (PurVehicleList)
    file->seek(0, 0);
    int32_t records = file->readLong();
    uint8_t scratch[0xd0];
    uint8_t text[0x100];
    for (; records > 0 && file->eof() == 0; --records) {
      file->read(scratch, 0xd0);
      int32_t length = 0;
      do {
        text[length] = file->readByte();
        if (text[length] == 0) break;
        ++length;
      } while (length < 0x100);
      char* copy = static_cast<char*>(logisticsHeap->malloc(uint32_t(length + 1)));
      data->name = copy;
      Assert(copy != nullptr, 0, "Not enough memory for LogVehicle name", nullptr);
      std::memcpy(copy, text, size_t(length));
      copy[length] = 0;
      length = 0;
      do {
        text[length] = file->readByte();
        if (text[length] == 0) break;
        ++length;
      } while (length < 0x100);
    }
    return 0;
  }
  result = uint32_t(file->seekBlock("Header"));
  if (result != 0) Assert(0, result, "Could not find Header block in vehicle file", nullptr);
  char fileType[0x80];
  result = uint32_t(file->readIdString("FileType", fileType, 0x7f));
  Assert(result == 0, result, "Could not read filetype in vehicle file", nullptr);
  Assert(std::strcmp(fileType, "GroundVehicleProfile") == 0, 0, "File is not a vehicle file", nullptr);
  result = uint32_t(file->seekBlock("General"));
  Assert(result == 0, result, "Could not find General block in vehicle file", nullptr);
  result = uint32_t(file->readIdLong("NameIndex", data->nameIndex));
  Assert(result == 0, result, "Could not read nameIndex in vehicle profile", nullptr);
  result = uint32_t(file->readIdFloat("CurTonnage", data->tonnage));
  Assert(result == 0, result, "Could not read CurTonnage in vehicle file", nullptr);
  if (file->readIdLong("ResourcePoints", data->points) != 0) data->points = 100;
  data->descIndex = -1;
  data->description = nullptr;
  file->readIdLong("DescIndex", data->descIndex);
  data->loadDescription(data->descIndex);
  char text[0x80];
  cLoadString(thisInstance, uint32_t(data->descIndex + 700), text, 0x7f);
  data->name = heapCopy(text);
  result = uint32_t(file->seekBlock("Engine"));
  Assert(result == 0, result, "Could not find engine block in vehicle file", nullptr);
  result = uint32_t(file->readIdUChar("MaxMoveSpeed", data->maxMoveSpeed));
  Assert(result == 0, result, "Could not read MaxMoveSpeed in vehicle file", nullptr);
  result = uint32_t(file->seekBlock("Armor"));
  Assert(result == 0, result, "Could not find armor block in vehicle file", nullptr);
  result = uint32_t(file->readIdFloat("Tonnage", data->armorTonnage));
  Assert(result == 0, result, "Could not read Tonnage in vehicle file", nullptr);
  result = uint32_t(file->seekBlock("InventoryInfo"));
  Assert(result == 0, result, "Could not find InventoryInfo block in vehicle file", nullptr);
  result = uint32_t(file->readIdUChar("NumOther", data->numOther));
  Assert(result == 0, result, "Could not read NumOther in vehicle file", nullptr);
  result = uint32_t(file->readIdUChar("NumWeapons", data->numWeapons));
  Assert(result == 0, result, "Could not read NumWeapons in vehicle file", nullptr);
  result = uint32_t(file->readIdUChar("NumAmmo", data->numAmmo));
  Assert(result == 0, result, "Could not read NumAmmo in vehicle file", nullptr);
  data->inventory = new InventoryList;
  Assert(data->inventory != nullptr, result, "invalid vehicle file: no inventory", nullptr);
  const int32_t others = data->numOther;
  const int32_t weaponsEnd = data->numWeapons + others;
  int32_t item = 0;
  char block[0x80];
  uint8_t masterId = 0;
  for (; item < others; ++item) {
    std::snprintf(block, sizeof block, "Item:%d", item);
    result = uint32_t(file->seekBlock(block));
    Assert(result == 0, result, "Could not find 'other' inventory block in vehicle file", nullptr);
    result = uint32_t(file->readIdUChar("MasterID", masterId));
    Assert(result == 0, result, "Could not read MasterID in 'other' inventory block in vehicle file", nullptr);
    LogInventoryStat* stat = data->inventory->createStat(uint8_t(item), 0, 0, 0, 0, 1, 0xff);
    data->inventory->addItem(masterId, stat, -1);
  }
  for (; item < weaponsEnd; ++item) {
    std::snprintf(block, sizeof block, "Item:%d", item);
    result = uint32_t(file->seekBlock(block));
    Assert(result == 0, result, "Could not find 'weapon' inventory block in vehicle file", nullptr);
    result = uint32_t(file->readIdUChar("MasterID", masterId));
    Assert(result == 0, result, "Could not read MasterID in 'weapon' inventory block in vehicle file", nullptr);
    uint8_t faces = 0;
    result = uint32_t(file->readIdUChar("FacesForward", faces));
    Assert(result == 0, result, "Could not read FacesForward in 'weapon' inventory block in vehicle file", nullptr);
    LogInventoryStat* stat = data->inventory->createStat(uint8_t(item), 0, 0, faces, 0, 1, 0xff);
    data->inventory->addItem(masterId, stat, -1);
  }
  for (; item < others + data->numAmmo + data->numWeapons; ++item) {
    std::snprintf(block, sizeof block, "Item:%d", item);
    result = uint32_t(file->seekBlock(block));
    Assert(result == 0, result, "Could not find 'ammo' inventory block in vehicle file", nullptr);
    result = uint32_t(file->readIdUChar("MasterID", masterId));
    Assert(result == 0, result, "Could not read MasterID in 'ammo' inventory block in vehicle file", nullptr);
    int32_t amount = 0;
    if (file->readIdLong("Amount", amount) != 0) {
      uint8_t byteAmount = 0;
      result = uint32_t(file->readIdUChar("Amount", byteAmount));
      Assert(result == 0, result, "Could not read amount in 'ammo' inventory block in vehicle file", nullptr);
      amount = byteAmount;
    }
    LogInventoryStat* stat = data->inventory->createStat(uint8_t(item), 0, 0, 0, 0, int16_t(amount), 0xff);
    data->inventory->addItem(masterId, stat, -1);
  }
  data->stock = stock;
  std::strncpy(data->file, name, 9);
  auto* vehicleBlock = new VehiclePurchaseBlock;
  node->block = vehicleBlock;
  vehicleBlock->init(node);
  node->calcVehicleCost();
  PurVehicleNode* at = head;
  PurVehicleNode* before = nullptr;
  if (at == nullptr) {
    head = node;
  } else {
    do {
      if (node->data->tonnage <= at->data->tonnage) break;
      before = at;
      at = at->next;
    } while (at != nullptr);
    if (before == nullptr) head = node;
    else before->next = node;
  }
  node->next = at;
  ++count;
  file->close();
  delete file;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x007237f0 ?init@VehiclePurchaseBlock@@QAEXPAVPurVehicle@@@Z
void VehiclePurchaseBlock::init(PurVehicleNode* node) {
  picture = nullptr;
  vehicle = node;
  lObject::init(0, 0, 0x19a, 0x70, nullptr, logFields.purchaseScreen->lport());
  PurVehicleData* d = vehicle->data;
  nameIndex = d->nameIndex;
  char text[0x100];
  cLoadString(thisInstance, classString(d->tonnage, 40.0f, 60.0f, 80.0f), text, 0xf);
  weightClass = heapCopy(text);
  const float tons = d->armorTonnage;
  uint32_t id = tons > 2.0f ? (tons > 7.0f ? (tons > 12.0f ? (tons > 17.0f ? 0x66 : 0x51) : 0x65) : 0x4f) : 100;
  cLoadString(thisInstance, id, text, 0xf);
  armorClass = heapCopy(text);
}

// MCX.EXE 2.99.7.2601 @ 0x00723a10 ?destroy@VehiclePurchaseBlock@@UAEXXZ
void VehiclePurchaseBlock::destroy() {
  lportValue = nullptr;
  vehicle = nullptr;
  logisticsHeap->free(weightClass);
  weightClass = nullptr;
  logisticsHeap->free(armorClass);
  armorClass = nullptr;
  if (picture != nullptr) {
    picture->destroy();
    delete picture;
    picture = nullptr;
  }
  lObject::destroy();
}


// MCX.EXE 2.99.7.2601 @ 0x00724270 ?drawBackground@VehiclePurchaseBlock@@QAEXJ@Z
void VehiclePurchaseBlock::drawBackground(int32_t atRow) {
  char text[0x100];
  LogInvScreen* screen = logFields.purchaseScreen;
  lPort* temp = newPort();
  lPort* work = newPort();
  lportValue = work;
  work->init(screen->infoPort[3]->width(), screen->infoPort[3]->height(), 1);
  screen->infoPort[3]->copyTo(work->frame(), 0, 0, 0);
  char label[0x100];
  cLoadString(thisInstance, 0x6e, label, 0xfe);
  PurVehicleData* d = vehicle->data;
  std::snprintf(text, sizeof text, "%.0f %s", double(d->tonnage), label);
  aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0x52, 0x24, reinterpret_cast<uint8_t*>(text), -1);
  aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0x52, 0x2d, reinterpret_cast<uint8_t*>(weightClass), -1);
  aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0xa7, 0x24, reinterpret_cast<uint8_t*>(armorClass), -1);
  std::snprintf(text, sizeof text, "%d m/s", int32_t(d->maxMoveSpeed));
  aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0x52, 0x36, reinterpret_cast<uint8_t*>(text), -1);
  // FIX (A): docs/fixes.md (VehiclePurchaseBlock): the original's three index arrays hold 49 entries.
  int32_t shorts[256], mediums[256], longs[256];
  int32_t shortCount = 0, mediumCount = 0, longCount = 0;
  InventoryList* list = d->inventory;
  int32_t position = 0;
  for (LogInventoryItem* item = list->head; item != nullptr; item = item->next, ++position) {
    const MasterComponent& m = master(item->masterId);
    if (m.form == 7 || m.form == 8 || m.form == 9 || m.form == 6) {
      if (!(m.weapon.range[3] >= 76.0f)) {
        if (shortCount < 256) shorts[shortCount++] = position;
      } else if (!(m.weapon.range[3] >= 151.0f)) {
        if (mediumCount < 256) mediums[mediumCount++] = position;
      } else {
        if (longCount < 256) longs[longCount++] = position;
      }
    }
  }
  int32_t line = 0;
  const auto writeItem = [&](const LogInventoryItem* item) {
    std::snprintf(text, sizeof text, "%d %s", item->count, item->name);
    const int32_t y = (guiFonts.greenFont->height() + 1) * line + 4;
    aFont::writeString(guiFonts.greenFont, work->frame(), 0x14a, y, reinterpret_cast<uint8_t*>(text), -1);
    ++line;
  };
  for (int32_t i = 0; i < shortCount; ++i) writeItem(list->getItemInfo(shorts[i]));
  for (int32_t i = 0; i < mediumCount; ++i) writeItem(list->getItemInfo(mediums[i]));
  for (int32_t i = 0; i < longCount; ++i) writeItem(list->getItemInfo(longs[i]));
  for (LogInventoryItem* item = list->head; item != nullptr; item = item->next) {
    const int32_t form = master(item->masterId).form;
    if (form == 2 || form == 0x10 || form == 0x11) writeItem(item);
  }
  if (d->stock == 0) {
    const int32_t index = d->nameIndex;
    std::snprintf(text, sizeof text, "%slogart\\lspfdv%02d.tga", artPath, index);
    temp->init(text);
    temp->copyTo(work->frame(), 5, 4, 1);
    temp->destroy();
    temp->init(0x4b, 100, 1);
    VFX_pane_wipe(temp->frame(), 0x10);
    temp->copyTo(work->frame(), 0xed, 6, -1);
    AG_shape_draw(work->frame(), logFields.shapes570[index], 6, 0xed, 6);
    aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0x25, 0x12, reinterpret_cast<uint8_t*>(const_cast<char*>("0")), -1);
  } else {
    const int32_t index = d->nameIndex;
    std::snprintf(text, sizeof text, "%slogart\\lspflv%02d.tga", artPath, index);
    temp->init(text);
    temp->copyTo(work->frame(), 5, 4, 1);
    if (picture != nullptr) {
      picture->destroy();
      delete picture;
    }
    lPort* shape = newPort();
    picture = shape;
    shape->init(0x4b, 100, 1);
    VFX_pane_wipe(shape->frame(), 0x10);
    VFX_shape_lookaside(logFields.lookasideInternal[0]);
    for (int32_t i = 0; i < 5; ++i)
      VFX_shape_translate_draw(shape->frame(), static_cast<const uint8_t*>(logFields.shapes570[index]), i, 0, 0);
    shape->copyTo(work->frame(), 0xed, 6, 1);
    shape->destroy();
    delete shape;
    lPort* body = newPort();
    picture = body;
    body->init(0x1e, 0x1e, 1);
    VFX_pane_wipe(body->frame(), 0x10);
    for (int32_t i = 0; i < 5; ++i) {
      AG_shape_draw(work->frame(), logFields.vehicleShapes[index], i, 9, 0x22);
      AG_shape_draw(body->frame(), logFields.vehicleShapes[index], i, 4, 0);
    }
    if (d->stock < 1) {
      cLoadString(thisInstance, 0x385, text, 0xfe);
      aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0x25, 0x12, reinterpret_cast<uint8_t*>(text), -1);
    } else {
      std::snprintf(text, sizeof text, "%d", d->stock);
      aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0x25, 0x12, reinterpret_cast<uint8_t*>(text), -1);
    }
  }
  std::snprintf(text, sizeof text, "%d", d->cost);
  aFont::writeString(guiFonts.yellowDropFont, work->frame(), 0x52, 0x12, reinterpret_cast<uint8_t*>(text), -1);
  if (d->description != nullptr) {
    temp->destroy();
    temp->init(0xc6, 0x26, 1);
    VFX_pane_wipe(temp->frame(), 0xff);
    d->description[3] = '9';
    application->smuti.process(reinterpret_cast<uint8_t*>(d->description), temp, 0, 0);
    temp->copyTo(work->frame(), 6, 0x43, 1);
  }
  VFX_pane_copy(work->frame(), 0, 0, screen->vehiclePort->frame(), 0, height() * atRow, -1);
  freePort(temp);
  freePort(work);
}

// MCX.EXE 2.99.7.2601 @ 0x00723aa0 ?handleEvent@VehiclePurchaseBlock@@UAEXPAVaEvent@@@Z
void VehiclePurchaseBlock::handleEvent(aEvent* event) {
  VehiclePurchaseDrag& drag = vehiclePurchaseDrag;
  const int32_t localX = event->x - globalX();
  const int32_t localY = event->y - globalY();
  if (logFields.currentScreen == logFields.labScreen) return;
  LogInvScreen* screen = logFields.purchaseScreen;
  const auto sample = [](uint32_t id) { logGenHooks.playSample(id); };
  if (parent != nullptr && drag.dragging == 0 && drag.pressed == 0 && (event->type == 8 || event->type == 9)) {
    parent->handleEvent(event);
    return;
  }
  const auto message = [&](uint32_t id) {
    char text[0x100];
    cLoadString(thisInstance, id, text, 0xfe);
    invBlockDialog(kText, 0, 0, 0, text);
    invBlockDialog(kTwoButton, 0);
    invBlockDialog(kClearRoutine);
    invBlockDialog(kOkButton);
    invBlockDialog(kReusableActivate);
  };
  const int32_t type = event->type;
  switch (type) {
    case 1:
      if (drag.pressed != 0) return;
      [[fallthrough]];
    case 3: {
      if ((drag.dragging != 0 && type == 3) ||
          (purchaseBlockHooks.checkMaxUnits != nullptr && purchaseBlockHooks.checkMaxUnits() != 0))
        return;
      if (((localX < 0x94 || localX > 0xc9) || (localY < 5 || localY > 0x15)) && globalX() <= event->x &&
          event->x <= globalX() + width() && globalY() <= event->y && event->y <= globalY() + height() &&
          vehicle->data->stock != 0) {
        if (type == 1) drag.dragging = 1;
        else drag.pressed = 1;
        sample(0x35);
        application->showCursor(0);
        application->grab(this);
        drag.x = event->x - 0x10;
        drag.y = event->y - 0x10;
        auto* icon = new DragIcon;
        logFields.dragIcon = icon;
        icon->lObject::init(drag.x, drag.y, 0x20, 0x20, nullptr, nullptr);
        lPort* display = nullptr;
        screen->pane->getDisplayPort(display);
        VFX_pane_copy(display->frame(), 6, row * 0x70 + 0x21, icon->lport()->frame(), 0, 0, -1);
        VFX_line_draw(icon->lport()->frame(), 0, 0, 0x1f, 0, 0, 0xea);
        VFX_line_draw(icon->lport()->frame(), 0, 1, 0, 0x1e, 0, 0xea);
        VFX_line_draw(icon->lport()->frame(), 0x1f, 1, 0x1f, 0x1e, 0, 0xea);
        VFX_line_draw(icon->lport()->frame(), 0, 0x1f, 0x1f, 0x1f, 0, 0xea);
        screen->addChild(icon);
        icon->ShowGUIWindow(-1);
        icon->setDepth(100);
        icon->moveTo(drag.x, drag.y, 0);
        return;
      }
      break;
    }
    case 4:
      if (drag.pressed != 0) return;
      [[fallthrough]];
    case 6: {
      if (drag.dragging != 0 && type == 6) return;
      drag.pressed = 0;
      if (application->grabbedObject() == nullptr) return;
      application->release();
      application->showCursor(1);
      drag.dragging = 0;
      if (logFields.dragIcon != nullptr) delete logFields.dragIcon;
      logFields.dragIcon = nullptr;
      bool buy = type == 6;
      if (!buy) {
        LogInvScreen* lab = labScreen();
        ScrollPane* list = screen->inventoryPane;
        if (list->globalX() < event->x && event->x < list->globalX() - 0xd + lab->inventoryPane->width() &&
            list->globalY() < event->y && event->y < lab->inventoryPane->height() + list->globalY()) {
          buy = true;
        } else {
          ScrollPane* pane = screen->pane;
          if (pane->globalX() < event->x && event->x < pane->globalX() - 0xd + lab->pane->width() && pane->globalY() < event->y &&
              event->y < lab->pane->height() + pane->globalY()) {
            sample(0x34);
            return;
          }
        }
      }
      if (!buy) break;
      PurVehicleData* d = vehicle->data;
      if (ResourcePoints < d->cost) {
        sample(0x33);
        message(0x4d);
        return;
      }
      sample(0x34);
      int32_t units = 0x32 - logFields.vehiclesB->count - logFields.mechsB->count - logFields.vehiclesA->count - logFields.mechsA->count;
      if (d->stock < units && d->stock > -1) units = d->stock;
      globalVehiclePurchaseBlock = this;
      invBlockDialog(kPurchaseInit, 6, d->cost, units, d->name, nullptr, picture);
      invBlockDialog(kSetPort);
      invBlockDialog(kSetCallback, kVehiclePurchaseCallback);
      invBlockDialog(kActivate);
      return;
    }
    case 7:
      if (drag.dragging != 0) {
        drag.y = event->y - 0xf;
        drag.x = event->x - 0xf;
        logFields.dragIcon->moveTo(drag.x, drag.y, 0);
        return;
      }
      if (event->key == 0) {
        char text[0x100];
        cLoadString(thisInstance, 0x30, text, 0xfe);
        logFields.ticker->setString(text);
      }
      return;
    default: return;
  }
  sample(0x33);
}

// MCX.EXE 2.99.7.2601 @ 0x0071faf0 (operator new(8) and PurMechList::PurMechList): the CampaignHooks default
PurMechList* campaignNewMechList() { return new PurMechList; }
// MCX.EXE 2.99.7.2601 @ 0x0071fb10: the CampaignHooks default
void campaignDestroyMechList(PurMechList* list) { list->destroy(); }
// MCX.EXE 2.99.7.2601 @ 0x0071fb10 and operator delete: the CampaignHooks default
void campaignDeleteMechList(PurMechList* list) {
  list->destroy();
  delete list;
}
// MCX.EXE 2.99.7.2601 @ 0x0071fb00: the CampaignHooks default
void campaignInitMechList(PurMechList* list) { list->init(); }
// MCX.EXE 2.99.7.2601 @ 0x007209e0: the CampaignHooks default
void campaignAddPurMech(PurMechList* list, const char* a, int32_t aCount, const char* j, int32_t jCount, const char* w,
                        int32_t wCount) {
  list->addMech(a, aCount, j, jCount, w, wCount);
}
// MCX.EXE 2.99.7.2601 @ 0x00720b40: the CampaignHooks default
void campaignModPurMech(PurMechList* list, const char* a, int32_t aCount, int32_t jCount, int32_t wCount) {
  list->modMech(a, aCount, jCount, wCount);
}
// MCX.EXE 2.99.7.2601 @ 0x00720c80 (PurMechList::getMechCount): the LogBridgeHooks default
int32_t bridgeMechCount() { return logFields.purchaseMechs->getMechCount(); }
// MCX.EXE 2.99.7.2601 @ 0x00720c50 (PurMechList::getMechInfo): the LogBridgeHooks default
void bridgeMechInfo(int32_t index, PurMechRow* row) {
  PurMechNode* node = nullptr;
  logFields.purchaseMechs->getMechInfo(index, node);
  for (int32_t i = 0; i < 3; ++i) {
    row->file[i] = node->variant[i]->file;
    row->available[i] = node->variant[i]->stock;
  }
}
// MCX.EXE 2.99.7.2601 @ 0x00722d60 (operator new(8) and PurVehicleList::PurVehicleList): the CampaignHooks default
PurVehicleList* campaignNewVehicleList() { return new PurVehicleList; }
// MCX.EXE 2.99.7.2601 @ 0x00722d80: the CampaignHooks default
void campaignDestroyVehicleList(PurVehicleList* list) { list->destroy(); }
// MCX.EXE 2.99.7.2601 @ 0x00722d80 and operator delete: the CampaignHooks default
void campaignDeleteVehicleList(PurVehicleList* list) {
  list->destroy();
  delete list;
}
// MCX.EXE 2.99.7.2601 @ 0x00722d70: the CampaignHooks default
void campaignInitVehicleList(PurVehicleList* list) { list->init(); }
// MCX.EXE 2.99.7.2601 @ 0x00722f00: the CampaignHooks default
void campaignAddPurVehicle(PurVehicleList* list, const char* name, int32_t count) { list->addVehicle(name, count); }
// MCX.EXE 2.99.7.2601 @ 0x00722e60: the CampaignHooks default
void campaignModPurVehicle(PurVehicleList* list, const char* name, int32_t count) { list->modVehicle(name, count); }
// MCX.EXE 2.99.7.2601 @ 0x007237e0 (PurVehicleList::getVehicleCount): the LogBridgeHooks default
int32_t bridgeVehicleCount() { return logFields.purchaseVehicles->getVehicleCount(); }
// MCX.EXE 2.99.7.2601 @ 0x007237b0 (PurVehicleList::getVehicleInfo): the LogBridgeHooks default
void bridgeVehicleInfo(int32_t index, PurVehicleRow* row) {
  PurVehicleNode* node = nullptr;
  logFields.purchaseVehicles->getVehicleInfo(index, node);
  row->file = node->data->file;
  row->available = node->data->stock;
}
