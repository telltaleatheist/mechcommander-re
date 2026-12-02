// The sound renderer's sounds (the original's L:\mcx\Game OS\Sound Renderer\Sound Resource.cpp): docs/sound.md.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "GameOS/soundrenderer.h"
#include "Lib/File.h"
#include "Lib/aError.h"
#include "Lib/win32file.h"
#include "gui/mouse.h"

SRLinkedList m_soundResources;
int32_t readEntries = 0;

namespace {
constexpr uint32_t RIFF = 0x46464952, WAVE = 0x45564157, FMT = 0x20746d66, DATA = 0x61746164;

char* copyName(const char* name) {
  const size_t n = std::strlen(name) + 1;
  char* s = static_cast<char*>(std::malloc(n));
  std::memcpy(s, name, n);
  return s;
}

// ~File, then File's operator delete, as the original.
void freeFile(File* f) {
  f->File::~File();
  File::operator delete(f);
}

uint32_t u32(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return v;
}
}  // namespace

void SRLinkedList::add(SoundResource* item) {
  SRLink* link = new SRLink;
  link->item = item;
  if (!head) {
    link->next = nullptr;
    link->prev = nullptr;
    ++count;
    head = link;
    return;
  }
  SRLink* last = head;
  while (last->next) last = last->next;
  last->next = link;
  link->prev = last;
  link->next = nullptr;
  ++count;
}

void SRLinkedList::remove(SoundResource* item) {
  SRLink* first = head;
  if (!first) return;  // the original reads the empty list's head (none is ever destroyed with the list empty)
  SRLink* second = first->next;
  if (first->item == item) {
    --count;
    head = second;
    first->prev = nullptr;
    delete first;
    return;
  }
  SRLink* before = first;
  for (SRLink* l = second; l; before = l, l = l->next) {
    if (l->item != item) continue;
    before->next = l->next;
    if (l->next) l->next->prev = before;
    --count;
    delete l;
    return;
  }
}

SRLinkedList::~SRLinkedList() {
  while (head) {
    SRLink* l = head;
    head = l->next;
    --count;
    l->prev = nullptr;
    delete l;
  }
}

// gos_CreateSoundResource: a new sound (nullptr when there's no memory).
void gos_CreateSoundResource(void** out, const char* name, gosEnum_SoundResourceType type, uint32_t flags) {
  *out = new SoundResource(name, type, flags);
}

// Every channel playing it stopped and let go of it, then the sound deleted if it is in the list.
void gos_DestroySoundResource(void* resource) {
  std::lock_guard<std::recursive_mutex> lock(soundCritSec());
  for (int32_t i = 0; i < g_SRData.numChannels; ++i) {
    if (g_SRData.channels[i]->resource == resource) {
      gos_StopChannel(i);
      g_SRData.channels[i]->resource = nullptr;
    }
  }
  for (SRLink* l = m_soundResources.head; l && l->item; l = l->next) {
    if (l->item == resource) {
      delete l->item;
      break;
    }
  }
}

// A file read whole, a WAV image (the caller's memory, kept) or a file opened to stream; then listed.
SoundResource::SoundResource(const char* name, gosEnum_SoundResourceType t, uint32_t f) : type(t), flags(f) {
  if (t == SOUNDRESOURCE_FILE) {
    fileName = copyName(name);
    LoadFile();
  } else if (t == SOUNDRESOURCE_MEMORY) {
    data = reinterpret_cast<uint8_t*>(const_cast<char*>(name));
    OpenFromMemory();
  } else if (t == SOUNDRESOURCE_STREAM) {
    fileName = copyName(name);
    Open();
  }
  m_soundResources.add(this);
}

// The name freed, a stream's format and file let go, the sound out of the list. Quirk (kept): a file read whole
// keeps its image (LoadFile's, never freed), and a stream's file is closed only here.
SoundResource::~SoundResource() {
  if (fileName) std::free(fileName);
  File* f = stream;
  fileName = nullptr;
  if (f) {
    if (format) {
      std::free(format);
      format = nullptr;
    }
    f->close();
    freeFile(f);
    stream = nullptr;
  }
  m_soundResources.remove(this);
}

// FIX (A): CreateFileA and its kin are win32file's. Quirk (kept): a missing file is INVALID_HANDLE_VALUE in the
// original, which isn't the 0 it checks; the stand-in's is nullptr, so here it is the Fatal (nothing reaches this).
void SoundResource::LoadFile() {
  win32::HANDLE h = win32::CreateFileA(fileName, win32::GENERIC_READ, win32::OPEN_EXISTING);
  if (!h) Fatal(0xffffffff, "Cannot load sound resource!\n");
  const uint32_t size = win32::GetFileSize(h);
  fileSize = size;
  data = static_cast<uint8_t*>(std::malloc(size));
  if (data) {
    uint32_t got;
    win32::ReadFile(h, data, size, &got);
  }
  GetWaveInfo(data, &format, &waveData, &waveSize);
  win32::CloseHandle(h);
}

