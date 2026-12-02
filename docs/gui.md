# The interface's base: fonts, objects, ports, animations, timers

Every screen, button and label of the game's interface is built from a few classes in the original's `gui/` folder
(`Afont.cpp`, `Aport.cpp`, `Aanim.cpp`, and `aObject` and the timers in `Asystem.cpp`). The application (`aSystem`,
`shell.md`) is itself an `aObject`. This is how they work, what the port keeps, and what it guards.

## Fonts (`aFont`, `src/gui/afont.*`)

An `aFont` (0x104 bytes) is a VFX bitmap font (`fonts.md`) read whole from `data\fonts\<name>.fnt` into `guiHeap`, and
a 256-byte translation table that maps each color to itself (VFX draws through it).

- **`init`/`load`** (`0x0060a990`, `0x0060aac0`): a missing file is a message box and -1; an empty one -2; no memory 3.
  The font stays empty (no data), and every call on it then measures 0 and draws nothing.
- **`height`**: the font's row count. **`width(text)`**: the sum of the characters' widths. **`width(c)`**: one.
- **`writeChar`, `writeString`, `writeStringToNewline`** (`0x0060aba0`, `0x0060abf0`, `0x0060aca0`): through
  `VFX_character_draw`/`VFX_string_draw`. They test for no font at all (-3), so the port makes them take the font as
  their first argument (a C++ member function can't be called on null). With a width limit, `writeString` cuts the
  text from its end a character at a time until it fits, draws it, then puts the text back. Cut to nothing, the
  string is empty, and the original's `VFX_string_draw` then reads past its end (the port stops: FIX (bug), MC1-31,
  `fonts.md`).
- **`charactersToWidth`** (`0x0060ad20`): how many characters fit in a width. With word wrap, whole words only: the
  length up to the last space that leaves the rest fitting, all of it when it fits, -1 when even the first word
  doesn't. The text is put back as it was.

**The 26 fonts** (`loadGuiFonts`, `aSystem::start` `0x006130c9`..`0x006136a8`) are each a global (`0x007ab16c`..
`0x007ab1d4`) and a place in `fonts[color][size]` (`0x007aadf8`):

| Color | Small | Medium (`10`) | Large (`12`) |
|---|---|---|---|
| black | `blkfnt` | `blkfnt10` | `blkfnt12` |
| red, yellow, green, blue, white, dim | `red` ... | `red10` ... | `red12` ... |
| grey | `gryfnt` | `gryfnt10` | `gryfnt12` |
| yellow drop, blue drop | `yelldrp`, `bluedrp` | the same two | none |

They are loaded by size, then black, red, yellow, green, blue, grey, white, dim (the drops after the small dim). The
drops' medium places are filled after the medium dim. `systemFont` is the small grey.

`aSystem::stop` frees them (`freeGuiFonts`, `0x00613daa`..`0x0061426d`) in another order: black, grey, white, red,
green, blue, yellow, dim, the drops, each size in turn. Each global is cleared (`systemFont` with grey), but **the
table keeps the freed pointers** (kept: the next start fills it again).

## Ports (`aPort`, `src/gui/aport.*`)

An `aPort` (0x14 bytes, from `guiHeap`) is a drawing surface: a VFX window (its pixels, also from `guiHeap`) and a
pane on all of it.

- **`init(w, h)`** (`0x0060c470`): nothing when the size is already that. The screen's port (`screenPort`) gets no
  pixels of its own: `aLockScreen` points it at the screen buffer each frame.
- **`init(artPacket)`, `init(fileName)`**: a GIF picture, from `art.pak` or a file (`<artPath>x_<name>` first when
  `CurPlanet` is 1, then `<artPath><name>`, then the name as given), at its size.
- **`resize`**: new pixels (the old freed), the window and pane that size.
- **`copyTo(pane, x, y, transparent)`**: all its pixels onto the pane, or with color 0 left out.

The original's destructor isn't virtual (nothing derives from `aPort`); the port's is, only so `delete` is clean C++.

## Animations (`aAnimation`, `src/gui/aanim.*`)

An object's animation or icon: a VFX shape table read whole from `<artPath><name>`, its shapes shown one after
another at a frame rate. `draw` shows the current shape and moves on to the next once a frame's time (1 / the rate,
by `clock()`) has gone since the last change; the last shape is followed by the first. `clock()` is `crt_clock`
(`src/crt/clock.h`), from the display layer's tick count, so a test's clock moves it (FIX (A): the original's came
from `GetSystemTimeAsFileTime`).

## Objects (`aObject`, `src/gui/aobject.*`)

