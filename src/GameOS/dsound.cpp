// FIX (A): DirectSound's device, buffers and mixer, a stand-in of our own (docs/sound.md, "DirectSound").
#include "GameOS/dsound.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace dsound {

AudioOut audioOut;
void (*trace)(int32_t, int32_t, uint32_t, uint32_t, uint32_t) = nullptr;

namespace {
Device theDevice;
bool deviceMade = false;
Buffer* buffers = nullptr;  // every secondary buffer, newest first
Buffer* primaryBuffer = nullptr;
WaveFormat mixFormat;       // the primary's (SetFormat), 22050 Hz 16-bit stereo when the renderer installs
int32_t nextId = 1;

// The vtable offsets, for the trace.
enum : int32_t {
  RELEASE = 0x08, GET_POSITION = 0x10, GET_FREQUENCY = 0x20, GET_STATUS = 0x24, LOCK = 0x2c, PLAY = 0x30,
  SET_POSITION = 0x34, SET_FORMAT = 0x38, SET_VOLUME = 0x3c, SET_PAN = 0x40, SET_FREQUENCY = 0x44, STOP = 0x48,
  UNLOCK = 0x4c
};

void note(int32_t method, const Buffer* b, uint32_t x = 0, uint32_t y = 0, uint32_t z = 0) {
  if (trace) trace(method, b->id(), x, y, z);
}

uint32_t frameBytes(const WaveFormat& f) { return f.blockAlign ? f.blockAlign : 1; }

// A decibel level (hundredths) as a gain.
double gain(int32_t hundredths) { return hundredths >= 0 ? 1.0 : std::pow(10.0, double(hundredths) / 2000.0); }
}  // namespace

std::recursive_mutex& mixLock() {
  static std::recursive_mutex m;
  return m;
}

Buffer::~Buffer() { std::free(data_); }

int32_t Buffer::GetCurrentPosition(uint32_t* play, uint32_t* write) {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  const uint32_t at = uint32_t(position_) * frameBytes(format_);
  if (play) *play = at;
  if (write) *write = at;
  note(GET_POSITION, this, at);
  return DS_OK;
}

int32_t Buffer::GetFrequency(uint32_t* frequency) {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  *frequency = frequency_ ? frequency_ : format_.samplesPerSec;
  note(GET_FREQUENCY, this, *frequency);
  return DS_OK;
}

int32_t Buffer::GetStatus(uint32_t* status) {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  *status = (playing_ ? DSBSTATUS_PLAYING : 0) | (playing_ && looping_ ? DSBSTATUS_LOOPING : 0);
  note(GET_STATUS, this, *status);
  return DS_OK;
}

// Up to `bytes` from `offset`, in two parts when it runs past the end (the second from the start).
int32_t Buffer::Lock(uint32_t offset, uint32_t bytes, void** p1, uint32_t* n1, void** p2, uint32_t* n2, uint32_t) {
  note(LOCK, this, offset, bytes);
  if (primary_ || bytes == 0 || bytes > bytes_ || offset >= bytes_) return DSERR_INVALIDPARAM;
  const uint32_t first = std::min(bytes, bytes_ - offset);
  *p1 = data_ + offset;
  *n1 = first;
  if (p2) *p2 = bytes > first ? data_ : nullptr;
  if (n2) *n2 = bytes - first;
  return DS_OK;
}

int32_t Buffer::Play(uint32_t, uint32_t, uint32_t flags) {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  note(PLAY, this, flags);
  playing_ = true;
  looping_ = (flags & DSBPLAY_LOOPING) != 0;
  return DS_OK;
}

int32_t Buffer::SetCurrentPosition(uint32_t position) {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  note(SET_POSITION, this, position);
  if (primary_ || position >= bytes_) return DSERR_INVALIDPARAM;
  position_ = double(position / frameBytes(format_));
  return DS_OK;
}

int32_t Buffer::SetFormat(const WaveFormat* format) {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  if (!primary_) return DSERR_INVALIDPARAM;
  format_ = *format;
  mixFormat = *format;
  return DS_OK;
}

// A level out of DirectSound's range is refused, the old one kept.
int32_t Buffer::SetVolume(int32_t volume) {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  note(SET_VOLUME, this, uint32_t(volume));
  if (!(flags_ & DSBCAPS_CTRLVOLUME) || volume < DSBVOLUME_MIN || volume > DSBVOLUME_MAX) return DSERR_INVALIDPARAM;
  volume_ = volume;
  return DS_OK;
}

int32_t Buffer::SetPan(int32_t pan) {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  note(SET_PAN, this, uint32_t(pan));
  if (!(flags_ & DSBCAPS_CTRLPAN) || pan < DSBPAN_LEFT || pan > DSBPAN_RIGHT) return DSERR_INVALIDPARAM;
  pan_ = pan;
  return DS_OK;
}

int32_t Buffer::SetFrequency(uint32_t frequency) {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  note(SET_FREQUENCY, this, frequency);
  if (!(flags_ & DSBCAPS_CTRLFREQUENCY) ||
      (frequency != 0 && (frequency < DSBFREQUENCY_MIN || frequency > DSBFREQUENCY_MAX)))
    return DSERR_INVALIDPARAM;
  frequency_ = frequency;
  return DS_OK;
}

int32_t Buffer::Stop() {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  note(STOP, this);
  playing_ = false;
  return DS_OK;
}

