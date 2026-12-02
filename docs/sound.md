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

## What is still a hook

The game pieces the sound reaches that aren't ported yet are hooks (`SoundGame`, `RadioGame`), each nullptr until
its story: `Scenario::checkAnyoneInCombat`, the eye's and objects' positions, the logistics heap, the tactical map
and its video window (`TacticalMap::GetVideoRect`, `VideoWindow::SetStar`), the face movies (MC1-42's
`aSmackerWindow`), a pilot's last message.

## The debug start

`mcg --sound` makes `SoundSystem` from sound.snd as the game's `userInit` does (with system.cfg's `[UseSound]` and
`[UseMusic]`); `--play-sample N` plays bite N and `--play-music N` tune N (looped) at the first frame, and
`SoundSystem::update` runs each frame.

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