An `aObject` (0x4ac bytes, from `guiHeap`; vtable `0x0077add4`, 77 slots, all in the port in their order) is a
rectangle on the screen:

- **Its place:** x, y in its parent, a width and height, and its **frame**, a pane on the screen's window where it
  is. `init` makes the frame one pixel past the object on the right and bottom (kept).
- **Its port:** its own pixels, the size of the object. What it shows is drawn there, then copied to the screen.
- **Its children:** up to 255, in drawing order (the last on top), each with a **depth**: a child is put after the
  others of lesser depth and those of its own (`bringToFront`), so the deepest come last.
- **A state:** 0 normal, 1 maximized, 2 iconized, each with its own saved place and size.
- **A slide:** hidden objects slide off the screen in their hide direction, a step each frame, and back.

**Drawing is two steps:**

1. **`draw`** (`0x0060f6f0`, vtable +0x40) draws into its own port. Iconized: the icon. Otherwise: its background
   port (color 0 left out), its animation when started, then its paint routine, then each child's `draw`.
2. **`display`** (`0x0060f790`, +0xc8) shows it on the screen. When shown (and not slid all the way off): the icon
   or animation first; a slide moved on a step (slid off: stopped once off the screen; coming back: stopped in its
   place); then its port copied onto its frame (with color 0 left out when transparent) and, unless iconized, each
   child's `display`.

`UpdateDisplay` calls `display` on each of `screenWindow`'s children every frame. `aRedrawScreen` (`0x00610410`) calls
`draw` on them, which the game does after a change (a state change, a click that brings something forward).

**Finding the object under a point** (`findObject`, `0x0060e9c0`): the foremost shown object there, a child's (the
last first) or this one. An iconized object's children aren't looked in; an object not shown has nothing.
`pointInside` and the two `rectIntersect`s test against the object's frame.

**`bringToFront`** (`0x0060ef20`, +0x80): its parent brought to the front of its own first, then this one put in
front of its depth. Unless told not to, any shown **grid object** (`gridSnap`) on the same 40-pixel square of the
parent is moved 5 pixels into its square, off this one. `setModalObject` brings the modal object to the front this
way.

**Grid objects** also keep their size to the grid: `resize` rounds a grid object's width and height to the nearest
40 (the width at least 40).

**`setState`** (`0x0060fc60`) saves the place and size of the state it leaves, takes those of the new one, then
moves the object and redraws the screen. Two quirks kept:

- From state 2, any number is taken as the new state.
- It doesn't resize the port. An object whose maximized size is larger than its port is drawn into the smaller port.

**Hiding** (`HideMe`, `0x0060ff30`): with a direction (0 left, 1 up, 2 right, 3 down), the object slides off the
screen from where it is, or back to where it was, a step each `display`. Only when it isn't already so and isn't
sliding.

**Events** (`handleEvent`, `0x0060f950`): an iconized object is dragged with the left button (not onto a depth-100
object) and opened with a double click. A left button down on any child brings it to the front and redraws the
screen. Event 0x12 goes to every child; 0xd destroys the object. Then its event routine, if any.

**`destroy`** (`0x0060e6b0`) frees its timers, port, frame, background, icon, animation and drop targets, takes it
out of its parent, and has the application let go of it (grabbed, text, modal, under the cursor; the object under the
cursor is looked up again).

**The children's list** keeps two quirks that stay inside the object:

- `removeChild` clears the slot after the old last. With 255 children that slot is the count itself, which becomes
  0, then -1.
- `bringToFront`, with children out of depth order, copies the rest from where it stopped until the list is full:
  a child can be listed twice and another lost.

**What the port guards** (each in `fixes.md`; the original runs off its own memory, which differs here):

- `addChild(null)`: the original reads the child's parent before testing for none.
- A 256th child (past the "Too many children!" assert, when the player ignores it): the original writes it over the
  count, which then goes up by one from the pointer. The port doesn't add it (its parent is still set).
- `child(-1)`: the original reads the fields before the list.
- An iconized object with no icon: the original draws through a null animation.
- `SetBit` (`0x0060fed0`, one pixel) takes the row from the object's width, not the port's (kept). On an object
  grown past its port by `setState`, the pixel lands past the port's pixels, in the original in the next block of
  `guiHeap`. The port puts it nowhere.
- `IsBadReadPtr(object, 4)` (`aPostMessage`, `removeChild`): no such test here; only no object fails it.

## The screen's objects