// The fmt and data chunks of a RIFF WAVE image, walking its chunks (to the RIFF's own length).
void SoundResource::GetWaveInfo(uint8_t* riff, dsound::WaveFormat** fmt, uint8_t** wave, uint32_t* size) {
  const uint32_t length = u32(riff + 4);
  uint8_t* p = riff + 12;
  if (u32(riff) != RIFF || u32(riff + 8) != WAVE) Fatal(0xffffffff, "Unknown Sound File Format!");
  uint8_t* end = p + length - 4;
  while (p < end) {
    const uint32_t id = u32(p);
    const uint32_t n = u32(p + 4);
    p += 8;
    if (id == FMT) {
      if (n < 0xe) Fatal(0xffffffff, "Cannot find FMT section!");
      *fmt = reinterpret_cast<dsound::WaveFormat*>(p);
    } else if (id == DATA) {
      *wave = p;
      *size = n;
    }
    p += (n + 1) & ~1u;
  }
}

// `bytes` of the stream: what the file has, then (looping) again from the data's start, or silence after its end.
// Always `bytes`. Quirk (kept): the stream reads on past its data chunk to the file's end, any chunk after it
// played as sound (the disc's music has none: docs/sound.md).
uint32_t SoundResource::Read(uint8_t* buffer, uint32_t bytes, bool loop) {
  ++readEntries;
  if (readEntries > 3) Fatal(bytes, " Recursed more than 3 times into Sound Read ");
  uint32_t got = 0;
  if (stream) got = uint32_t(stream->read(buffer, int32_t(bytes)));
  if (got != bytes) {
    if (loop) {
      Cue();
      const uint32_t more = Read(buffer + got, bytes - got, true);
      --readEntries;
      return more + got;
    }
    uint32_t n;
    if (got == 0) {
      n = bytes;
    } else {
      buffer += got;
      n = bytes - got;
    }
    std::memset(buffer, format->bitsPerSample != 8 ? 0x00 : 0x80, n);
  }
  --readEntries;
  return bytes;
}

void SoundResource::CloseStream() {
  if (format) {
    std::free(format);
    format = nullptr;
  }
  File* f = stream;
  if (f) {
    f->close();
    freeFile(f);
    stream = nullptr;
  }
}

void SoundResource::Cue() {
  if (stream) stream->seek(dataStart, 0);
  readPosition = 0;
}

// The stream's file opened and its RIFF header read: the fmt chunk (PCM only) into a format of its own, the data
// chunk's size cut to whole frames, its length in milliseconds. Any fault is a Fatal naming the file.
void SoundResource::Open() {
  char message[1024];
  File* f = new File;
  stream = f;
  const int32_t error = f->open(fileName, READ, 50);
  if (error != 0) {
    std::snprintf(message, sizeof message, "Could not open Music File %s", fileName);
    Fatal(uint32_t(error), message);
  }
  if (uint32_t(f->readLong()) == RIFF) {
    f->readLong();
    if (uint32_t(f->readLong()) == WAVE) {
      uint32_t id = uint32_t(f->readLong());
      while (id != FMT && f->eof() == 0) {
        const uint32_t n = uint32_t(f->readLong());
        f->seek(int32_t((n + 1) & ~1u), 1);
        id = uint32_t(f->readLong());
      }
      if (f->eof() != 0) {
        std::snprintf(message, sizeof message, "Music File %s Has No FMT Chunk ", fileName);
        Fatal(0xffffffff, message);
      }
      dsound::WaveFormat* w = static_cast<dsound::WaveFormat*>(std::malloc(sizeof(dsound::WaveFormat)));
      format = w;
      const int32_t fmtLength = f->readLong();
      const int32_t next = fmtLength + int32_t(f->logicalPosition);
      uint32_t v = uint32_t(f->readLong());
      w->formatTag = uint16_t(v);
      if (uint16_t(v) != 1) {
        std::snprintf(message, sizeof message, "Music File %s Not Microsoft Format", fileName);
        Fatal(0xffffffff, message);
      }
      w->channels = uint16_t(v >> 16);
      w->samplesPerSec = uint32_t(f->readLong());
      w->avgBytesPerSec = uint32_t(f->readLong());
      v = uint32_t(f->readLong());
      w->blockAlign = uint16_t(v);
      w->bitsPerSample = uint16_t(v >> 16);
      w->cbSize = 0;
      f->seek(next, 0);
      id = uint32_t(f->readLong());
      while (id != DATA) {
        if (f->eof() != 0) break;
        const uint32_t n = uint32_t(f->readLong());
        f->seek(int32_t((n + 1) & ~1u), 1);
        id = uint32_t(f->readLong());
      }
      if (f->eof() != 0) {
        std::snprintf(message, sizeof message, "Music File %s Has No DATA Chunk ", fileName);
        Fatal(0xffffffff, message);
      }
      const uint32_t size = uint32_t(f->readLong());
      const int32_t bits = int32_t(uint32_t(w->bitsPerSample) * uint32_t(w->channels));
      streamSize = size & ~(uint32_t(bits / 8) - 1u);
      dataStart = int32_t(f->logicalPosition);
      Cue();
      milliseconds = uint32_t(int64_t(uint64_t(streamSize) * 1000u) / int64_t(format->avgBytesPerSec));
      return;
    }
    std::snprintf(message, sizeof message, "Music File %s Not a WAVE file", fileName);
  } else {
    std::snprintf(message, sizeof message, "Music File %s Not a RIFF file", fileName);
  }
  Fatal(0xffffffff, message);
  if (f) {
    f->close();
    freeFile(f);
    stream = nullptr;
  }
  if (format) {
    std::free(format);
    format = nullptr;
  }
}

void SoundResource::OpenFromMemory() { GetWaveInfo(data, &format, &waveData, &waveSize); }
