# Movies

The game's movies (the opening, the closing, the logos, each operation's briefing video and the pilots' faces on
the radio) are Smacker files, played in the original through RAD Game Tools' `SMACKW32.DLL` (1997). The rebuild
has a Smacker decoder of its own, with the library's calls and answers, and the game's movie window ported as
written (MC1-42).

| Part | Original | Port |
|---|---|---|
| The library: a movie opened, each frame decoded, its colors, its sound, its timing | `SMACKW32.DLL` | `src/Smacker/smacker.h`, `smacker.cpp` (FIX (A)) |
| `aSmackerWindow`: a movie on the screen, a frame at a time | `gui\Awindow.cpp` (`0x0061b310`..`0x0061b910`) | `src/gui/awindow.h`, `awindow.cpp` |
| `aSystem::startSmackerMovie`: a movie opened and put on the screen | `gui\Asystem.cpp` (`0x00614390`) | `src/gui/asystem.cpp` |
| The shell's part: the movie the screen shows alone, its colors, its end, Escape | `UpdateDisplay`, `WndProc`, `aSystem::run` | `src/gui/updisp.cpp`, `src/gui/asystem.cpp` |
| `aOpeningSmackerWindow`: a movie window that slides off the screen | `mission\mission.cpp` (`0x0072c360`..`0x0072c460`) | `src/mission/mission.h`, `mission.cpp` (never called; preserved) |

The decoder was written from the format's public description, the MultimediaWiki's "Smacker" page
(https://wiki.multimedia.cx/index.php/Smacker), and checked against the disc's own library running in the emulator;
none of RAD's code and no GPL decoder was used.

## The movies on the disc

102 files in `DATA\MOVIES`, all Smacker 2 (`SMK2`), all at 15 frames a second (the header's rate -6666, in
hundredths of a millisecond), 16,455 frames in all. The install copies the operation videos and the pilots' faces;
`OPENING.SMK`, `CLOSING.SMK` and `LOGOS1.SMK` stay on the CD (`docs/game-files.md`).

| Movies | Size on screen | Kind | Sound | Played |
|---|---|---|---|---|
| `PILOT*.SMK` (90) | 48 by 36 | | none | the radio: the pilot's face over the tactical map, while the pilot talks |
| `OPVID1`..`OPVID5` | 176 by 128 | interlaced (64 rows stored) | 8-bit mono, 22,050 Hz | the briefing, in a window: the original campaign's operations |
| `MCXVID1`..`MCXVID3` | 176 by 128 | interlaced | 16-bit mono, 22,050 Hz | the briefing: Desperate Measures's operations |
| `MCXVID4` | 640 by 352 | interlaced | 16-bit mono | the briefing |
| `OPENING` | 640 by 348 | | 16-bit | the screen alone; 3,815 frames, 110 sets of colors |
| `CLOSING` | 640 by 344 | rows doubled (172 stored) | 16-bit | the screen alone; 906 frames, 17 sets of colors |
| `LOGOS1` | 640 by 480 | | none | the screen alone; 225 frames |

## Who plays them

- **`Mission::run`, step 10** (`0x0072af00`): the mission list's movie for this point of the campaign
  (`CDmoviePath` + its name + `.smk`; for the opening, when it isn't there, `\data\movies\opening.smk` on every CD
  drive in turn), through `aSystem::startSmackerMovie(name, 0xfe000, none, 1)`: the screen shows it alone. The music
  stops first. Escape ends it (`WndProc` sets `escapedSmackerMovie`).
- **`BriefingScreen::setUpOperation`** (`0x006dcf30`): the operation's video (`moviePath` + the logistics name),
  opened with `SmackOpen(name, 0xfe000, -1)` and started in the briefing's own `aSmackerWindow`
  (`startSmackerMovie(movie, 0)`): in a window, in the screen's colors.
- **`Radio::playMessage`** (`0x00692ee0`) and **`SoundSystem::update`** (`0x00739530`): a pilot's face, in an
  `aSmackerWindow` over the tactical map's video corner (`TacticalMap::GetVideoRect`), opened when the message is
  queued and started when it plays.

`SoundSystem::init` hands the library the game's DirectSound (`SmackSoundUseDirectSound`), so the movies' sound
plays alongside the game's.

## The library's calls, as the port answers them

Each one as `SMACKW32.DLL` answers it, found by running it (tests below):

- **`SmackOpen(name, flags, extra)`** reads the header, the frame sizes and types, the four Huffman trees, and frame
  0 (its colors in `Palette`, `NewPalette` 1). `flags` 0xfe000 asks for all seven sound tracks. The struct's public
  fields are at the library's offsets (`Width` +4, `Height` +8, doubled for an interlaced or doubled movie, `Frames`
  +0xc, `MSPerFrame` +0x10, `SmackerType` +0x14, `NewPalette` +0x68, `Palette` +0x6c, `FrameNum` +0x374).