`aSystem::start` makes `screenPort` (an `aPort` the size of the screen) and `screenWindow` (an `aObject` the size of
the screen at depth -100), after the cursors. The game's screens are `screenWindow`'s children. `stop` destroys and
deletes `screenWindow` (`shell.md`).

## Timers (`aTimerManager`, `TimerCallback`, `src/gui/atimer.*`)

The application's timer manager (0x4b8 bytes, at `aSystem` +0xae4) holds up to 99 timers, each 0x1c bytes from
`guiHeap`: an object, an id, an interval in milliseconds, when it last fired, an event type, a parameter, and whether
it runs by the mission's clock.

- **`AddTimer`** (`0x00615cb0`): a timer from now. The first one puts `TimerCallback`'s callback into the
  application's callbacks; when none are left it is taken out. `AddUniqueTimer` refuses a timer the same in every
  field as one already there.
- **A scenario-timed timer** starts from the mission's clock in seconds, but comes due by it in milliseconds, so it
  fires at once (kept).
- **`TimerCallback`** (`0x006158f0`), each frame while there are timers: each due timer (the tick count past its last
  plus its interval) sends its object an event, with the cursor's place:
  - **Event type 0:** a timer event (0x13, wParam the id), each interval.
  - **Any other type:** that event once (wParam the parameter), then the timer is removed.
  - The other timers are **locked** while the event is out: a removal of any timer but the one firing waits for
    the unlock (one entry each, up to 99).
  - A repeating timer's time is moved on to now, **unless its event removed exactly one timer** (another, or
    itself): then it isn't, and fires again next frame (kept).
- **`RemoveTimers(object)`**, **`RemoveTimer(object, id)`**, **`RemoveTimer(index)`**, **`GetTimer`**: the list closes
  up behind a removal.

**The 100th timer and the 100th waiting removal** (kept, inside the manager): `AddTimer` lets the count reach 100, one
more than the list holds. The 100th timer is the first waiting removal's object. Likewise the 100th waiting removal is
the callback and the lock.

**What the port guards:**

- Past those, the original runs off the manager's block: the port's slots there are spares.
- **A removal left waiting while 100 timers are listed** writes its object over the 100th timer, and from then the
  original reads that object as a timer. The port lets the 100th timer go first (freed, the count 99).
- **A negative index** reads the counts before the list.
- **An event that removes two timers or more, its own among them:** the original writes the time into its freed
  block, which is `guiHeap`'s free-list link, and a later `malloc` or `free` then runs off it. The port moves only a
  timer still listed on. Of the timer guards, this is the likeliest for a real screen to reach: an object whose
  timer event removes all its timers while it has two.

## Text in the draw list (`FontElement`, `src/Engine/cfont.*`)

A line of text drawn in its depth's turn in each frame's draw list: `drawlist.md`.

## Tests

- **`diff_gui`** (`tests/differential/test_gui.py`, about 15 seconds), against the original in the emulator:
  - **The fonts:** every one of the 26 and none at all. The height; 300 measures (`width` both ways,
    `charactersToWidth` with and without word wrap); 200 writes (`writeChar`, `writeString` with and without a limit,
    `writeStringToNewline`, a `FontElement` made and drawn), each onto a random pane over random pixels, at random
    places. The result, the pixels and the text after are compared.
  - **The objects:** 40 random trees of up to 8 objects. Each gets 140 random calls among every one the game makes
    (adding and removing children, depths, `bringToFront` with grid objects on shared squares, moves, sizes,
    `findObject` at points in and near the objects, states, slides frame by frame, drawing). Every object's fields,
    the tree, and each port's and the screen's pixels are compared after each.
  - **The timers:** 40 runs with five objects, whose events do nothing, remove their timer, remove all their
    timers, or add one. 120 random calls each: adding (filling up to the 100th), removing by every way, finding, and
    the callback on a clock both sides read alike (the tick count and the mission's clock). After each, the list, the
    waiting removals, the callback's place among the application's, and every event sent are compared.
  - Run by hand on seeds 1 to 9 too (`test_gui.py 40 <seed>`), all passing.
  - **Left out:** the asserts and what the port guards (above).
- **`gui_object_guards`, `gui_timer_guards`** (`tests/test_gui.cpp`, in `mcgtests`, run under the address sanitizer
  too): each guard's case made to happen. The writes the original made inside `guiHeap`'s arena (which the sanitizer
  doesn't see into) are checked byte by byte.
- **`mcg_loads_the_interface_fonts_and_shows_a_window`** (`tests/test_window.cpp`): the 26 fonts in their places
  and freed, and the debug start's window with text in each font (`shell.md`).
- `diff_input` (`input.md`) sends its events to real `aObject`s.