int32_t Buffer::Unlock(void*, uint32_t n1, void*, uint32_t n2) {
  note(UNLOCK, this, n1, n2);
  return DS_OK;
}

uint32_t Buffer::Release() {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  note(RELEASE, this);
  if (primary_) {
    primaryBuffer = nullptr;
  } else {
    for (Buffer** p = &buffers; *p; p = &(*p)->next_)
      if (*p == this) {
        *p = next_;
        break;
      }
  }
  delete this;
  return 0;
}

int32_t Device::CreateSoundBuffer(const BufferDesc* desc, Buffer** out, void*) {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  Buffer* b = new Buffer;
  b->flags_ = desc->flags;
  b->id_ = nextId++;
  if (desc->flags & DSBCAPS_PRIMARYBUFFER) {
    b->primary_ = true;
    primaryBuffer = b;
  } else {
    if (!desc->format || desc->bufferBytes == 0) {
      delete b;
      *out = nullptr;
      return DSERR_INVALIDPARAM;
    }
    b->format_ = *desc->format;
    b->bytes_ = desc->bufferBytes;
    b->data_ = static_cast<uint8_t*>(std::calloc(desc->bufferBytes, 1));
    b->next_ = buffers;
    buffers = b;
  }
  *out = b;
  return DS_OK;
}

int32_t Device::SetCooperativeLevel(void*, uint32_t) { return DS_OK; }

uint32_t Device::Release() {
  if (audioOut.close) audioOut.close();
  std::lock_guard<std::recursive_mutex> g(mixLock());
  while (buffers) buffers->Release();
  if (primaryBuffer) primaryBuffer->Release();
  deviceMade = false;
  return 0;
}

const WaveFormat& Device::primaryFormat() const { return mixFormat; }

int32_t DirectSoundCreate(void*, Device** out, void*) {
  *out = nullptr;
  if (audioOut.open && !audioOut.open(22050)) return DSERR_NODRIVER;
  deviceMade = true;
  mixFormat = WaveFormat{1, 2, 22050, 88200, 4, 16, 0};
  *out = &theDevice;
  return DS_OK;
}

// Each playing buffer's frames, at its frequency over the mix's rate (the nearest frame), mono to both sides, scaled
// by its volume and pan as DirectSound's levels (hundredths of a decibel; the pan lowers the other side), added and
// clipped. A buffer played once stops at its end, its cursor back at the start; one looping wraps.
void mix(int16_t* out, int32_t frames) {
  std::lock_guard<std::recursive_mutex> g(mixLock());
  const int32_t outChannels = mixFormat.channels ? mixFormat.channels : 2;
  const double outRate = mixFormat.samplesPerSec ? double(mixFormat.samplesPerSec) : 22050.0;
  std::fill(out, out + size_t(frames) * size_t(outChannels), int16_t(0));
  if (!primaryBuffer || !primaryBuffer->playing_) return;
  static thread_local int32_t* acc = nullptr;
  static thread_local size_t accSize = 0;
  const size_t need = size_t(frames) * 2;
  if (accSize < need) {
    std::free(acc);
    acc = static_cast<int32_t*>(std::malloc(need * sizeof(int32_t)));
    accSize = need;
  }
  std::fill(acc, acc + need, 0);
  for (Buffer* b = buffers; b; b = b->next_) {
    if (!b->playing_) continue;
    const WaveFormat& f = b->format_;
    const uint32_t fb = frameBytes(f);
    const uint32_t count = b->bytes_ / fb;
    if (count == 0 || (f.bitsPerSample != 8 && f.bitsPerSample != 16)) continue;
    const double step = double(b->frequency_ ? b->frequency_ : f.samplesPerSec) / outRate;
    const double v = gain(b->volume_);
    const double left = v * (b->pan_ > 0 ? gain(-b->pan_) : 1.0);
    const double right = v * (b->pan_ < 0 ? gain(b->pan_) : 1.0);
    for (int32_t i = 0; i < frames && b->playing_; ++i) {
      const uint8_t* s = b->data_ + uint32_t(b->position_) * fb;
      int32_t l, r;
      if (f.bitsPerSample == 8) {
        l = (int32_t(s[0]) - 128) << 8;
        r = f.channels > 1 ? (int32_t(s[1]) - 128) << 8 : l;
      } else {
        int16_t a, c;
        std::memcpy(&a, s, 2);
        c = a;
        if (f.channels > 1) std::memcpy(&c, s + 2, 2);
        l = a;
        r = c;
      }
      acc[2 * i] += int32_t(std::lround(l * left));
      acc[2 * i + 1] += int32_t(std::lround(r * right));
      b->position_ += step;
      if (b->position_ >= double(count)) {
        if (b->looping_) {
          b->position_ = std::fmod(b->position_, double(count));
        } else {
          b->playing_ = false;
          b->position_ = 0;
        }
      }
    }
  }
  for (int32_t i = 0; i < frames; ++i) {
    const int32_t l = std::clamp(acc[2 * i], -32768, 32767);
    const int32_t r = std::clamp(acc[2 * i + 1], -32768, 32767);
    if (outChannels == 1) {
      out[i] = int16_t((l + r) / 2);
    } else {
      out[2 * i] = int16_t(l);
      out[2 * i + 1] = int16_t(r);
    }
  }
}

}  // namespace dsound