- **`SmackToBuffer(s, left, top, pitch, height, buffer, flags)`** says where frames go. With flags 0 (the game's), the
  height isn't used: rows aren't cut.
- **`SmackDoFrame`** decodes the frame read last straight into that buffer: blocks the frame leaves alone ("void")
  keep what was there, and so do an interlaced movie's odd rows.
- **`SmackNextFrame`** reads the next frame (its colors, its sound) and lets `SmackWait` start counting again. After
  the last frame it reads frame 0. `NewPalette` is 1 only when the colors really changed.
- **The colors:** 6-bit values to 8 by `(v & 15) * 4 + (v >> 4) * 65`, the library's table.
- **`SmackWait`** in hundredths of a millisecond (the clock's milliseconds times 100): the first call starts the count and
  answers 1 (wait); then 1 until the frame is due, and at it 0, until `SmackNextFrame`. The next frame is due one
  frame later, or one frame from now when that is already past by more than a frame.
- **`SmackColorRemap(s, palette, count, type)`** maps the movie's colors onto a palette of the caller's: for each of
  the movie's 256 colors, the nearest by the sum of the squared differences, the search starting at the color's own
  number (wrapping round) and stopping at an exact match, a tie going to the first found. `type` 4: four bytes a
  color (with 8, the first skipped); 2: blue first; 1: two bytes a value. The movie's own colors are kept, so
  remapping again doesn't compound.
- **`SmackToBufferRect`** returns 0 (the game never reads its answer); **`SmackDDSurfaceType`** -1 (no DirectDraw).

## aSmackerWindow

An `aObject` (0x4c0 bytes) that draws a movie a frame at a time:

- **`startSmackerMovie(movie, fullScreen)`**: in a window, a pane like the window's frame over a buffer of its own,
  and the movie's colors remapped to the screen's. The movie the screen shows alone (`fullScreen` 1, full screen) was
  drawn straight onto a 16-bit DirectDraw screen instead.
- **`display`**: the movie drawn into its buffer (the first time over a wipe), the next frame decoded when
  `SmackWait` says it's time, and the buffer copied to the screen. After the last frame, `movieOver`.
- **`checkSmackerPalette`** (only `UpdateDisplay` calls it, for the movie the screen shows alone): at new colors, in a
  window the remap again; the screen's movie, when the game is in a window, puts its own colors on the screen.
- **`endSmackerMovie`**: closed, `movieOver` set, destroyed.

`aSystem::startSmackerMovie` makes a window the movie's size in the screen's middle ("Movie Time") when it isn't given
one, starts it, puts it on the screen at depth 100, and for `fullScreen` 1 holds it at +0xaec. While it is held,
`UpdateDisplay` draws only it, and `aSystem::run` doesn't call the game's callbacks: the screen shows the movie alone.
`+0xaf0` is a second such holder that nothing in this exe ever sets.

### Quirks (kept)

- **The last frame never shows.** `display` decodes the last frame and sets `movieOver`; `UpdateDisplay` then ends
  the movie instead of showing that frame.
- **Escape ends the movie twice.** `WndProc`'s Escape calls `endSmackerMovie` (which destroys the window); the next
  `UpdateDisplay` finds it over and ends, destroys and deletes it again. Everything let go the first time was
  cleared, so the second time does nothing more.
- **The colors a frame early.** `SmackNextFrame` reads the next frame's colors before the shell shows the frame just
  decoded, and `checkSmackerPalette` puts those up: in the original's window mode, each frame at a change of colors
  (the opening has 110) showed in the next frame's. Full screen, the library drew each frame in true colors and it
  didn't show.
- **The screen's movie in a window.** In the original's window mode the opening took the window's way: remapped to
  the screen's colors as it started, then shown under its own. When every color on the screen is the same (a screen
  faded to black), the remap leaves each color as it is (the search starts at the color's own number) and the picture
  comes out right; otherwise it shows in the wrong colors.
- **`UpdateDisplay` returns at once while `MouseTimer` holds the screen** (`InMouseCritSec`), before the movie or
  anything else is drawn.

### FIX (A)

`docs/fixes.md` lists them:

- The library is the port's own decoder; its sound goes into looping buffers of the port's DirectSound;
  `SmackWait` keeps time by the clock (with sound, the library watched the sound's play position).
- The screen's movie: the port has one 8-bit screen in a window and full screen, so it always takes the original's
  full-screen way (straight onto the screen, no remap), with its colors put up as each frame is decoded, as the
  library's 16-bit drawing had them. Its wipes of the screen at 2 bytes a pixel wipe 1.
- Full screen with back buffers, the original blitted the front surface to the back before the movie's frame: one
  buffer here.

## Trying it

The debug start plays a movie at its first frame (`docs/shell.md`, "The debug start"):

```
build/mcg --game game/install --play-movie 'data\movies\opvid1.smk' --sound
build/mcg --game game/install --show-gif 'data\palette\palettex.gif' --play-movie 'data\movies\opvid1.smk' --movie-in-window
```

The first plays it as the game plays its opening, the screen showing it alone (Escape ends it); the second in a
window over the picture, in the picture's colors, as the briefing does.

## The opening movie's window (`mission/mission.cpp`)

Source `mission\mission.cpp` (L:\mcx\mission\mission.cpp): so far its opening movie's window.

- The class (`mission/mission.h`): A movie window that slides down off the screen once over, 20 pixels a frame (0x4c4 bytes). Nothing in the exe makes one (no constructor, no caller): every function never called; preserved.
- `display`: Playing, the movie's frame; over, its last frame copied 20 pixels further down each time, and once below its window's bottom the window destroyed and deleted.
- `slid` (+0x4c0): 0 playing; then how far it has slid down (1 more when the movie ended).
- `escapeSmackerMovie`: Escape: slid off at once, ended, and the shell's movie (+0xaec) destroyed and deleted.

## The decoder's source comments (`src/Smacker`)

### `smacker.h`

- smackw32.dll, RAD Game Tools' Smacker library (1997), which the game played its movies through: a decoder of our own with the calls the game makes, each answering as the library does (docs/movies.md). Written from the format's public description (the MultimediaWiki's "Smacker" page) and checked frame by frame against the library itself running in the emulator (tests/differential/smackw32.py). Not RAD's code.
- The movie, as smack.h lays out its public part: the game reads Width, Height, Frames, NewPalette, Palette and FrameNum at these offsets (+0x04, +0x08, +0x0c, +0x68, +0x6c, +0x374).
- 'SMK2' or 'SMK4'
- twice the stored height when the movie is interlaced or doubled
- the header's rate: > 0 ms, < 0 hundredths of a ms, 0 ten a second
- the header's flags (1 ring frame, 2 Y interlaced, 4 Y doubled)
- the Huffman trees' bytes in the file
- the four trees' table sizes (MMAP, MCLR, FULL, TYPE)
- each sound track's rate and flags, as the header has them
- 1 when the frame read last brought colors
- 256 colors, 8 bits each (and 4 bytes spare)
- the frame read last (0 first)
- (not RAD's values: see SmackToBufferRect)
- the port's own (where the library kept its state)
- SmackOpen's flags (smack.h).
- The library's calls the game makes, as stand-ins (each named for its smackw32.dll export). _SmackOpen@12: the movie read from its file (any case, '\' or '/'), its first frame read (its colors in Palette, NewPalette 1); nullptr when it isn't there or isn't a Smacker movie. `flags`' track bits ask for those sound tracks.
- where SmackDoFrame draws: `buf` with rows `pitch` bytes apart, the movie at left, top. With flags 0 (the game's), `height` isn't used: the buffer must hold the movie there.
- the frame read last decoded into the buffer: unchanged blocks, and the odd rows of an interlaced movie, keep what the buffer holds. Its sound to the sound card.
- the next frame read (its colors, its sound); past the last, the first again
- 1 while a changed rectangle is left to copy. The game ignores it (docs/movies.md)
- 1 when it isn't yet time for the next frame
- every color the frames draw from now on is the nearest of `pal`'s first `count` colors (paltype 0: 3 bytes each, red, green, blue) to the movie's current colors, searched from the color's own number.
- what the library made of a DirectDraw surface. Here no surface is one it knows: -1
- the movies' sound through this device (nullptr: none)
- The decoder's clock (ms); a stand-in for the tests (nullptr: the steady clock).
- Each sound track's samples from the frame read last, as decoded (8 bits unsigned or 16 bits signed, interleaved when stereo): for the tests.
- namespace smk

### `smacker.cpp`

- the Smacker library's calls (smackw32.dll), a decoder of our own written from the format's public description; docs/movies.md has the format as read here and how each call answers.
- The first wait starts the clock (1). Then 1 until the frame is due; at it, 0 until SmackNextFrame, and the next due a frame on, or a frame from now when that is past or more than a frame ahead.
- Bits read from the lowest of each byte up; past the end, zeros.
- A Huffman tree of bytes: a 1 bit, then the tree (1: a node, its 0 side then its 1 side; 0: a leaf, 8 bits), then a 0 bit. A tree that isn't there (a 0 bit) decodes 0 from no bits.
- >= 0 a node, < 0 a leaf: -1 - value
- value 0
- One of the four big trees: 16-bit values from two byte trees, three escape values, then the tree. A leaf whose value is an escape gives one of the three values decoded last instead, and every value decoded unlike the last one is put first among them (all 0 at each frame's start).
- >= 0 a node, < 0 a leaf: -1 - its index in leaves
- 0..2, or -1
- The format's six-bit colors as eight (the library's table: each sixteen apart by 65).
- A run of blocks of one kind: the type value's bits 2..7.
- namespace
- frames in the file (one more with a ring frame)
- the frame read last
- where its video starts in it
- SmackToBuffer's.
- SmackWait's, in hundredths of a millisecond.
- the next frame's time; none before the first wait
- a frame is due: 0 until SmackNextFrame
- The sound: one looping buffer for each track played, two seconds long, written ahead of its play cursor.
- One frame's palette chunk over the colors before it: its length in fours first, then until 256 colors: 0x80 | n - 1, n kept; 0x40 | n - 1 and a color, n copied from there; else red, green, blue (six bits each).
- A sound chunk: compressed, the size it unpacks to, then a bit for data, one for stereo, one for 16 bits, one byte tree per channel (two with 16 bits), the first sample of each channel (right first; 16 bits high byte first), then each sample the difference from the one before. Uncompressed: the samples.
- Track k's samples from the frame read last into its buffer at its write position, then silence ahead of them (so a movie that stops being advanced goes quiet, not round its last two seconds); played from the first.
- The frame `n` read: its colors and its sound; its video kept for SmackDoFrame.
- Only colors that changed are new (the first frame again, after the last, brings none in a one-palette movie).
- two colors, a bit for each pixel
- every pixel: each row its right pair, then its left
- unchanged
- one color
- namespace
- namespace smk
- The library's frame time: the header's rate in ms (> 0) or hundredths of a ms (< 0); 0 none.
- the library's ignores it too (the caller's buffer must hold the movie at left, top)
- The offsets of red, green and blue in each color, and its size: paltype 4 four bytes (8 also skips the first), 2 blue first, 1 each value two bytes.
- the library's is whatever its stack held when count is 0

## Tests

- **`diff_smacker`** and **`diff_smacker_all`** (`tests/differential/test_smacker.py`, `test_smacker_all.py`, in
  `mcgdifftests`): the port's decoder against the disc's `SMACKW32.DLL` running in the emulator
  (`tests/differential/smackw32.py`: relocated, its heap and Windows calls stand-ins, a wave device that plays by
  the test's clock). Each movie twice. The pictures: into a buffer bigger than the movie, at an offset, filled with a
  pattern first; the header, then before each frame `NewPalette`, `Palette` and `FrameNum`, after it the whole
  buffer; some runs remap to palettes of the test's (count and layout varied) at the start and at each new palette;
  short movies run past the end; `SmackWait`'s answers as the clock moves in uneven steps. The sound: every track
  opened, a frame at each frame's time, and what the library sent its wave device compared byte for byte with what
  the port decoded. `diff_smacker` takes one movie of each kind (6 movies, 3,512 frames, about 100 seconds);
  `diff_smacker_all` all 102.
- **`mcg_plays_a_movie_on_the_whole_screen`**, **`mcg_movie_frames_in_their_own_colors`** and
  **`mcg_plays_a_movie_in_a_window`** (`tests/test_window.cpp`, in `mcgsdltests`): through the shell on SDL's dummy
  drivers. The opening's way (an operation video): black first, then every frame but the last in order, in the
  middle of a black screen, in the movie's colors, its sound out through SDL, then the game's frames again with the
  movie let go. The closing (17 sets of colors, on a clock that moves a frame at each look): each frame in its own
  colors. In a window over a picture: the frames in order, remapped to the picture's colors, which stay.
- **`mcg_escape_ends_a_movie`** (MC1-45): Escape pressed (an SDL key event) after the tenth frame of the screen's
  movie: `WndProc` ends it, the next `UpdateDisplay` lets it go, no frame of it after, and the game's frames go on
  with the debug screen alone.

Not checked: the briefing's and the radio's own windows (their screens aren't ported yet).
