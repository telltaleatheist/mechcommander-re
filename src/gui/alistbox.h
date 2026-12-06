#pragma once
#include <cstdint>

#include "gui/aobject.h"

class aFont;
class aScrollBar;
class aTextObject;
class aToolButton;

// MCX.EXE 2.99.7.2601 @ 0x0060beb0 ?CloseListOnMousedown@@YAXPAVaObject@@PAVaEvent@@@Z (CloseListOnMousedown)
void CloseListOnMousedown(aObject* list, aEvent* event);

// vtable 0x0077a53c
class aListBox : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4d0); }
  // MCX.EXE 2.99.7.2601 @ 0x0060b2b0 ??0aListBox@@QAE@XZ (aListBox::aListBox)
  aListBox() = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060b300 ??_EaListBox@@UAEPAXI@Z (aListBox::`vector deleting destructor')
  ~aListBox() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060b330 ?init@aListBox@@UAEJJJJJPAD@Z (aListBox::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060b410 ?destroy@aListBox@@UAEXXZ (aListBox::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0060ba10 ?draw@aListBox@@UAEXXZ (aListBox::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x0060b490 ?handleEvent@aListBox@@UAEXPAVaEvent@@@Z (aListBox::handleEvent)
  void handleEvent(aEvent* event) override;

  // MCX.EXE 2.99.7.2601 @ 0x0060bc40 ?AddItem@aListBox@@QAEJPAD@Z (aListBox::AddItem)
  int32_t AddItem(char* item);
  // MCX.EXE 2.99.7.2601 @ 0x0060bd20 ?ChangeItemString@aListBox@@QAEJFPAD@Z (aListBox::ChangeItemString)
  int32_t ChangeItemString(int16_t index, char* item);
  // MCX.EXE 2.99.7.2601 @ 0x0060bd90 ?SelectItem@aListBox@@QAEJF@Z (aListBox::SelectItem)
  int32_t SelectItem(int16_t index);
  // MCX.EXE 2.99.7.2601 @ 0x0060bdc0 ?ActivateScrollbar@aListBox@@QAEJXZ (aListBox::ActivateScrollbar)
  int32_t ActivateScrollbar();
  // MCX.EXE 2.99.7.2601 @ 0x0060be80 ?GetItemString@aListBox@@QAEPADF@Z (aListBox::GetItemString)
  char* GetItemString(int16_t index);

  int32_t count = 0;                 // +0x4ac
  int32_t selected = -1;             // +0x4b0
  int32_t highlighted = -1;          // +0x4b4
  int32_t top = 0;                   // +0x4b8
  char* items = nullptr;             // +0x4bc
  aFont* font = nullptr;             // +0x4c0
  aScrollBar* scrollBar = nullptr;   // +0x4c4
  int32_t itemHeight = 0;            // +0x4c8
  int32_t scrollActive = 0;          // +0x4cc
};

// vtable 0x0077a670
class aComboBox : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4b8); }
  // MCX.EXE 2.99.7.2601 @ 0x0060bee0 ??0aComboBox@@QAE@XZ (aComboBox::aComboBox)
  aComboBox() = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060bf10 ??_EaComboBox@@UAEPAXI@Z (aComboBox::`vector deleting destructor')
  // MCX.EXE 2.99.7.2601 @ 0x0060bf40 ??1aComboBox@@UAE@XZ (aComboBox::~aComboBox): its destroy, then aObject's.
  ~aComboBox() override { aComboBox::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x0060bf60 ?init@aComboBox@@UAEJJJJJPAD@Z (aComboBox::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060c180 ?destroy@aComboBox@@UAEXXZ (aComboBox::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0060c2d0 ?resize@aComboBox@@UAEXJJ@Z (aComboBox::resize)
  void resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060c2b0 ?draw@aComboBox@@UAEXXZ (aComboBox::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x0060c210 ?handleEvent@aComboBox@@UAEXPAVaEvent@@@Z (aComboBox::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060c360 ?ChangeItemString@aComboBox@@QAEJFPAD@Z (aComboBox::ChangeItemString)
  int32_t ChangeItemString(int16_t index, char* item);
  // MCX.EXE 2.99.7.2601 @ 0x0060c3b0 ?SelectItem@aComboBox@@QAEJF@Z (aComboBox::SelectItem)
  int32_t SelectItem(int16_t index);

  aTextObject* text = nullptr;  // +0x4ac
  aListBox* list = nullptr;     // +0x4b0
  aToolButton* button = nullptr;  // +0x4b4
};
