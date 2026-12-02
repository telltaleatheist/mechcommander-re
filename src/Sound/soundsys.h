#pragma once
// The game's sound (the original's G:\mcx\Sound\Soundsys.cpp): effects from SOUND.PAK on channels 1-13, Betty from
// BETTY.PAK on 14, fire and radio static on 15, the pilots' radio messages on 0, the music streamed on 16 and 17 with
// a cross-fade, and which tune plays when. Over the sound renderer (src/GameOS/). docs/sound.md.
#include <cstdint>

#include "Lib/cvmath.h"

class PacketFile;
class UserHeap;
class File;
struct RadioData;

// One sound effect (SoundBite, 0x18 bytes): sound.snd's [SoundBiteN].
struct SoundBite {
  uint32_t priority = 0;    // +0x00
  uint32_t cache = 0;       // +0x04
  uint32_t soundId = 0;     // +0x08
  uint32_t biteSize = 0;    // +0x0c
  uint8_t* biteData = nullptr;  // +0x10 the WAV, from SOUND.PAK's packet of the bite's number
  float volume = 0;         // +0x14
};

// The channels (MC2's names for them).
constexpr int32_t RADIO_CHANNEL = 0, BETTY_CHANNEL = 14, FIRE_CHANNEL = 15, STREAM1CHANNEL = 16,
                  STREAM2CHANNEL = 17, MAX_DIGITAL_SAMPLES = 16;

