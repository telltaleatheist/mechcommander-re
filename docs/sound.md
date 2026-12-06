# Sound

The game's sound effects, radio voices, Betty and music: three layers in the original, each ported as written, over
a DirectSound of our own that SDL 3 plays (MC1-41).

| Layer | Original | Port |
|---|---|---|
| The sound renderer: 18 channels, sounds from memory or streamed from a file | `Game OS\Sound Renderer\` (`Sound Renderer.cpp`, `Sound Channel.cpp`, `Sound Resource.cpp`, `Sound Timer.cpp`) | `src/GameOS/soundrenderer.h`, `soundchannel.cpp`, `soundresource.cpp`, `soundrenderer.cpp` |
| `SoundSystem`: which sound plays where, the music, the radio queue, Betty | `Sound\Soundsys.cpp` | `src/Sound/soundsys.h`, `soundsys.cpp` |
| `Radio`: each pilot's spoken lines | `Sound\radio.cpp` | `src/Sound/radio.h`, `radio.cpp` |
| DirectSound | `dsound.dll` | `src/GameOS/dsound.h`, `dsound.cpp` (FIX (A)) |
| The sound card | Windows | `src/frontend/sdl/audio_sdl.cpp` (FIX (A)) |

Every function carries its address line; the ones nothing calls are ported and marked "Never called; preserved".

## The files

- `data\sound\sound.snd` (in `MISC.FST`, a FIT file): `[SoundSetup]` (22,050 Hz, 16-bit, stereo, a sound heap of
  2,047,999 bytes, `maxSoundDistance` 2800), 82 `[SoundBiteN]` blocks (each a packet of `SOUND.PAK`, its priority,
  cache flag and volume), `[DigitalMusic]` (`NumDMS` 49, `streamFadeDownTime` 1.0 seconds, `DMSn` each tune's file
  name, `DMSLoopn` read and never used).
- `SOUND.PAK` (the bites, each a WAV image), `BETTY.PAK` (Betty's 38 lines), `NOISE.PAK` (the radio's static), each
  pilot's own `.PAK` of lines (`Radio::init`), `RADIO.CSV` (the 40 message types).
- The music: `data\sound\MUSICnn.WAV`, 40 files, streamed. Tunes 0-23 are the original campaign's, 25-48 Desperate
  Measures's own (some the same files). Two names have no file: 24, `opvid1` (the opening movie's name; sound.snd says
  "NOT USED -- DO NOT REMOVE!!!"), and 32, `music32`, Desperate Measures's third contact tune, which isn't on the disc.
  Both play nothing (`playDigitalMusic` checks the file is there).

- **Startup (`SoundSystem::init`):** the renderer is installed with 18 channels and its DirectSound is given to the
  movies; every field is cleared, and the channels' volume and pan controls are turned on. The sound heap is made
  and `soundPath` loads `[SoundSetup]` (the volume bytes come from the options, not the file), the sound heap,
  `name`.PAK and BETTY.PAK, each `[SoundBiteN]` (preloading those that ask for it), and `[DigitalMusic]`'s tunes. Any
  fault there is an Assert. Without sound, only the music's state is cleared. `wcSampleRate`, `wcBitDepth` and
  `wcChannels` are read from the file and never used.
- **Shutdown (`SoundSystem::destroy`):** lets go of the samples, the music, the radio, the two .PAKs and the heap.
  `purgeSoundSystem` stops and lets go of every sound first: the music, the radio (and every pilot's radio), the
  samples and Betty.
- **The logistics speech (`playPilotSpeech`):** the packet of `pakName`.PAK in `CDsoundPath`, read into the logistics
  heap, plays on channel 0 unless a line is still there. It returns 0 when it plays (or there are no logistics
  screens), 1 without memory, and otherwise the PacketFile's error.
- **Freeing a `File`:** the original runs `~File` (or `~PacketFile`), then `File`'s operator delete.
- **Betty's sample** is read from BETTY.PAK into her buffer, made anew for each play. Her line `0-37` plays on
  channel 14 at the radio's volume, or -1 comes back.
- **Quirk (kept), `openWaveFile`:** a file without the chunk it looks for reads on to its end and past. Never called.

## DirectSound

The renderer calls DirectSound through COM: `DirectSoundCreate`, `SetCooperativeLevel`, a primary buffer set to
22,050 Hz 16-bit stereo and played, then a secondary buffer for each sound (`CreateSoundBuffer`, `Lock`, `Unlock`,
`Play`, `Stop`, `GetStatus`, `GetCurrentPosition`, `SetCurrentPosition`, `SetVolume`, `SetPan`, `SetFrequency`).
The stand-in (`dsound::Device`, `dsound::Buffer`) has the same calls with the same results: a buffer's bytes are its
own memory, `Lock` gives one or two parts of it (wrapping at its end), the cursors move as the mixer plays, levels
are DirectSound's (hundredths of a decibel; volume -10000..0, pan -10000..10000), and a value out of range is refused
with `DSERR_INVALIDPARAM`, the old one kept. The renderer's own buffers and its refills are as the original's.

`dsound::trace` notes every call on a buffer (its vtable offset, the buffer, the arguments): the differential tests
compare the original's calls with the port's one by one.

## What reaches the speakers

`dsound::mix` adds every playing buffer into the primary format: each at its frequency over the mix's rate (the
nearest frame), mono to both sides, scaled by its volume and pan as DirectSound's levels
(`10^(level/2000)`), clipped. A buffer played once stops at its end with its cursor back at the start; a looping one
wraps. SDL 3's audio thread pulls it (`SDL_OpenAudioDeviceStream`, signed 16-bit stereo at 22,050 Hz): FIX (A).
With no sound device, or under `SDL_AUDIO_DRIVER=dummy` (every test), the mix still runs and nothing is heard.
`sdlfe::captureAudio` keeps a copy of what is handed to SDL, for the tests.

## The channels

| Channel | What | Set by |
|---|---|---|
| 0 | The radio (static, then the words) and the pilots' logistics speech | `update`, `playPilotSpeech` |
| 1-9 | Sound effects | `playDigitalSample` |
| 10 | Never used | |
| 11-13 | Ambient sounds (one of each bite at a time, stopped when too far from the eye) | `playDigitalSample(ambient)` |
| 14 | Betty | `playBettySample` |
| 15 | A building on fire (bite 22, looped); the static as a mission loads (`playStaticNoise`, looped and marked to fade out at once) | `update`, `Scenario::init` |
| 16, 17 | Music: the new tune fades in on one while the old fades out on the other | `playDigitalMusic` |

## Volume and pan

- **Volume:** `gos_SetChannelVolume` takes 0..1 and gives DirectSound `-2000 - ftol(v * -2000)`: 1 is full, 0 is
  -20 dB, never silent. A sound "faded out" by `update` (`fadeDown`, a sixty-fourth a frame) is stopped when it
  reaches 0; the music's fade ends there too. Effects play at `sfxVolume` (the options screen's, out of 128) times
  the bite's own volume; the radio and Betty at `radioVolume`; the music at `musicVolume`.
- **Pan:** `gos_SetChannelPanning` takes -1..1 but cuts it to a whole number before scaling (`ftol(pan) * 10000`), so
  only -1, 0 and 1 move a sound. `playDigitalSample` works out a pan for every effect (below) and never asks for
  more than a half: in the original every sound in the game is in the middle (docs/discoveries.md). **FIX (bug)**,
  behind the bug-fix switch (MC1-45): scaled first (`ftol(pan * 10000)`), so a sound 30 degrees to the left gets
  -1640, the right side 16.4 dB down; straight to one side, 50 dB.
- **Frequency:** `gos_SetChannelFrequency` (clamped to 100,000) and the frequency property are never used.

## Sound effects

`playDigitalSample(bite, priority, object, ambient, farther)`: nothing when the bite plays already, is past the list,
or is farther from the eye than `maxSoundDistance` (15 times that with `farther`). The distance is compared squared,
in double, as the x87 had it. A free channel 1-9 is taken (ambient: 11-13, refused when one of them plays the bite
already). The bite's WAV is loaded from `SOUND.PAK` into the sound heap the first time (`preloadSoundBite`).

The pan: the listener faces up the screen, turned 45 degrees. The angle between that and the sound
(`acos` of the two unit vectors' dot product, in degrees, negative when the sound is to the left), folded to
-90..90, gives `64 ± floor(angle / 90 * 64)`; the channel's pan is `(p - 64) / 128`.

**The C runtime's `acos` and the game's `_matherr`** (`src/crt/acos.h`): a sound straight behind the listener gives a
dot product a hair past -1. The platform's `acos` gives NaN there; VC6's raises a domain error that the game's own
`_matherr` (`main.cpp`, 0x0075a9a0) answers with 3.14159265359 (0 past 1; NaN also gives 3.14159265359, the x87
compares counting it below -1). The port has both, checked against the original to the bit (`test_crt_acos.py`).
The angle then comes out a hair over 180 and the pan one step left of the middle.

**A bite that isn't a WAV** (none in the game's SOUND.PAK): its channel's old sound is let go, but the channel keeps
pointing at it. The next sound on that channel lets it go again, which stops whatever sound now sits at that memory
on another channel, if the heap gave it the same address. Kept; it only compares the pointer.

## Streams

A tune is a stream (`SOUNDRESOURCE_STREAM`): the file stays open and a ring buffer of 4,000 ms is filled from it.
`SoundChannel::PlayStream` fills the whole ring and starts it looping; MouseTimer (`updisp.cpp`) refills every
channel that streams on every 11th tick (550 ms), under `soundCritSec`: `ServiceBuffer` takes the bytes from its
write position up to the play cursor (`GetMaxWriteSize`) and reads them from the file (`WriteWaveData`). A tune that
doesn't loop is stopped once its length has played by the clock (`timeGetTime`, the port's steady clock).

- `SoundResource::Read` reads past the data chunk to the file's end (any chunk after it plays as sound; the disc's
  music has none), then starts the file again (looping) or pads with silence.
- **A Fatal for short loops:** each restart is a nested `Read`, and a fourth is a Fatal, "Recursed more than 3 times
  into Sound Read". A looping file shorter than half the ring (two seconds) can reach it. The disc's tunes are all
  far longer.
- FIX (A): the original took `soundCritSec` only round the refill, and the game's thread changed channels without it
  (on one core the timer couldn't land inside a call). Every `gos_` call that changes a channel takes it here.

## The music

`playDigitalMusic(tune, loop)` starts the tune on whichever music channel is free, fading in over
`streamFadeDownTime` (1 second) while the other fades out; refused (`0xabba000e`) when it is the tune playing or both
channels are fading; nothing when it is `NONE` or its file isn't there. Tunes under 5 set `missionTune`. In Desperate
Measures's campaign (`CurPlanet` 1) the tune is the one 25 on.

- **FIX (bug)**, behind the bug-fix switch (MC1-45): the original's "same tune" test compares before the 25 is added,
  so in Desperate Measures's campaign a tune asked for again starts again; the fix compares the tune it will be.
- FIX (A): a tune of 24 or more there reads its name past the list of 49: refused.

The fades (`update`, each frame): a fading tune's time moves toward 0 by the frame's length; its volume is
`|t| / fade * musicVolume` (out) or `(fade - |t|) / fade * musicVolume` (in), clamped to 0..128, cut to a byte, times
1/128. A tune faded out is stopped and let go; one that has ended lets its channel go and clears the eight state
flags (`currentMusicId` back to -1).

Which tune, each frame in a mission (`events.scenario`) once its opening tune has played (`startMusic` 0), after
`Scenario::checkAnyoneInCombat` sets `inCombat` and `inContact`:

| When | Tune |
|---|---|
| No music, in combat | A combat tune, 14-19 (`RandomNumber(6) + 14`), looped |
| No music, in contact | A contact tune, 5-7, once |
| No music otherwise | 21, the ambient tune, looped |
| An enemy destroyed (and neither kill tune playing) | 12, once |
| A friendly destroyed (likewise) | 13, once |
| Combat ends while a combat tune plays | A contact tune (in the demo, 21) |
| Combat starts | A combat tune |

Not while a mission script's tune plays (`ablTune`). The music changes only when `playDigitalMusic` takes the tune;
then the flags are cleared and the one for the new tune set.

- **Fades:** `fadeStream` runs on the x87 at 53 bits: the time is compared before it is stored as a float.
- **CD audio (`playCDMusic`, `stopCDMusic`):** not called anywhere in the game; `stopCDMusic` does nothing, and the
  game's music is the disc's WAVs (fixes.md).
- **Mission script tunes (`playABLDigitalMusic`):** one play, not looped, until `stopABLMusic`. `stopABLMusic` stops
  both music channels, the same as `stopDigitalMusic` (its own copy in the original).
- **MC2 has none of the tune state** (`contactTune`, `combatTune`, `missionTune`, and the rest of the fields listed
  under Layouts).

## The radio

Each MechWarrior has a `Radio`: its `.PAK` of lines and its face movies' name. `Radio::playMessage(type)` asks
`SoundSystem::checkMessage` whether it may (no queued message of the pilot's at a higher priority, none at priority
2 or more of the same type), picks one of the ways the pilot says it (`RADIO.CSV`'s chances, not the one said last),
sometimes the pilot's call sign first (packets 9 or 10), reads the words and the static after into `radioHeap`, makes
the face movie when it is the player's pilot and the tactical map shows its video window, and queues it.

`queueRadioMessage`: any queued message of the same turn and packet is removed; priority 1 stops the one playing and
drops the pilot's others; the message goes in by priority among eight.

- **Quirk (kept):** a message put in ahead of others moves them down, which drops the eighth and then removes the
  one moved into its place. When the queue was full, the dropped one stays in `radioHeap` and is still counted: the
  count is then one more than the queue holds.
- FIX (A): once that queue empties, `update` moves "the next" message to playing, which is none, and the original
  reads its static through it (address 0x50, a crash). Here nothing plays and the count comes down a frame at a time.

`update` plays the message on channel 0 fragment by fragment: the static first (when there is one), then the words,
then the next fragment; past the last, the message is done and the next is moved in. FIX (A): a first fragment with
no static (its packet not in `NOISE.PAK`) would be played from address 0; the channel is left without a sound.

`RADIO.CSV`: a heading, then 40 rows of ten columns (title, priority, shelf life, movie letter, styles, three chances,
"y" when the pilot names itself, the first packet). `loadMessageInfo` reads a twelfth column for `kludgeStyle`, which
the file hasn't: always 0.

- **`Radio::init`:** the first radio made sets up the list and `radioHeap` (200 KB, heap size `0x31fff`). Each radio
  opens its pilot's .PAK, keeps its movies' name, and opens NOISE.PAK once and reads RADIO.CSV once (a Fatal if it
  can't), then joins the list.
- **Quirk (kept), `playMessage`:** when memory runs out part way, the message is freed and then read (its movie), and a
  fragment can be left behind, all inside `radioHeap`.
- **The message's face movie ends and is deleted:** its vtable `+0x134`, then its deleting destructor.
- **`RADIO.CSV`:** a missing column takes its default; a Fatal if a row is missing. The numbers are read with `atoi`,
  as the original does. The twelfth column for `kludgeStyle` is read (`loadMessageInfo`): the file has ten, so
  this is always 0. **Quirk (kept):** the kludge column is the one after the next.
- **The queue:** `QUEUE_FULL` comes back when a message would land last of eight.
- **`playMessage`** returns the message's packet, or `NO_MESSAGE` (`0xfead0003`, -0x152fffd) when it doesn't play.
- **`removeCurrentMessage`** frees the playing message (its fragments; its movie ends and the pilot's star is
  cleared) and stops the radio channel.
- **`Radio` default state:** nothing open, enabled (`MechWarrior::init`'s inline set-up, 0x10 bytes).
- **Video window (`RadioGame`):** the tactical map shows its video window when `terrainTacticalMap`'s vtable `+0x104`
  is true, `+0x10c` is false, and `+0x7c4` and `+0x744` are set. The pilot's face is an `aSmackerWindow` (0x4c0
  bytes), made over `TacticalMap::GetVideoRect` and the movie (`moviePath` + name + `.smk`) opened with
  `SmackOpen(name, 0xfe000, -1)`; the window is returned, or nullptr when it can't be made, and `*smack` is the movie.
  The face starts with `startSmackerMovie(window, smack, 0)` (true when it starts), then the window goes in at depth
  `0x5a` (vtable `+0x78`), is added to `screenWindow` (`+0x28`) and shown (`+0x40`).
- **`lastMessage`** is the MechWarrior's last message (`+0x54`). **`playersPilot`**: its vehicle's (`+0x64`) `+4` is 2.

## What is still a hook

The game pieces the sound reaches that aren't ported yet are hooks (`SoundGame`, `RadioGame`), each nullptr until
its story: `Scenario::checkAnyoneInCombat`, the eye's and objects' positions, the logistics heap, the tactical map
and its video window (`TacticalMap::GetVideoRect`, `VideoWindow::SetStar`), the face movies (MC1-42's
`aSmackerWindow`), a pilot's last message.

## Layouts

The original's structs and globals, with the offsets the port keeps in its comments. Each note is the one the
source comment gave.

### RadioData (`radio.h`, 0xac bytes in the original)

| Offset | Field | Note |
|---|---|---|
| `+0x00` | `msgId` | the packet in the pilot's .PAK |
| `+0x04` | `msgType` | the RadioMessageType |
| `+0x08` | `noiseId` | the static's packet in NOISE.PAK (always 0) |
| `+0x0c` | `unknown0c` |  |
| `+0x10` | `data` | each fragment's words (a WAV), nullptr after the last |
| `+0x50` | `noise` | each fragment's static after it |
| `+0x90` | `heap` | radioHeap |
| `+0x94` | `turn` | the frame it was made |
| `+0x98` | `movie` | the pilot's face (an aSmackerWindow), on the tactical map |
| `+0x9c` | `smack` | its Smacker movie (SmackOpen) |
| `+0xa0` | `priority` | 1 cuts in; lower plays first |
| `+0xa4` | `expirationDate` | scenarioTime + the message's shelf life (nothing reads it) |
| `+0xa8` | `pilot` | the MechWarrior speaking |

### RadioMessageInfo (`radio.h`, 0x1c bytes, one RADIO.CSV row)

| Offset | Field | Note |
|---|---|---|
| `+0x00` | `priority` | (default 4) |
| `+0x04` | `shelfLife` | seconds |
| `+0x08` | `movieCode` | the face movie's letter; 'x' none |
| `+0x09` | `styles` | how many ways the pilot says it (default 1) |
| `+0x0a` | `styleChance` | each way's percent |
| `+0x10` | `messageMapping` | the first way's packet in the pilot's .PAK |
| `+0x14` | `pilotIdentifiesSelf` | 'y': the pilot's call sign first (packet 9 or 10), sometimes |
| `+0x18` | `kludgeStyle` | the twelfth column's 'x' (the file has ten: always 0) |

### Radio (`radio.h`, the instance fields)

| Offset | Field | Note |
|---|---|---|
| `+0x00` | `radioMessages` | the pilot's .PAK |
| `+0x04` | `owner` | the MechWarrior (it sets this) |
| `+0x08` | `movieName` | its face movies' name, in radioHeap |
| `+0x0c` | `enabled` |  |

### SoundBite (`soundsys.h`, 0x18 bytes)

| Offset | Field | Note |
|---|---|---|
| `+0x00` | `priority` |  |
| `+0x04` | `cache` |  |
| `+0x08` | `soundId` |  |
| `+0x0c` | `biteSize` |  |
| `+0x10` | `biteData` | the WAV, from SOUND.PAK's packet of the bite's number |
| `+0x14` | `volume` |  |

### SoundSystem (`soundsys.h`, the fields)

| Offset | Field | Note |
|---|---|---|
| `+0x000` | `unknown00` | never touched |
| `+0x010` | `ready` | init(name) done |
| `+0x014` | `sampleRate` |  |
| `+0x018` | `bitDepth` |  |
| `+0x01c` | `numChannels` |  |
| `+0x020` | `soundHeap` |  |
| `+0x024` | `handle` | each channel's sound resource (16, 17: the two music streams) |
| `+0x06c` | `channelSampleId` | the bite playing (-1 none) |
| `+0x0ac` | `channelInUse` | taken this frame |
| `+0x0ec` | `channelPosition` | where the sound is |
| `+0x1ac` | `fadeDown` | fading out (update) |
| `+0x1ec` | `numSoundBites` |  |
| `+0x1f0` | `sounds` |  |
| `+0x1f4` | `bettySoundBite` |  |
| `+0x1f8` | `maxSoundDistance` |  |
| `+0x1fc` | `soundDataFile` | SOUND.PAK |
| `+0x200` | `bettyDataFile` | BETTY.PAK |
| `+0x204` | `cdDevice` | MCI's |
| `+0x208` | `unknown208` |  |
| `+0x20c` | `unknown20c` |  |
| `+0x210` | `stream1Active` |  |
| `+0x214` | `stream2Active` |  |
| `+0x218` | `unknown218` |  |
| `+0x220` | `stream1File` | never opened; closed when there |
| `+0x224` | `stream2File` |  |
| `+0x228` | `digitalMusicIds` | [DigitalMusic] DMSn: each tune's file name |
| `+0x22c` | `digitalMusicLoopFlags` | DMSLoopn, read, never used |
| `+0x230` | `numDMS` |  |
| `+0x234` | `digitalStreamBufferSize` |  |
| `+0x238` | `unknown238` |  |
| `+0x248` | `digitalStreamBitDepth` |  |
| `+0x24c` | `digitalStreamChannels` |  |
| `+0x250` | `streamSampleRate` |  |
| `+0x254` | `streamFadeDownTime` | seconds |
| `+0x258` | `stream1Time` | its fade: > 0 in, < 0 out (seconds left) |
| `+0x25c` | `stream2Time` |  |
| `+0x260` | `currentMusicId` |  |
| `+0x264` | `currentMessage` |  |
| `+0x268` | `messagesInQueue` |  |
| `+0x26c` | `queue` | in order of priority |
| `+0x28c` | `currentFragment` |  |
| `+0x290` | `playingNoise` | the fragment's static, not its words |
| `+0x294` | `messageDone` | the radio channel is free for the next message |
| `+0x298` | `sfxVolume` | (of 128) |
| `+0x299` | `radioVolume` |  |
| `+0x29a` | `musicVolume` |  |
| `+0x29c` | `contactTune` | a contact tune (5-7) started |
| `+0x2a0` | `combatTune` | a combat tune (14-19) |
| `+0x2a4` | `unknown2a4` |  |
| `+0x2a8` | `missionTune` | one of 0-4 |
| `+0x2ac` | `enemyDoneTune` | 12 |
| `+0x2b0` | `friendlyDoneTune` | 13 |
| `+0x2b4` | `ablTune` | a mission script's |
| `+0x2b8` | `ambientTune` | 21 |

### Hooks (`soundsys.h`, `RadioGame`)

- `checkAnyoneInCombat`: `Scenario::checkAnyoneInCombat` (`0x00738150`), which sets `inCombat` and `inContact`.
- `eyePosition`: the eye (`0x007f0918`) is there; its position is `+0xbc`, `+0xc0`.
- `objectPosition`: a GameObject's position, vtable `+0x6c`.
- `logisticsHeap`: `globalLogPtr` (`0x00808634`)'s heap (`+0x23c`), nullptr without it.
- `tacticalMap`, `tacticalMapShowing`: `Terrain::terrainTacticalMap` is there, and is neither hidden (vtable `+0x10c`)
  nor minimized (`+0x7c4`).
- `setStar`: `VideoWindow::SetStar` on the map's video window (`+0x744`) and the pilot.
- `stopMessageMovie`: the face movie's end (vtable `+0x134`). `deleteMessageMovie`: its deleting destructor.

### Globals

- `useSound` (`0x007a5460`): 1; `system.cfg`'s `[UseSound]`. `useMusic` (`0x007a2f10`): 1; `[UseMusic]`.
- `SFXVolume` (`0x007a5494`), `RadioVolume` (`0x007a5490`), `MusicVolume` (`0x007a548c`): 64 each. `SFXVolume` is
  the options screen's.
- `CDsoundPath` (`0x007a9e80`): `systemInit`'s, from `system.cfg`'s `CDsoundPath` (80 bytes).
- `noiseData` (`0x00809480`): the radio's static.
- `startMusic` (`0x00809410`): the mission's opening tune still to come (the game's).
- `InDemo` (`0x00808798`): the demo's; a contact tune never follows combat in it.
- The game's others it reads: `events.scenario` (`0x00809404`), `events.CurPlanet` (`0x00807fe8`: 1 is Desperate
  Measures's campaign, its own tunes 25 on), `events.turn`, `events.scenarioTime`, and `shell.frameLength`
  (`0x00794730`, a frame's seconds).

## The debug start

`mcg --sound` makes `SoundSystem` from sound.snd as the game's `userInit` does (with system.cfg's `[UseSound]` and
`[UseMusic]`); `--play-sample N` plays bite N and `--play-music N` tune N (looped) at the first frame, and
`SoundSystem::update` runs each frame.

## The source comments (`src/GameOS`)

### `soundrenderer.cpp`

- SoundTimer: never made. FIX (A): timeSetEvent and timeKillEvent are a thread of our own, ticking every period.
- The sound renderer's install and the timer (the original's L:\mcx\Game OS\Sound Renderer\Sound Renderer.cpp and Sound Timer.cpp): docs/sound.md.
- namespace
- DirectSound made (a Fatal when it can't be), the primary buffer at 22050 Hz, 16-bit stereo, played; then the channels made.
- the application's window, DSSCL_EXCLUSIVE
- Once: the channels and every sound deleted, DirectSound let go.
- MouseTimer's every 11th tick: each channel with a stream playing has its ring refilled.
- namespace

### `soundresource.cpp`

- FIX (A): CreateFileA and its kin are win32file's. Quirk (kept): a missing file is INVALID_HANDLE_VALUE in the original, which isn't the 0 it checks; the stand-in's is nullptr, so here it is the Fatal (nothing reaches this).
- The sound renderer's sounds (the original's L:\mcx\Game OS\Sound Renderer\Sound Resource.cpp): docs/sound.md.
- ~File, then File's operator delete, as the original.
- namespace
- the original reads the empty list's head (none is ever destroyed with the list empty)
- gos_CreateSoundResource: a new sound (nullptr when there's no memory).
- Every channel playing it stopped and let go of it, then the sound deleted if it is in the list.
- A file read whole, a WAV image (the caller's memory, kept) or a file opened to stream; then listed.
- The name freed, a stream's format and file let go, the sound out of the list. Quirk (kept): a file read whole keeps its image (LoadFile's, never freed), and a stream's file is closed only here.
- The fmt and data chunks of a RIFF WAVE image, walking its chunks (to the RIFF's own length).
- `bytes` of the stream: what the file has, then (looping) again from the data's start, or silence after its end. Always `bytes`. Quirk (kept): the stream reads on past its data chunk to the file's end, any chunk after it played as sound (the disc's music has none: docs/sound.md).
- The stream's file opened and its RIFF header read: the fmt chunk (PCM only) into a format of its own, the data chunk's size cut to whole frames, its length in milliseconds. Any fault is a Fatal naming the file.

### `soundrenderer.h`

- MCX.EXE 2.99.7.2601 @ 0x00758ce0 ?Create@SoundTimer@@QAEXIIKP6AHK@Z@Z (SoundTimer::Create). Never called; preserved. FIX (A): timeSetEvent is a thread of our own.
- The sound renderer (the original's L:\mcx\Game OS\Sound Renderer\): numbered channels, each a DirectSound buffer playing one sound resource, a WAV in memory or one streamed from its file in a ring the timer thread refills. DirectSound is the stand-in in dsound.h. docs/sound.md.
- gosEnum_SoundResourceType: a file read whole (LoadFile, which nothing uses), a WAV already in memory, a file streamed.
- gosEnum_ChannelStatus.
- A channel's properties (gos_SetChannelProperties): the buffer's controls.
- One sound (0x40 bytes).
- A file resource's (type 0), which nothing makes. Never called; preserved.
- a copy (file and stream)
- the RIFF image (memory: the caller's)
- its data chunk
- the data chunk's size (0 for a stream)
- into the image, or 0x12 bytes of its own (a stream)
- where the stream's data starts in its file
- the stream's length
- its data chunk's size, whole blocks
- Cue clears it; nothing reads it
- One channel (0x4c bytes).
- SoundTimer's callback; no SoundTimer is ever made. Never called; preserved.
- WriteSilence's only. Never called; preserved.
- gos_PauseChannel's only. Never called; preserved.
- gos_PauseChannel's only. Never called; preserved.
- a multiple of the sound's own
- never made
- the stream's ring filled from its start
- ServiceBuffer's guard (InterlockedExchange)
- where the ring is filled up to
- SoundTimer's, never used
- the stream's length
- timeGetTime when it started
- SoundTimer (0x14 bytes): a multimedia timer calling a channel's callback. Nothing makes one.
- preserved.
- the timer (timeSetEvent's id)
- SRLink (0x10 bytes, with a vtable) and SRLinkedList: the list of every sound resource.
- link let go, the resources left.
- inline in SoundResource's constructor
- inline in its destructor
- (0x0080a6a8)
- _srdata g_SRData (0x0080a6b0, 0x90 bytes).
- timeGetTime (the streams' clock, milliseconds); a test may set its own.
- preserved.
- MouseTimer's refill (updisp.cpp, 0x0061ef6f..): each channel streaming a file, its ring topped up.

- SoundResource::Read's depth (`readEntries`, 0x0080a74c).

### `dsound.h`

- FIX (A): DirectSound, which the sound renderer (src/GameOS/) plays through, as a stand-in of our own: the device, its primary buffer and the secondary buffers with the methods the original calls, each as DirectSound answers it, and a mixer of our own in place of DirectSound's. The front end pulls the mix (src/frontend/sdl/audio_sdl.cpp); a test can pull it itself. docs/sound.md, "DirectSound".
- The results the original checks (DS_OK, and DirectSound's errors as the stand-in gives them).
- DSBUFFERDESC flags and the status and play flags.
- WAVEFORMATEX (0x12 bytes in the original; packed so).
- 1: PCM
- DSBUFFERDESC (0x14 bytes).
- IDirectSoundBuffer: a block of sound in its own format, played from its play cursor, at its volume, pan and frequency. The primary buffer only takes its format (the mix's) and Play.
- The test's view (not DirectSound's).
- in frames, the mixer's
- hundredths of a decibel, 0 full
- hundredths of a decibel off the other side
- 0: the format's
- IDirectSound.
- DirectSoundCreate: the one device (DSERR_NODRIVER when the front end has no sound to give: audioOut.open).
- The mix of every playing buffer, `frames` frames in the primary buffer's format (16-bit stereo), into `out`; each buffer's play cursor moved on. The front end's audio thread calls it (and a test may).
- What the front end gives (src/frontend/sdl/audio_sdl.cpp): open starts pulling mix at the primary format's rate (false: no sound device), close stops. Without a front end, nothing pulls the mix: buffers then stand still.
- Each call the original makes on a buffer, for the differential tests: the method's vtable offset, the buffer's id and its arguments. nullptr: none.
- Taken around the mix and every buffer change (the audio thread's and the game's).
- namespace dsound

### `soundchannel.cpp`

- FIX (A): the game's thread changes a channel's buffer while the timer thread may be refilling it (the original takes SoundCritSec only around the refills): each call that changes a channel takes it too.
- DirectSound's pan for the channel's -1..1. FIX (bug): the original cuts the pan to a whole number before scaling it, so only -1, 0 and 1 move a sound, and the game's own pans (never past a half) all play in the middle; with the fix, scaled first (docs/sound.md, "Volume and pan").
- FIX (A): when Lock refuses (a sound with no data), the original copies through the pointers it never got.
- The sound renderer's channels (the original's L:\mcx\Game OS\Sound Renderer\Sound Channel.cpp): docs/sound.md.
- DirectSound's buffer flags for a channel's properties.
- The channel's volume, frequency and pan on its new buffer, those its properties allow. Quirk (kept): the volume runs from -20 dB (0) to full (1), never silent.
- namespace
- The buffer's frequency times this, no more than 100 kHz.
- A sound in memory: a new buffer, then played from the start (or on, when paused). A stream: the one playing stopped, a ring for the new one, then played.
- Stopped with no sound; paused; playing while its buffer plays or it streams; else stopped.
- A buffer the sound's size, the sound copied in, then the channel's controls.
- From the start unless paused; looping as the channel says.
- The ring filled first (unless paused or already), then played round and round; the clock started.
- A ring of ringMilliseconds of the stream (4 seconds), or the sound's size if more (a stream's is 0).
- The next `bytes` of the stream into the ring from writePosition (looping back to the stream's start if the channel loops; else silence after its end).
- The ring topped up to the play cursor; a stream that doesn't loop stops once its length has played (by the clock). 0 when a refill is already under way.
- Quirk (kept): past the ring's end, the silence goes over the first part again, not the second (both in the ring).
- From writePosition up to the play cursor, round the ring.

### `dsound.cpp`

- FIX (A): DirectSound's device, buffers and mixer, a stand-in of our own (docs/sound.md, "DirectSound").
- every secondary buffer, newest first
- the primary's (SetFormat), 22050 Hz 16-bit stereo when the renderer installs
- The vtable offsets, for the trace.
- A decibel level (hundredths) as a gain.
- namespace
- Up to `bytes` from `offset`, in two parts when it runs past the end (the second from the start).
- A level out of DirectSound's range is refused, the old one kept.
- Each playing buffer's frames, at its frequency over the mix's rate (the nearest frame), mono to both sides, scaled by its volume and pan as DirectSound's levels (hundredths of a decibel; the pan lowers the other side), added and clipped. A buffer played once stops at its end, its cursor back at the start; one looping wraps.
- namespace dsound

## Tests

- Differential (`tests/differential`, the original x86 in Unicorn over a fake DirectSound that answers as the
  stand-in, `sound.py`): `test_sound_channels.py` (the channel calls, sounds from memory, streams refilled step by
  step, rings compared byte for byte), `test_sound_music.py` (frames of `update` with the game's state changing: the
  tune chosen, the fades, the ends), `test_sound_samples.py` (`playDigitalSample`: distance, channel, volume, pan),
  `test_sound_radio.py` (the queue and the radio's playback), `test_crt_acos.py`.
- Behavior (`tests/test_sound.cpp`, on the game's files, the mixer called directly): sound.snd read, an effect and a
  tune as mixed compared with their WAVs, the tune choice, the radio's miscount and its guard, all with the bug-fix
  switch off. With it on (MC1-45): `sound_effect_pans_by_its_side` (an effect 30 degrees to the left: the right side
  16.4 dB down, sample by sample; `sound_effect_pans_off_plays_in_the_middle` the same with the switch off, both
  sides alike), `sound_expansion_tune_not_restarted`, and `fixes_settings_file` (`mcg.cfg` read).
  `tests/test_window.cpp` `mcg_sound_reaches_sdl`: the program with sound on SDL's dummy driver.

Not compared with the original: the cases its FIX (A) guards change, and a bite that isn't a WAV followed by more
sounds (it turns on heap addresses).
