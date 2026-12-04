#pragma once
// object\plyrctrl: a mover driven from the keyboard, a developer's control (the original's
// L:\mcx\Object\Plyrctrl.cpp). docs/objects.md, "Control".
#include "Object/control.h"

// 0x0c bytes (setControl's).
class PlayerControl : public Control {
 public:
  void destroy() override;
  int32_t init(GameObject* owner, int32_t arg) override;
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x0065c090 ?getControlClass@PlayerControl@@UAEKXZ (PlayerControl::getControlClass)
  uint32_t getControlClass() override { return 1; }
};
