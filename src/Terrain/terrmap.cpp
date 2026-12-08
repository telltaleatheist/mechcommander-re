#include "Terrain/terrmap.h"

#include <cmath>
#include <cstdlib>

#include "Camera/camera.h"
#include "Lib/Cident.h"
#include "Lib/Heap.h"
#include "Lib/File.h"
#include "Object/gameobj.h"
#include "Sound/radio.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "Engine/font.h"
#include "gui/atextbox.h"
#include "Vfx/vfx.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"

TacticalMapHooks tacticalMapHooks;
int32_t realSalvageCount = 0;  // 0x0080a3f0
char* statusString[4] = {};    // 0x0080a3b8
char* typeString[5] = {};      // 0x0080a3c8

namespace {
constexpr float kRoot = 0.70710677f;  // 0x0077f0cc; 0x0077f0c4 is its negative
constexpr float kMapRight = 130.0f;   // 0x007849fc
constexpr float kMapMid = 65.0f;      // 0x007849f8
constexpr float kOffsetX = 71.0f;     // 0x0078426c
constexpr float kOffsetY = 99.0f;     // 0x00784268
constexpr float kTop = 34.0f;         // 0x0078427c
constexpr float kLeft = 6.0f;         // 0x0077a538
constexpr float kScale = 0.0038461538f;     // 0x00784274
constexpr float kViewScale = 0.0076923077f;  // 0x00784270

// SoundSystem::playDigitalSample (0x73a6f0) with the sample's usual arguments.
void playSample(uint32_t sample) {
  if (tacticalMapHooks.sound) tacticalMapHooks.sound(sample);
  soundSystem->playDigitalSample(sample, 1, nullptr, 0, 0);
}

// theInterface's words (InterfaceObject, not ported): +0xac the scroll step, +0xae the edge wait.
int16_t interfaceWord(int32_t offset) {
  return *reinterpret_cast<const int16_t*>(static_cast<const uint8_t*>(events.theInterface) + offset);
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00745b00 ?AddSalvage@TacticalMap@@QAEHPAVGameObject@@@Z (TacticalMap::AddSalvage)
// FIX (A): docs/fixes.md (TacticalMap::AddSalvage).
int32_t TacticalMap::AddSalvage(GameObject* object) {
  const int32_t n = numSalvage;
  if (n >= MAX_SALVAGE) {
    numSalvage = MAX_SALVAGE - 1;
    return 0;
  }
  const int32_t kind = object->objectClass;
  if (kind != 2 && kind != 3 && object->isBuilding() == 0) return 0;
  if (uint8_t(object->status) == 2 && kind == 2) return 0;
  for (int32_t i = 0; i < n; ++i)
    if (salvage[i] == object) return -1;
  if (events.MPlayer == nullptr && object->isBuilding() != 0 && soundSystem != nullptr) soundSystem->playBettySample(2);
  salvage[n] = object;
  ++numSalvage;
  realSalvageCount = numSalvage;
  if (tacticalMapHooks.addSalvageString) tacticalMapHooks.addSalvageString(this, object);
  if (tacticalMapHooks.refreshWindow) tacticalMapHooks.refreshWindow(this);
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x00745be0 ?RemoveSalvage@TacticalMap@@QAEHPAVGameObject@@H@Z (TacticalMap::RemoveSalvage)
// FIX (A): docs/fixes.md (TacticalMap::RemoveSalvage).
int32_t TacticalMap::RemoveSalvage(GameObject* object, int32_t refresh) {
  int32_t n = numSalvage;
  int32_t i = 0;
  while (i < n && i < MAX_SALVAGE && salvage[i] != object) ++i;
  if (i >= MAX_SALVAGE || salvage[i] != object) return 0;
  --n;
  numSalvage = n;
  realSalvageCount = n;
  for (; i < n; ++i) salvage[i] = salvage[i + 1];
  if (refresh != 0 && tacticalMapHooks.refreshSalvage) tacticalMapHooks.refreshSalvage(this);
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x007405f0 ?setRevealedBitmap@TacticalMap@@QAEXPAD@Z (TacticalMap::setRevealedBitmap)
void TacticalMap::setRevealedBitmap(const char* name) {
  File file;
  FullPathFileName path;
  path.init(terrainPath, name, ".gif");
  if (!fileExists(path)) return;
  file.open(path, READ, 0x32);
  const uint32_t size = file.fileSize();
  if (size == 0) return;
  auto* const gif = static_cast<uint8_t*>(std::malloc(size));
  if (gif == nullptr) return;
  file.read(gif, int32_t(size));
  file.close();
  VFX_GIF_resolution(gif, size);
  auto* const work = static_cast<uint8_t*>(std::malloc(0x502e));
  if (work != nullptr) VFX_GIF_draw(mapPort->frame(), gif, work, size);  // FIX (A): docs/fixes.md (TacticalMap::setRevealedBitmap).
  std::free(gif);
  std::free(work);
}

// MCX.EXE 2.99.7.2601 @ 0x007404d0 ??0TacticalMap@@QAE@XZ (TacticalMap::TacticalMap)
TacticalMap::TacticalMap() {
  field7f8 = -1;  // 0x7404d0 .. 0x7405c0: the rest of the fields start zero
  field558 = -1;
}

// MCX.EXE 2.99.7.2601 @ 0x007405c0 ??_ETacticalMap@@UAEPAXI@Z (TacticalMap::`vector deleting destructor')
TacticalMap::~TacticalMap() { watcher7e8.free(); }

// MCX.EXE 2.99.7.2601 @ 0x00740590 ?resize@TacticalMap@@UAEXJJ@Z (TacticalMap::resize)
void TacticalMap::resize(int32_t, int32_t) {}

// MCX.EXE 2.99.7.2601 @ 0x007405a0 ?enter@TacticalMap@@UAEXXZ (TacticalMap::enter)
void TacticalMap::enter() { inside = -1; }

// MCX.EXE 2.99.7.2601 @ 0x007405b0 ?leave@TacticalMap@@UAEXXZ (TacticalMap::leave)
void TacticalMap::leave() { inside = 0; }

// stands for TacticalMap::draw 0x007438d0 (MC1-210)
void TacticalMap::draw() {
  if (tacticalMapHooks.draw) tacticalMapHooks.draw(this);
}

namespace {
void destroyPort(aPort*& port) {
  if (aPort* p = port) {
    p->destroy();
    delete p;
    port = nullptr;
  }
}
void destroyObject(aObject*& object) {
  if (aObject* o = object) {
    o->destroy();
    delete o;
    object = nullptr;
  }
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00742120 ?destroy@TacticalMap@@UAEXXZ (TacticalMap::destroy)
// FIX (A): docs/fixes.md (TacticalMap::destroy).
void TacticalMap::destroy() {
  destroyPort(port55c);
  if (aPort* p = mapPort) {  // 0x742156
    p->frame()->window->buffer = nullptr;  // 0x742165: the map's bitmap is not freed with the port
    p->destroy();
    delete p;
    mapPort = nullptr;
  }
  if (events.theInterface != nullptr)  // FIX (A): the original writes theInterface +0x9c without a check.
    *reinterpret_cast<int32_t*>(static_cast<uint8_t*>(events.theInterface) + 0x9c) = 0;
  for (ArtilleryButton*& b : artilleryButtons) {  // 0x74219b
    aObject* o = b;
    destroyObject(o);
    b = nullptr;
  }
  for (aButton*& b : scrollButtons) {  // 0x7421d7
    aObject* o = b;
    destroyObject(o);
    b = nullptr;
  }
  for (aButton** b : {&zoomInButton, &zoomOutButton}) {  // 0x780[4] and [5]
    aObject* o = *b;
    destroyObject(o);
    *b = nullptr;
  }
  for (aObject*& o : palButtons) destroyObject(o);  // 0x74220f
  for (aObject*& o : objects7a0) destroyObject(o);  // 0x742247
  destroyObject(object75c);
  destroyObject(object79c);
  destroyObject(object798);
  {
    aObject* o = text;
    destroyObject(o);
    text = nullptr;
  }
  destroyObject(object740);
  {
    aObject* o = videoWindow;
    destroyObject(o);
    videoWindow = nullptr;
  }
  for (aPort*& p : ports574) destroyPort(p);  // 0x742369
  destroyPort(port564);
  destroyPort(port568);
  if (aPort* p = port56c) {  // 0x742407
    p->destroy();
    delete p;
    port56c = nullptr;
    if (events.MPlayer == nullptr) port570 = nullptr;  // 0x74243d: dropped, not freed
  }
  destroyPort(port570);
  destroyObject(object588);
  destroyObject(object584);
  destroyObject(object58c);
  destroyObject(object7ac);
  destroyObject(object7b0);
  {
    aObject* o = chatWindow;
    destroyObject(o);
    chatWindow = nullptr;
  }
  destroyObject(object7b8);
  destroyObject(object7b4);
  guiHeap->free(heapBlock7cc);  // 0x74258a
  heapBlock7cc = nullptr;
  inside = 0;
  aObject::destroy();
  for (char** s = typeString; s < typeString + 5; ++s) {  // 0x80a3c8
    systemHeap->free(*s);
    *s = nullptr;
  }
  for (char** s = statusString; s < statusString + 4; ++s) {  // 0x80a3b8
    systemHeap->free(*s);
    *s = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x007436d0 ?worldToTacMap@TacticalMap@@QAEXAAVvector_3d@@H@Z (TacticalMap::worldToTacMap)
void TacticalMap::worldToTacMap(vector_3d& v, int32_t keepScale) {
  const double xk = double(v.x) * kRoot;
  const double yk = double(v.y) * kRoot;
  v.x = float(xk + yk);
  const float t = float(yk - xk);
  v.y = t;
  if (keepScale != 0) {  // 0x743708
    const double divisor = double(scale);
    const double tx = double(v.x) / divisor;
    v.x = float(tx);
    const double ty = double(t) / divisor;
    v.y = float(ty);
    v.z = float(double(v.z) / divisor);
    const double z = double(zoom);
    v.x = float((tx + double(kOffsetX)) - double(kMapRight) / double(mapWidth) * z * double(scrollX));
    v.y = float((double(kMapMid) - ty + double(kTop)) - double(kMapRight) / double(mapHeight) * z * double(scrollY));
    return;
  }
  const double divisor = double(zoom) * double(scale);  // 0x743781
  const float tx = float(double(v.x) / divisor);
  v.x = tx;
  const float ty = float(double(t) / divisor);
  v.y = ty;
  v.z = float(double(v.z) / divisor);
  v.x = float(double(tx) + double(kMapMid));
  v.y = float(double(kMapMid) - double(ty));
}

// MCX.EXE 2.99.7.2601 @ 0x007437d0 ?tacMapToWorld@TacticalMap@@QAEXAAVvector_3d@@H@Z (TacticalMap::tacMapToWorld)
void TacticalMap::tacMapToWorld(vector_3d& v, int32_t keepScale) {
  v.z = 0.0f;
  if (keepScale != 0) {  // 0x7437e3
    const double z = double(zoom);
    v.x = float(double(kMapRight) / double(mapWidth) * z * double(scrollX) + double(v.x) - double(kLeft));
    v.y = float(double(kMapRight) / double(mapHeight) * z * double(scrollY) + double(v.y) - double(kTop));
  }
  const double x = double(v.x) - double(kMapMid);  // 0x743829
  v.x = float(x);
  const float y = float(double(kMapMid) - double(v.y));
  v.y = y;
  if (keepScale != 0) {
    v.x = float(x * double(scale));
    v.y = float(double(y) * double(scale));
  } else {  // 0x743861
    const double divisor = double(zoom) * double(scale);
    v.x = float(x * divisor);
    v.y = float(double(y) * divisor);
  }
  const double a = double(v.x);  // 0x74387d
  const double b = double(v.y);
  v.x = float(a * kRoot + b * -kRoot);
  v.y = float(b * kRoot - a * -kRoot);
  v.z = 0.0f;
  v.z = land->getTerrainElevation(v);
}

// MCX.EXE 2.99.7.2601 @ 0x00747600 ?positionOnMap@TacticalMap@@QAE?AVvector_3d@@V2@@Z (TacticalMap::positionOnMap)
vector_3d TacticalMap::positionOnMap(vector_3d position) {
  vector_3d t = position;
  worldToTacMap(t, 0);
  int32_t clamped = 0;
  if (t.x < 0.0) {
    t.x = 0.0f;
    clamped = -1;
  } else if (t.x > kMapRight) {
    t.x = kMapRight;
    clamped = -1;
  }
  if (t.y < 0.0) {
    t.y = 0.0f;
  } else if (t.y > kMapRight) {
    t.y = kMapRight;
  } else if (clamped == 0) {
    return vector_3d{0.0f, 0.0f, 0.0f};  // 0x7476c1
  }
  tacMapToWorld(t, 0);
  return vector_3d{float(double(position.x) - double(t.x)), float(double(position.y) - double(t.y)), 0.0f};
}

// MCX.EXE 2.99.7.2601 @ 0x007454c0 ?centerOnObject@TacticalMap@@QAEXPAVGameObject@@@Z (TacticalMap::centerOnObject)
void TacticalMap::centerOnObject(GameObject* object) {
  const _ObjectPosition* at = object->getObjPosition();  // vtable +0x16c
  scrollX = at->col - field510;
  scrollY = at->row - field510;
}

// MCX.EXE 2.99.7.2601 @ 0x00745500 ?scrollMap@TacticalMap@@QAEXJJ@Z (TacticalMap::scrollMap)
void TacticalMap::scrollMap(int32_t dx, int32_t dy) {
  const int32_t oldX = scrollX;
  const int32_t oldY = scrollY;
  const int32_t newX = oldX + dx;
  scrollX = newX;
  const int32_t newY = oldY + dy;
  scrollY = newY;
  const int32_t halfW = mapWidth >> 1;
  const int32_t quarterW = halfW / zoom;
  const int32_t halfH = mapHeight >> 1;
  const int32_t left = newX - quarterW + halfW;
  const int32_t quarterH = halfH / zoom;
  const int32_t top = newY - quarterH + halfH;
  const int32_t right = quarterW - halfW + mapWidth + newX;
  const int32_t bottom = quarterH - halfH + mapHeight + newY;
  if (!(left >= 0 && left <= mapWidth - 1 && right >= 0 && right <= mapWidth - 1)) scrollX = oldX;  // 0x7455b3
  if (!(top >= 0 && top <= mapHeight - 1 && bottom >= 0 && bottom <= mapHeight - 1)) scrollY = oldY;  // 0x7455e0
}

// MCX.EXE 2.99.7.2601 @ 0x00745600 ?setScrollMapPosition@TacticalMap@@QAEXJJ@Z (TacticalMap::setScrollMapPosition)
void TacticalMap::setScrollMapPosition(int32_t x, int32_t y) {
  int32_t xDone = 0;
  int32_t yDone = 0;
  const int32_t oldX = scrollX;
  const int32_t oldY = scrollY;
  scrollY = y;
  const int32_t step = interfaceWord(0xac);
  scrollX = x;
  const int32_t stepX = x > oldX ? -step : step;
  const int32_t stepY = y > oldY ? -step : step;
  while (xDone == 0 || yDone == 0) {  // 0x74565b
    const int32_t halfW = mapWidth >> 1;
    const int32_t quarterW = halfW / zoom;
    const int32_t halfH = mapHeight >> 1;
    const int32_t left = scrollX - quarterW + halfW;
    const int32_t quarterH = halfH / zoom;
    const int32_t top = scrollY - quarterH + halfH;
    const int32_t right = quarterW - halfW + mapWidth + scrollX;
    const int32_t bottom = quarterH - halfH + mapHeight + scrollY;
    if (left >= 0 && left <= mapWidth - 1 && right >= 0 && right <= mapWidth - 1)
      xDone = -1;
    else
      scrollX += stepX;  // 0x74570a
    if (top >= 0 && top <= mapHeight - 1 && bottom >= 0 && bottom <= mapHeight - 1)
      yDone = -1;
    else
      scrollY += stepY;  // 0x745748
  }
}

// MCX.EXE 2.99.7.2601 @ 0x007475e0 ?toggleZoom@TacticalMap@@QAEXXZ (TacticalMap::toggleZoom)
void TacticalMap::toggleZoom() {
  aToolButton* const button = static_cast<aToolButton*>(palButtons[7]);  // +0x77c
  button->pushed = button->pushed == 0 ? 1 : 0;
  button->draw();
}

// MCX.EXE 2.99.7.2601 @ 0x00745770 ?GetVideoRect@TacticalMap@@QAE?AUtagRECT@@XZ (TacticalMap::GetVideoRect)
GuiRect TacticalMap::GetVideoRect() {
  Font* const font = lineFont;
  const int32_t height = font->height;
  font->scaled = 0;  // 0x745786
  font->scale = 1.0f;
  const int32_t pad = height + 4;
  font->scale = 2.0f;
  font->scaled = 1;
  VideoWindow* const window = videoWindow;
  const int32_t left = window->globalX();
  const int32_t top = window->globalY() + pad;
  const int32_t right = window->width();
  const int32_t bottom = window->height() - pad;
  return GuiRect{left, top, right, bottom};
}

// MCX.EXE 2.99.7.2601 @ 0x00745d50 ?HideMe@TacticalMap@@UAEXH@Z (TacticalMap::HideMe)
// FIX (A): docs/fixes.md (TacticalMap::HideMe).
void TacticalMap::HideMe(int32_t hide) {
  if (slide != 0) return;
  if (hide != 0) {
    if (videoWindow->movie != nullptr && soundSystem->currentMessage != nullptr) {  // FIX (A): no current message
      RadioData* const message = soundSystem->currentMessage;
      if (soundGame.stopMessageMovie) soundGame.stopMessageMovie(message->movie);  // vtable +0x134
      if (void* const movie = message->movie) {
        if (soundGame.deleteMessageMovie) soundGame.deleteMessageMovie(movie);  // delete, vtable +0
      }
      message->movie = nullptr;
      message->smack = nullptr;
      if (soundGame.setStar) soundGame.setStar(nullptr);  // VideoWindow::SetStar 0x7403f0
    }
  } else {  // 0x745ddb
    application->RemoveTimer(this, 1);
    if (object7b4 != nullptr) object7b4->ShowGUIWindow(0);
    if (object7b8 != nullptr) object7b8->ShowGUIWindow(0);
  }
  if (hidden == hide) return;
  if (events.turn > 1) playSample(0x3b);
  if (hide != 0) {  // 0x745e48
    savedX = globalX();
    savedY = globalY();
    slide = 2 - globalX() - width();
    hidden = hide;
    return;
  }
  if (savedX != globalX()) {  // 0x745e7e
    hidden = hide;
    slide = savedX - globalX();
    return;
  }
  hidden = hide;  // 0x745ea1
  slide = savedY - globalY();
}

// MCX.EXE 2.99.7.2601 @ 0x007476e0 ?handleChatMessage@TacticalMap@@QAEXKPBX@Z (TacticalMap::handleChatMessage)
void TacticalMap::handleChatMessage(uint32_t from, const void* message) {
  chatWindow->handleNetworkMessage(from, message);
  if (IsHidden() != 0 || field7c4 != 3) {  // 0x747703
    field7c0 = -1;
    application->AddTimer(this, 1, 500, 0, 0, 0);
    if (field7c4 == 3) {
      if (object7b4 != nullptr) object7b4->ShowGUIWindow(-1);
    } else if (object7b8 != nullptr) {
      object7b8->ShowGUIWindow(-1);
    }
  }
  if (soundSystem != nullptr) playSample(0x11);
}

// MCX.EXE 2.99.7.2601 @ 0x00747790 ?activateArtillery@TacticalMap@@QAEXJH@Z (TacticalMap::activateArtillery)
void TacticalMap::activateArtillery(int32_t index, int32_t on) {
  if (index < 0 || index > 3) return;
  ArtilleryButton* const button = artilleryButtons[index];
  aEvent event;
  if (on != 0) {
    if (button->armed != 0) return;
    button->armed = -1;
    event.clear();
    event.type = 1;
    button->handleEvent(&event);  // vtable +0x54
    event.type = 4;
  } else {  // 0x7477e8
    button->armed = 0;
    event.clear();
    event.type = 8;
    event.key = 0x1b;
  }
  button->handleEvent(&event);
}

namespace {
// The four scroll buttons' callbacks share one body: 0x73edf0, 0x73eed0, 0x73efb0 and 0x73f090.
void tacticalScrollButton(aObject* object, aEvent* event, int32_t dx, int32_t dy) {
  const int32_t edgeWait = interfaceWord(0xae);
  switch (event->type) {
    case 1:  // EVENT_LEFT_DOWN
      application->AddTimer(object, 4, edgeWait, 0, 0, 0);
      Terrain::terrainTacticalMap->scrollMap(dx, dy);
      break;
    case 4:  // EVENT_LEFT_UP
      application->RemoveTimer(object, 4);
      application->RemoveTimer(object, 5);
      break;
    case 0x13:  // EVENT_TIMER
      Terrain::terrainTacticalMap->scrollMap(dx, dy);
      if (event->wParam == 4) {
        application->RemoveTimer(object, 4);
        application->AddTimer(object, 5, int32_t(interfaceWord(0xae)) / 5, 0, 0, 0);
      }
      break;
    default:
      break;
  }
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0073edf0 ?TMCUp@@YAXPAVaObject@@PAVaEvent@@@Z (TMCUp)
void TMCUp(aObject* object, aEvent* event) { tacticalScrollButton(object, event, 0, -interfaceWord(0xac)); }
// MCX.EXE 2.99.7.2601 @ 0x0073eed0 ?TMCLeft@@YAXPAVaObject@@PAVaEvent@@@Z (TMCLeft)
void TMCLeft(aObject* object, aEvent* event) { tacticalScrollButton(object, event, interfaceWord(0xac), 0); }
// MCX.EXE 2.99.7.2601 @ 0x0073efb0 ?TMCDown@@YAXPAVaObject@@PAVaEvent@@@Z (TMCDown)
void TMCDown(aObject* object, aEvent* event) { tacticalScrollButton(object, event, 0, interfaceWord(0xac)); }
// MCX.EXE 2.99.7.2601 @ 0x0073f090 ?TMCRight@@YAXPAVaObject@@PAVaEvent@@@Z (TMCRight)
void TMCRight(aObject* object, aEvent* event) { tacticalScrollButton(object, event, -interfaceWord(0xac), 0); }

namespace {
// The eye's position on the map after a zoom (TMCZoomIn 0x73f1ef, TMCZoomOut 0x73f443).
void zoomCenterOnEye(TacticalMap* map) {
  vector_3d v = eye->position;
  map->scrollY = 0;
  map->scrollX = 0;
  const float sx = float(double(map->mapWidth) * double(kViewScale) / double(map->zoom));
  const float sy = float(double(map->mapHeight) * double(kViewScale) / double(map->zoom));
  if (map->zoom == 1) return;
  map->worldToTacMap(v, -1);
  const float y = float(double(v.y) - double(kOffsetY));
  const float x = float((double(v.x) - double(kOffsetX)) * double(sx));
  const int32_t scrollToY = int32_t(double(y) * double(sy));
  const int32_t scrollToX = int32_t(double(x));
  map->setScrollMapPosition(scrollToX, scrollToY);
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0073f170 ?TMCZoomIn@@YAXXZ (TMCZoomIn)
void TMCZoomIn() {
  TacticalMap* const map = Terrain::terrainTacticalMap;
  const int32_t doubled = map->zoom * 2;
  map->zoom = doubled;
  const int32_t half = map->field510 >> 1;
  if (doubled > 8) {
    map->zoom = 8;
  } else {
    playSample(0x44);
    map->field530 += half / map->zoom;
  }
  map->scale = float(double(map->baseScale) * double(kScale) / double(map->zoom));
  if (eye != nullptr) zoomCenterOnEye(map);
  if (map->zoom == 8) {  // 0x73f2b4
    map->zoomInButton->disabled = -1;
    map->zoomInButton->draw();
  }
  map->zoomOutButton->disabled = 0;
  map->zoomOutButton->draw();
  for (aButton* b : map->scrollButtons) {  // 0x73f2e9
    b->disabled = 0;
    b->draw();
  }
  map->draw();
}

// MCX.EXE 2.99.7.2601 @ 0x0073f340 ?TMCZoomOut@@YAXXZ (TMCZoomOut)
void TMCZoomOut() {
  TacticalMap* const map = Terrain::terrainTacticalMap;
  map->field530 -= (map->field510 >> 1) / map->zoom;
  if (map->field530 < 0) map->field530 = 0;
  map->zoom >>= 1;
  if (map->zoom == 0)
    map->zoom = 1;
  else
    playSample(0x45);
  if (map->zoom == 1) {  // 0x73f3ab
    map->zoomOutButton->disabled = -1;
    map->zoomOutButton->draw();
    for (aButton* b : map->scrollButtons) {
      b->disabled = -1;
      b->draw();
    }
  }
  map->zoomInButton->disabled = 0;  // 0x73f40d
  map->zoomInButton->draw();
  map->scale = float(double(map->baseScale) * double(kScale) / double(map->zoom));
  if (eye != nullptr) zoomCenterOnEye(map);
  map->draw();
}