class SoundSystem {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00738200 ??0SoundSystem@@QAE@XZ (SoundSystem::SoundSystem): nothing set.
  SoundSystem() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00738240 ??1SoundSystem@@QAE@XZ (SoundSystem::~SoundSystem): destroy's body, a copy.
  ~SoundSystem() { destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00738250 ?init@SoundSystem@@QAEXXZ (SoundSystem::init): the renderer installed with 18
  // channels, the fields cleared.
  void init();
  // MCX.EXE 2.99.7.2601 @ 0x00738420 ?destroy@SoundSystem@@QAEXXZ (SoundSystem::destroy)
  void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x00738510 ?startSmackerSound@SoundSystem@@QAEXXZ. Empty; never called; preserved.
  void startSmackerSound() {}
  // MCX.EXE 2.99.7.2601 @ 0x00738520 ?init@SoundSystem@@QAEJPAD@Z (SoundSystem::init): `name`.snd read (sound.snd).
  int32_t init(const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x00738dc0 ?dumpCachedSamples@SoundSystem@@IAEJKJ@Z. Never called; preserved.
  int32_t dumpCachedSamples(uint32_t, int32_t) { return int32_t(0xabba0008); }
  // MCX.EXE 2.99.7.2601 @ 0x00738dd0 ?preloadSoundBite@SoundSystem@@IAEPAUSoundBite@@J@Z
  SoundBite* preloadSoundBite(int32_t bite);
  // MCX.EXE 2.99.7.2601 @ 0x00738e50 ?loadBettySample@SoundSystem@@IAEPAEJ@Z
  uint8_t* loadBettySample(int32_t sample);
  // MCX.EXE 2.99.7.2601 @ 0x00738ee0 ?removeQueuedMessage@SoundSystem@@IAEXJ@Z
  void removeQueuedMessage(int32_t index);
  // MCX.EXE 2.99.7.2601 @ 0x00738fe0 ?checkMessage@SoundSystem@@QAEHPAVMechWarrior@@EK@Z
  int32_t checkMessage(void* pilot, uint8_t priority, uint32_t type);
  // MCX.EXE 2.99.7.2601 @ 0x00739040 ?queueRadioMessage@SoundSystem@@QAEJPAURadioData@@@Z
  int32_t queueRadioMessage(RadioData* message);
  // MCX.EXE 2.99.7.2601 @ 0x00739160 ?purgeSoundSystem@SoundSystem@@QAEXXZ (SoundSystem::purgeSoundSystem)
  void purgeSoundSystem();
  // MCX.EXE 2.99.7.2601 @ 0x00739390 ?playStaticNoise@SoundSystem@@QAEXXZ (SoundSystem::playStaticNoise)
  void playStaticNoise();
  // MCX.EXE 2.99.7.2601 @ 0x00739500 ?stopStaticNoise@SoundSystem@@QAEXXZ (SoundSystem::stopStaticNoise)
  void stopStaticNoise();
  // MCX.EXE 2.99.7.2601 @ 0x00739530 ?update@SoundSystem@@QAEXXZ (SoundSystem::update)
  void update();
  // MCX.EXE 2.99.7.2601 @ 0x0073a2e0 ?playDigitalMusic@SoundSystem@@QAEJJ_N@Z (SoundSystem::playDigitalMusic)
  int32_t playDigitalMusic(int32_t tune, bool loop);
  // MCX.EXE 2.99.7.2601 @ 0x0073a5d0 ?playBettySample@SoundSystem@@QAEJK@Z (SoundSystem::playBettySample)
  int32_t playBettySample(uint32_t sample);
  // MCX.EXE 2.99.7.2601 @ 0x0073a690 ?isPlayingSample@SoundSystem@@QAEHJ@Z (SoundSystem::isPlayingSample)
  int32_t isPlayingSample(int32_t bite);
  // MCX.EXE 2.99.7.2601 @ 0x0073a6c0 ?isChannelPlaying@SoundSystem@@QAEHJ@Z (SoundSystem::isChannelPlaying)
  int32_t isChannelPlaying(int32_t channel);
  // MCX.EXE 2.99.7.2601 @ 0x0073a6f0 ?playDigitalSample@SoundSystem@@QAEJKKPAVGameObject@@HH@Z
  int32_t playDigitalSample(uint32_t bite, uint32_t unused, void* object, int32_t ambient, int32_t farther);
  // MCX.EXE 2.99.7.2601 @ 0x0073abc0 ?playMidiMusic@SoundSystem@@QAEJKKK@Z. Never called; preserved.
  int32_t playMidiMusic(uint32_t, uint32_t, uint32_t) { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x0073abd0 ?stopDigitalSample@SoundSystem@@QAEXK@Z: faded out (update), if playing.
  void stopDigitalSample(uint32_t channel);
  // MCX.EXE 2.99.7.2601 @ 0x0073ac10 ?stopDigitalMusic@SoundSystem@@QAEXXZ (SoundSystem::stopDigitalMusic)
  void stopDigitalMusic();
  // MCX.EXE 2.99.7.2601 @ 0x0073ac80 ?stopMidiMusic@SoundSystem@@QAEXXZ. Empty; never called; preserved.
  void stopMidiMusic() {}
  // MCX.EXE 2.99.7.2601 @ 0x0073ac90 ?setDigitalMasterVolume@SoundSystem@@QAEXE@Z. Empty; never called; preserved.
  void setDigitalMasterVolume(uint8_t) {}
  // MCX.EXE 2.99.7.2601 @ 0x0073aca0 ?setMidiMasterVolume@SoundSystem@@QAEXE@Z. Empty; never called; preserved.
  void setMidiMasterVolume(uint8_t) {}
  // MCX.EXE 2.99.7.2601 @ 0x0073acb0 ?getDigitalMasterVolume@SoundSystem@@QAEJXZ. 0; never called; preserved.
  int32_t getDigitalMasterVolume() { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x0073acc0 ?getMidiMasterVolume@SoundSystem@@QAEJXZ. 0; never called; preserved.
  int32_t getMidiMasterVolume() { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x0073acd0 ?playCDMusic@SoundSystem@@QAEJK@Z (SoundSystem::playCDMusic). Never called;
  // preserved. FIX (A): MCI's CD audio has no stand-in; the device never opens (MCIERR_DEVICE_OPEN... see .cpp).
  int32_t playCDMusic(uint32_t track);
  // MCX.EXE 2.99.7.2601 @ 0x0073adc0 ?playPilotSpeech@SoundSystem@@QAEJPADJ@Z (SoundSystem::playPilotSpeech)
  int32_t playPilotSpeech(const char* pakName, int32_t packet);
  // MCX.EXE 2.99.7.2601 @ 0x0073af40 ?stopCDMusic@SoundSystem@@QAEXXZ. Never called; preserved.
  void stopCDMusic();
  // MCX.EXE 2.99.7.2601 @ 0x0073af60 ?playABLDigitalMusic@SoundSystem@@QAEXJ@Z (SoundSystem::playABLDigitalMusic)
  void playABLDigitalMusic(int32_t tune);
  // MCX.EXE 2.99.7.2601 @ 0x0073afd0 ?stopABLMusic@SoundSystem@@QAEXXZ (SoundSystem::stopABLMusic)
  void stopABLMusic();
  // MCX.EXE 2.99.7.2601 @ 0x0073afe0 ?playABLSFX@SoundSystem@@QAEXJ@Z (SoundSystem::playABLSFX)
  void playABLSFX(int32_t bite) { playDigitalSample(uint32_t(bite), 1, nullptr, 0, 0); }
  // MCX.EXE 2.99.7.2601 @ 0x0073b000 ?playABLVideo@SoundSystem@@QAEXJ@Z. Empty; preserved.
  void playABLVideo(int32_t) {}
  // MCX.EXE 2.99.7.2601 @ 0x0073b010 ?moveFromQueueToPlaying@SoundSystem@@QAEXXZ
  void moveFromQueueToPlaying();
  // MCX.EXE 2.99.7.2601 @ 0x0073b060 ?removeCurrentMessage@SoundSystem@@QAEXXZ
  void removeCurrentMessage();

  // The tunes' state (MC2 has none of these): which kind of tune last started, so update picks the next.
  int32_t unknown00[4] = {};          // +0x000 never touched
  int32_t ready = 0;                  // +0x010 init(name) done
  uint32_t sampleRate = 0;            // +0x014
  uint32_t bitDepth = 0;              // +0x018
  uint32_t numChannels = 0;           // +0x01c
  UserHeap* soundHeap = nullptr;      // +0x020
  void* handle[18] = {};              // +0x024 each channel's sound resource (16, 17: the two music streams)
  int32_t channelSampleId[16] = {};   // +0x06c the bite playing (-1 none)
  int32_t channelInUse[16] = {};      // +0x0ac taken this frame
  vector_3d channelPosition[16] = {}; // +0x0ec where the sound is
  int32_t fadeDown[16] = {};          // +0x1ac fading out (update)
  uint32_t numSoundBites = 0;         // +0x1ec
  SoundBite* sounds = nullptr;        // +0x1f0
  uint8_t* bettySoundBite = nullptr;  // +0x1f4
  float maxSoundDistance = 0;         // +0x1f8
  PacketFile* soundDataFile = nullptr;   // +0x1fc SOUND.PAK
  PacketFile* bettyDataFile = nullptr;   // +0x200 BETTY.PAK
  uint32_t cdDevice = 0;              // +0x204 MCI's
  int32_t unknown208 = 0;             // +0x208
  int32_t unknown20c = 0;             // +0x20c
  int32_t stream1Active = 0;          // +0x210
  int32_t stream2Active = 0;          // +0x214
  int32_t unknown218[2] = {};         // +0x218
  File* stream1File = nullptr;        // +0x220 never opened; closed when there
  File* stream2File = nullptr;        // +0x224
  char** digitalMusicIds = nullptr;   // +0x228 [DigitalMusic] DMSn: each tune's file name
  int32_t* digitalMusicLoopFlags = nullptr;  // +0x22c DMSLoopn, read, never used
  int32_t numDMS = 0;                 // +0x230
  uint32_t digitalStreamBufferSize = 0;  // +0x234
  int32_t unknown238[4] = {};         // +0x238
  uint32_t digitalStreamBitDepth = 0; // +0x248
  uint32_t digitalStreamChannels = 0; // +0x24c
  uint32_t streamSampleRate = 0;      // +0x250
  float streamFadeDownTime = 0;       // +0x254 seconds
  float stream1Time = 0;              // +0x258 its fade: > 0 in, < 0 out (seconds left)
  float stream2Time = 0;              // +0x25c
  int32_t currentMusicId = -1;        // +0x260
  RadioData* currentMessage = nullptr;  // +0x264
  int32_t messagesInQueue = 0;        // +0x268
  RadioData* queue[8] = {};           // +0x26c in order of priority
  int32_t currentFragment = 0;        // +0x28c
  int32_t playingNoise = 0;           // +0x290 the fragment's static, not its words
  int32_t messageDone = 0;            // +0x294 the radio channel is free for the next message
  uint8_t sfxVolume = 0x7f;           // +0x298 (of 128)
  uint8_t radioVolume = 0x7f;         // +0x299
  uint8_t musicVolume = 0x7f;         // +0x29a
  int32_t contactTune = 0;            // +0x29c a contact tune (5-7) started
  int32_t combatTune = 0;             // +0x2a0 a combat tune (14-19)
  int32_t unknown2a4 = 0;             // +0x2a4
  int32_t missionTune = 0;            // +0x2a8 one of 0-4
  int32_t enemyDoneTune = 0;          // +0x2ac 12
  int32_t friendlyDoneTune = 0;       // +0x2b0 13
  int32_t ablTune = 0;                // +0x2b4 a mission script's
  int32_t ambientTune = 0;            // +0x2b8 21
};

// The game's pieces the sound reaches, not yet ported (each a hook; nullptr: as the game is before a mission).
struct SoundGame {
  void (*checkAnyoneInCombat)() = nullptr;      // Scenario::checkAnyoneInCombat (0x00738150): inCombat, inContact
  bool (*eyePosition)(float* x, float* y) = nullptr;  // eye (0x007f0918) is there: its position (+0xbc, +0xc0)
  void (*objectPosition)(void* object, float* x, float* y) = nullptr;  // GameObject's position (vtable +0x6c)
  UserHeap* (*logisticsHeap)() = nullptr;       // globalLogPtr (0x00808634)'s heap (+0x23c), nullptr without it
  bool (*tacticalMap)() = nullptr;              // Terrain::terrainTacticalMap is there
  bool (*tacticalMapShowing)() = nullptr;       // and is neither hidden (vtable +0x10c) nor minimized (+0x7c4)
  void (*setStar)(void* pilot) = nullptr;       // VideoWindow::SetStar(the map's video window (+0x744), pilot)
  // A radio message's face: aSmackerWindow::startSmackerMovie(window, smack, 0) (true when it started), then the
  // window at depth 0x5a (vtable +0x78), added to screenWindow (+0x28) and shown (+0x40).
  bool (*startMessageMovie)(void* window, void* smack) = nullptr;
  void (*stopMessageMovie)(void* window) = nullptr;    // its end (vtable +0x134)
  void (*deleteMessageMovie)(void* window) = nullptr;  // deleted (its deleting destructor)
};
extern SoundGame soundGame;

extern SoundSystem* soundSystem;      // 0x00809454
extern int32_t useSound;              // 0x007a5460 1; system.cfg's [UseSound]
extern int32_t useMusic;              // 0x007a2f10 1; [UseMusic]
extern int32_t SFXVolume;             // 0x007a5494 64; the options screen's
extern int32_t RadioVolume;           // 0x007a5490 64
extern int32_t MusicVolume;           // 0x007a548c 64
extern uint32_t soundHeapSize;        // 0x00809458
extern int32_t lastBettyId;           // 0x00809478
extern uint8_t* noiseData;            // 0x00809480 the radio's static
extern char CDsoundPath[80];          // 0x007a9e80 systemInit's (system.cfg's CDsoundPath)
extern int32_t inCombat;              // 0x0080945c
extern int32_t inContact;             // 0x00809460
extern int32_t friendlyDestroyed;     // 0x00809464
extern int32_t enemyDestroyed;        // 0x00809468
extern int32_t justInCombat;          // 0x0080946c
extern int32_t somethingOnFire;       // 0x00809470
extern int32_t currentPilotSpeech;    // 0x00809474
extern uint8_t* pilotLogisticsSpeechPtr;  // 0x0080947c
extern int32_t startMusic;            // 0x00809410 the mission's opening tune still to come (the game's)
extern int32_t InDemo;                // 0x00808798 the demo's (a contact tune never follows combat)
// The game's others it reads: events.scenario (0x00809404), events.CurPlanet (0x00807fe8: 1 is Desperate Measures's
// campaign, its own tunes 25 on), events.turn, events.scenarioTime, shell.frameLength (0x00794730, a frame's seconds).

// MCX.EXE 2.99.7.2601 @ 0x00738210 ?WaveDataOK@@YAHPAE@Z (WaveDataOK): a RIFF WAVE image.
int32_t WaveDataOK(const uint8_t* data);
// MCX.EXE 2.99.7.2601 @ 0x0073a1c0 ?openWaveFile@@YAJPAVFile@@AAK111@Z (openWaveFile). Never called; preserved.
int32_t openWaveFile(File* file, uint32_t& bits, uint32_t& channels, uint32_t& rate, uint32_t& size);
