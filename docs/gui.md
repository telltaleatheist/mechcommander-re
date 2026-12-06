# The interface's base: fonts, objects, ports, animations, timers, widgets, boxes

Every screen, button and label of the game's interface is built from a few classes in the original's `gui/` folder
(`Afont.cpp`, `Aport.cpp`, `Aanim.cpp`, and `aObject` and the timers in `Asystem.cpp`), and the widgets built on them
(`aButton.cpp`, `aScroll.cpp`, `Awindow.cpp`) and the boxes (`Atextbox.cpp`, `Alistbox.cpp`, `ahelp.cpp`). The
application (`aSystem`, `shell.md`) is itself an `aObject`. This is how they work, what the port keeps, and what it
guards.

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
- **`init(artPacket)`**: the GIF picture in `art.pak`'s packet, at its size.
- **`init(fileName)`**: an 8-bit TGA, not a GIF (18 bytes of header, the width and height at +0xc and +0xe, 768 of
  colors, then the pixels as they are), from `<artPath>x_<name>` first when `CurPlanet` is 1, then
  `<artPath><name>`, then the name as given, at its size.
- **`resize`**: new pixels (the old freed), the window and pane that size.
- **`copyTo(pane, x, y, transparent)`**: all its pixels onto the pane, or with color 0 left out.
- **`aScrollPort`** (MC1-65; vtable `0x0077b300`): a scroll text box's port, which grows taller than the box as lines
  come in. Its window and pane come from `guiHeap`, its pixels from the C library's `malloc` (freed with `free`), and
  `init` makes them again whatever the size. **FIX (A):** the pixels start zeroed; the original's held whatever
  `malloc`'s memory held until the box was drawn.

The original's destructor isn't virtual; the port's is, only so `delete` is clean C++ (and an `aScrollPort` deleted
without `destroy` gives its pixels back to the C library).

**In `guiHeap` (FIX (A), MC1-64):** the port, its VFX window and pane (0x14 bytes each in the original), every
`aObject` and widget, each `aCallback` (0x10), the timer manager (0x4b8) and each timer (0x1c) take a block of the
original's size there, with the port's bigger object beside it (`heapObjectNew`, `heaps.md`), so `guiHeap` fills
and runs out as the original's did. Each class's `operator new` names its size (`aObject::newBlock`).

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

## Buttons (`aButton.cpp`, `src/gui/abutton.*`)

- **`aButton`** (0x4c8 bytes; no constructor of its own): a picture for up, down (while it has the mouse) and gray
  (disabled), each an `aPort` from `art.pak` or a file. The up and gray pictures size the button to them and drop
  its back color; the down one doesn't. Left down: it takes the mouse and is drawn down; up over it, the left
  callback runs (right down and up: the right callback). Disabled, it takes no events at all. `framed` draws a
  raised box (sunken while down) around it.
- **`aCloseButton`**: a title bar's close; the left button's up is handled first, the callback with nothing after.
  It tests the cursor with `PtInRect`: the right and bottom edges are out.
- **`aToolButton`** (0x4d8 made): stays pushed or not, a click each; drawn with color 0 see-through and its frame
  over the picture.
- **`aSpinnerButton`, `aSpinner`** (never made by the game, preserved): an up and a down arrow posting 0x15 and 0x16
  to the spinner's parent; held, the callback runs at once, after a second, then four times a second (timers 1 and
  2). The spinner must have its parent before `init` (aObject's init clears it, the spinner puts it back), and
  returns -1 when made (its init's error otherwise). The exe holds no vtable for `aSpinner`; the port's is C++'s.
- A button's release reads its parent's place: one with no parent crashes in the original (no screen makes one).
  **FIX (A):** here the release isn't over it: the mouse let go, the button drawn, no callback.

## The scroll bar (`aScroll.cpp`, `src/gui/ascroll.*`)

An `aScrollBar` (0x4c4 bytes) is always 18 wide: an arrow at each end (art 0x27, 0x28; 16 by 8), the areas above and
below the tab, and the tab (16 by 16, a raised box over color 0x39). Its events: 0x65/0x66 a line, 0x67/0x68 ten,
0x6a to the place in `lParam`, each telling the parent (0x6c); 0x6b moves it without telling.

- **The arrows and areas** (`ScrollEventHandler`): held, their message is posted at once, after a second, then five
  times a second (timers 4 and 5). An area (`aScrollArea`) is set up without aObject's init: no port, its frame a
  pane on the screen, which runs to x + w after `init` and to x + w - 1 after `resize` (kept).
- **The tab** (`ScrollTabHandler`): pressed, the cursor is put on its middle (`SetCursorPos`) and it takes the mouse;
  dragged, the place under the cursor (the maximum times the cursor's height into the bar over the bar's height less
  18, plus a half) goes to the bar. **It drifts (kept):** the tab is placed on a track 34 shorter than the bar
  (`ResizeAreas`), so it slides from under the cursor as it is dragged. **FIX (A):** a bar 18 high divides by zero
  in the original; here its tab doesn't move it.
- No tab while the maximum is 0. The place is kept between 0 and the maximum.
- **FIX (A):** `ScrollEventHandler` reads the message at +0x4ac of whatever object it is given; here only an arrow's
  or an area's (0 for anything else, which the original would read past an `aObject`). `SetCursorPos` goes through the
  platform layer (`winput::setCursorPos`, which moves the window's own cursor through the display's `warpCursor`).

## Windows, menus and button bars (`Awindow.cpp`, `src/gui/awindow.*`)

- **`aTitleWindow`** (0x4c0 bytes): its own rectangle is the inside; its children outside it are the title bar (13
  high, 12 wider, from 2 left), the left edge (2 wide), the bottom (2 high, 4 wider) and the right (10 wide, 2 taller)
  with the resize corner (art 0x29, 8 by 8) at its foot. `init` moves the window 13 down, under its bar. Fatal when a
  piece can't be made. While dragged (not iconized) only the bar and edges are drawn. `resize` keeps it at least as
  wide as the bar's buttons and, on the grid, to the nearer 40.
- **`aTitleBar`** (0x540 bytes): gray (8), the title in `blackFont`, a close button at the right (posts 0xd to the
  window), two zoom buttons (0x1a, 0x1b) and a camera button, hidden. Dragged, it moves its window, which follows the
  cursor unless over an object at depth 100, and comes back to the scroll rect's edge if the bar leaves it wholly.
  **FIX (A):** a bar with no window (the original reads it through null) only paints.
  **FIX (A):** the title is copied with no bound in the original; here one past 127 characters is cut there instead
  of running over the buttons' pointers.
- **The edges' paint routines** (`titleBarPaint`, `leftBarPaint` and the rest, the camera window's three): gray boxes
  with light and dark lines.
- **`handleResizeButtonEvent`**: held, the window is sized so its bottom right is under the cursor. **FIX (A):** its
  `SetCapture` and `ReleaseCapture` are the application's grab and release.
- **`handleSwoopyButtonEvent`**: clicked, flips the window's camera's swoopy flag. **Quirk (kept):** with no window or
  camera, the button keeps the mouse after the release.
- **`aMenu`** (0x5b0 bytes): a drop-down of up to 25 items of 39 characters in `whiteFont`, each with a callback, a
  number and a key letter; `"::::"` is a separator, drawn as a line. Let go over an item, its callback runs; the menu
  hides and lets the mouse go either way. Kept as written:
  - `AddItem` cuts the caller's own string at 39 when it is longer (it writes into the caller's buffer).
  - `AddSeparator` returns the new count (`AddItem` the index), doesn't resize the menu, and gives the item no
    callback: `SetCallback` or `SetMessage` on a separator writes through null in the original (no menu does).
    **FIX (A):** here nothing is set; a negative index to any of the menu's calls is taken as past the count.
  - `RemoveItem` moves the items after it up, but their key letters stay where they were.
- **`aToolBar`** (0x538 bytes) and **`aWindowBar`** (0x524, untitled, with an insert): button bars of 8 to a row, 32
  by 32, never made by the game (preserved). **Quirk (kept):** `RemoveButton` clears the slot past the last instead
  of the last, so the last button stays listed twice; with 25 buttons that slot is the bar's `horizontal` flag.
  **FIX (A):** a negative index is refused, and 0 buttons to a row (a division by zero there) lays nothing out.
- `aStartupWindow` is the start-up animation, below; `aEmptyTitleWindow` and `aMessageBox::handleEvent` are further
  down. Awindow.cpp's static initializer (`0x0061b920`, `0x0061b930`) is a bare return.

### The start-up animation (`aStartupWindow`, preserved)

A full-screen window (0x4c8 bytes, vtable `0x0077be18`) the game never makes: a "linking up" scene, one step per
`display`, for 640 by 480. `setup` reads art.pak's packets 0x2d, 0x2e and 0x2f whole into `malloc` blocks (three
shape tables: the bunker scene, the uplink picture, two static pictures), and picks one of 12 satellites from
`satPos` (set by the constructor). Each `display` (while showing; hidden, only while sliding) counts the step on,
then, with a `SoundSystem` only, draws what that step adds and plays a sound bite: 0x11 at the start and at "GO",
0x0f for each dot, 0x10 (a click) for each line and each piece of text, 0x20 when the static starts, 0x21 the hiss.

| Steps | What it adds |
| --- | --- |
| 0 | The bunker scene (shape 0 of 0x2d, at the middle of the screen) |
| 9, 0x13 | The bunker's antenna dot (0x10a, 0xe5), and a line from it down to (0x1c1, 400) |
| 0x1d to 0x26 | "Forward Command Bunker" typed two letters a step at (0x1c7, 0x18b), color 0xfd |
| 0x27 | "Uplinking..." in the line font 1.6 times bigger, color 0xfc |
| 0x31 | The uplink: a line from the antenna to the satellite |
| 0x3b to 0x44 | Static (below); then each step the scene redrawn, static over it and the uplink picture (0x2e) on top |
| 0x45 | The scene clean again, the satellite's dot |
| 0x4f to 0x55, 0x59 to 0x62, 0x6d to 0x76 | "CommSat CSM-43a", "Establishing Protocols", "Establishing Downlink" typed under the satellite |
| 0x77 to 0x8b | The downlink: a line to the field site (0xf3, 0x101), its dot, a line on to the left |
| 0x95 to 0x9f | "Field Site Linking..." typed, then a big "GO" |
| 0xa9 | The hiss starts (its number kept in `noiseSample`), static, the first static picture (0x2f's 0) |
| 0xab on | Each display: 1 in 10 static and the first static picture; else 3 in 10 static and the second |

The static (`doStatic`): row by row down the window, 3 in 10 rows get random dark pixels (0 to 31), and half of the
rest a copy of a random row. `endStatic` wipes the window to 0. `destroy` frees the three tables and takes the
window off the screen. **Quirks (kept):** the copied rows are the screen's, from its top left, as long as the
window is wide (right only for a window at 0, 0 the screen's width); "CommSat"'s second piece prints "mS" but moves
on by the width of "Ms" (the same in the line font); the step counts on with no sound system, drawing nothing; step
0xae of the script's switch is only the static's shared tail. The original's constructor leaves two of the table
pointers as the block held them, freed by a `destroy` before `setup`; the port's objects start at 0.
**FIX (A):** with no screen window, `destroy` takes nothing off; a window bigger than the screen copies no rows past
its pixels. Displayed before `setup`, the shape draws read null tables, which draw nothing here (registered tables
only, `sprites.md`).

## Text boxes (`Atextbox.cpp`, `src/gui/atextbox.*`)

- **`aTextObject`** (0x5b8 bytes): a one-line box the player types into, up to 254 characters in `greyFont`, framed,
  with a 0x7f cursor after the text while it has the keys; characters are dropped from the front until it fits.
  Left down: it takes the keys and comes to the front (the screen drawn again). Enter posts 0x17 to its parent.
  Disabled, its events go only to its event routine. `setText` doesn't draw. **Quirk (kept):** Backspace clears the
  byte after the text, not the last character, so the character stays on screen until the next key replaces it.
- **`aScrollTextObject`** (0x4e8 bytes): lines in their own colors on an `aScrollPort` as tall as they are, shown
  from row `firstPixel`, with a tab (9 wide, `PaintScrollTab`, color 0x1a) just right of the box to scroll it. The
  text is one buffer of 4 KB: for each line a color byte (green 0x0b, blue 0x0c, black 0x10, grey 0x19, white 0x1f,
  red 0xef, yellow 0xf2; anything else dim), the line and a newline, each drawn in that color's font at the box's
  size. `Print`, `PrintWrapped` (cut at spaces to the width), `Clear`; four lines can be highlighted with a color.
  Set up without aObject's init (its frame a pane on the screen, shown 1 rather than -1). Kept as written:
  - A line that doesn't fit is cut at the buffer's end and the length not moved past it, so the next line writes
    over it.
  - A tab in the text starts a second column, but the tab looked for is the first anywhere after the line, so a
    later line's tab makes this one run on to its column; the tab is changed in the buffer as it is drawn.
  - The dragged tab takes the cursor in the box's parent (the box's y, not its place on the screen): inside a
    window it drags off from the cursor.
  - **FIX (A):** `ScrollTabEventHandler` reads the box's tab from whatever the tab's parent is (a crash with none);
    here a tab outside a scroll text box doesn't move. `Print(null)` with two bytes left takes the length of
    nothing in the original (a crash); here the color byte stays and nothing more.
- **`aTransparentTextObject`** (0x5b0; no vtable in the exe, never made, preserved): a label in one color over what
  is behind it, in `lgGreyFont`, sized to its widest line and its lines.
- **`aChatInput`** (0x5c4) and **`aChatWindow`** (0x4b0): a network game's chat. The window shows the lines
  received (each line's rows scrolled up by its height, written at the foot through the logistics text writer,
  SMUTI) above its input line: a team button (pushed: to the team only) and the text, wrapped over two lines, in
  `whiteFont` with a blinking cursor (`GetCaretBlinkTime` through the platform layer, `winput::caretBlinkTime`,
  530 ms as Windows' default). Enter sends the line and shows it in the window; the Enter that opened the box
  (`FirstReturn`) is skipped; '%' can't be typed (it would start a color code); Alt keys go to the interface.
  **Quirk (kept):** the cursor is placed by measuring every line cut anywhere, while the text is drawn cut at
  words, so past the first line the cursor can sit away from the text's end. **FIX (A):** the input reads its
  parent as the chat window whatever it is (here only a chat window shows the line); a message whose line passes
  2 KB ran past the original's buffer (cut here); a line taller than the window made the move's size negative (a
  crash; here nothing moves).
- **`chatHooks`** (until the network game, MC1-19, and the text writer are ported): sending a line, the team and
  the local player, a player's name and color, SMUTI's writer, and the scenario's chat callback.

## The list and the combo box (`Alistbox.cpp`, `src/gui/alistbox.*`)

- **`aListBox`** (0x4d0 bytes): up to 100 lines of 39 characters in `greyFont`, a line apart by the font's height
  and 8, the selected one filled with 0xb. Picked with the mouse (dragged above or below, it scrolls a line) or the
  keys (Page Up and Down, Home, End, Up, Down). `ActivateScrollbar` sets up the scroll bar beside it (made by
  `init`, never set up until then), shown only when lines are hidden; without one the box grows to show every line.
  Kept as written:
  - `AddItem` cuts the caller's own string at 39 characters.
  - A scroll bar never activated is deleted without its destroy.
  - End or Page Down with fewer lines than the box shows puts the first line shown below 0. **FIX (A):** the rows
    above the first line get no text; the original wrote the 40 bytes before the lines there as text.
  - **FIX (A):** a negative index to `ChangeItemString` wrote before the lines (refused here); `GetItemString(-1)`
    (nothing selected) gave the 40 bytes before them (nothing here).
- **`aComboBox`** (0x4b8; never made by the game, preserved): a text box with the selected line, a button (art 0xe,
  0xf) and the list dropped below it; 0x15 (the button, or a click in the list) shows the list, or hides it and puts
  the selected line in the text box. **Quirk (kept):** the button is made h wide and w high before its picture sizes
  it. Closed with nothing selected, the original's text box got the 40 bytes before the list's lines (nothing here,
  through `GetItemString`'s guard).

## The help tip (`ahelp.cpp`, `src/gui/ahelp.*`)

**`aFloatHelp`** (0x4f4 bytes): one or more lines (63 characters at most, split by newlines) in the line font, white
on no back color, following an object on the map while the game runs: centered below its picture (7 more for a mech,
10 for classes 3, 0x10 and 0x1b), shown only on the turn the object is seen; a terrain object's tip 90 below its
place (`MiscTerrainObject::getScreenPos`, `floatHelpHooks` until the bridges are ported). Never found under the mouse.
**Quirk (kept):** `SetHelpText` leaves the tip's size only when its height is 6 a line, which it never is, so it is
sized again each time. **FIX (A):** text of 64 characters or more is cut with its end at +0x4ec in the original, the
low byte of the object's pointer, which it then follows (another object, or a crash); here the end is the text's
last byte.

## The holder, the camera's window and the version box (`Asystem.cpp`, `Awindow.cpp`)

- **`aHolderObject`** (no vtable or constructor of its own): one or two panes, side by side (vertical) or one above
  the other when tiled, else only the active one shown, each filling its share. No port of its own: it shows only
  its children. Kept as written: tiled with an odd size, the second pane is a pixel bigger; the first pane removed
  with a second there leaves the second in both places. **FIX (A):** retiled with no active pane (-1), the original
  read the word before the panes (null in every holder, so it stopped; anything else crashed); here it stops.
- **`aEmptyTitleWindow`** (0x4d4 bytes): the camera's window, a holder 8 below where it's asked for under its own
  title bar, side bars, bottom bar and resize corner. With a camera in its first pane, 0xd (closed) turns the
  camera off and takes the window off the screen, 0x1a zooms (only zoomed out while paused, in a network game or
  with `only45Pixel`), 0x1c drops the camera's target. **Quirk (kept):** the left bar's init isn't checked. Its
  panes are its children, so closing it while it holds any stops at aObject's destroy's assert ("Number of
  Children NOT Zero"): they are taken out first.
- **`aMessageBox`** (0x4b0): the version box (Ctrl+Alt+V with cheats on): the text in `whiteFont` above an OK
  button (art 0x10, 0x11) that runs `DestroyVersion`, in the middle of the screen; it holds the mouse, and passes
  only what lands inside it to its button. **FIX (A):** the original went on with no box or no button (out of
  memory: a crash); here nothing is shown. The events' `makeMessageBox` hook it replaces is gone.
- **`DebuggerWindow`** and **`ScrollingTextWindow`** (`abldbug.cpp`): the script debugger's window ("ABL Developer
  Studio (tm)", made only when the debugger is on, which the game never turns on): an output pane printing each
  line at its foot in the system font, above a command line ("\"?\" for help"). The pane's print scrolls it up 10
  rows: with the window shrunk until the pane is 10 high or less, the original's pane scroll comes back with the
  caller's registers spoiled and the print crashes (`vfx.md`); here the pane is cleared.

## The shell's palette helpers (`Asystem.cpp`, `src/gui/gdi.*`)

What `Asystem.cpp` keeps for palettes and the window's desktop, ported with MC1-75. Only the first is called:

- **`aSystem::activatePaletteFromTGA`** (0x615240, the logistics screens' palette changes): a TGA's color map
  (`artPath` + the name, else the name as given) put on the screen from color 0 (`activatePalette`), and the
  see-through tables built from it (`InitAlphaLookup`, `sprites.md`). A file it can't open or of size 0:
  `GeneralMsg` ("Error reading '...'"). The file and the colors in `guiHeap`, freed after.
- **`GetPaletteFromArt`** (0x612a60, never called): the same color map, kept in a new `systemHeap` block for the
  caller.
- **`CreatePaletteFromGIF`**, **`CreatePaletteFromRAM`**, **`CreateSmackPaletteFromRAM`** (0x610140, 0x6102f0,
  0x610380, never called): a GDI palette for the desktop in 256-color modes, from a GIF in `palettePath`, 6-bit
  colors or 8-bit ones (a movie's): a `LOGPALETTE` of 256 entries flagged `PC_NOCOLLAPSE`, from a `guiHeap` block of
  0x408 bytes freed after.
- **`createDIBSection`** (0x610070, never called): an 8-bit DIB section of the window, top row first, its
  `BITMAPINFO` (0x428 bytes) given or taken from `guiHeap`; its colors `DIB_PAL_COLORS`, the 256 indexes 0 to 255.
  0; 3 with no memory for the header; 2 with no bitmap.
- **`parseCommandLine`** (0x610b30, never called; `ParseCommandLine` splits the line itself, `shell.md`): the
  numbered word of the command line, its length; 0 past the last, -1 (and nothing) when it doesn't fit. **Quirk
  (kept):** past a skipped word its spaces aren't skipped, so every number past 0 gives the second word.
- **The static initializers** (0x60da40 to 0x60db10): `prevDisplayMode` from `displayMode` (0 then; nothing reads
  it) and six timers to 0. The port's globals start zeroed; nothing is ported.

GDI's palettes and DIB sections are stand-ins (`src/gui/gdi.*`, FIX (A)) that hold what Windows would have, so the
helpers run as written. Where the original could crash, here: the names by `snprintf` (its `sprintf` ran a long name
on past 252 bytes, 128 for the GIF); a TGA shorter than its color map reads the missing bytes as 0; no memory for the
colors or the palette, nothing more is done (the original writes through null); a GIF of fewer than 256 colors gives
0 for the rest (the original left what the stack held).

## ScrollScreen (`Asystem.cpp`)

`scrollCallback`, each frame of a mission (`InterfaceObject::StartScenario` sets it), from the scenario's fifth
turn and only with `theInterface`:

1. **The view.** With `mainHolder`'s camera: its direction from the interface (+0x10: 0 up, clockwise on to 7
   up-left), or with none (-1) from the cursor. A cursor inside the screen's scroll box (`scrollLeft` to
   `scrollBottom`, its right and bottom edges outside) clears `scrollWait`. Outside it, the first frame moves at once
   and sets `scrollWait` to the clock; after that the view waits until the interface's edge wait (+0xae, 500 ms) has
   passed since then, and moves every frame. A cursor on the box's right or bottom edge itself starts the wait but
   moves nothing (the step is taken only past the edge): with `setScrollRect`'s box (1 to the width or height
   less 4) the left and top scroll from the last pixel only, the right and bottom from the last three.
2. **The step:** the interface's speed (+0xaa, 4) times the frame's length times 15, halved at full size
   (`cameraScale` 100), each way by `scrollCamera` (`camera.md`). The view window's point (its +0x4c0) is projected back
   onto the map first and put back after, so it stays on the same place of the ground.
3. **The tactical map:** by its own direction (+0x14), the map step (+0xac, 1) each way (`TacticalMap::scrollMap`).

What it reads of `InterfaceObject` (the interface's fields, `mainHolder`'s camera, the view window's point, the
tactical map's scroll) comes through `scrollHooks` until step 5 ports it. The cursor and the clock are
`winput::cursorPos` and the display layer's tick count (FIX (A)). **FIX (A):** a camera with no view window moves
with no point to keep (the original reads through null; `mainHolder`'s always has one).

ScrollScreen isn't on screen yet: its window test waits for `InterfaceObject`, and the debug start's map view
(`shell.md`) uses its own scroll.

## Logistics objects (`lport.cpp`, `src/logistics/lport.*`)

The logistics screens draw into ports of their own, made in the logistics heap (`globalLogPtr`'s heap at +0x23c,
`logisticsHeap` here) rather than `guiHeap`.

- **`lPort`** (0x14 bytes, as `aPort`): `init(w, h, withPixels)` makes its window and a pane on all of it again
  whatever the size (the old ones freed); the pixels only when asked, and never for the screen's port. `init(name)`
  reads an 8-bit TGA (its size at +0xc and +0xe, the pixels at +0x312) from `artPath`, else the name as given, and
  copies the pixels in as they are. Unlike `aPort`'s, there is no "x_" file on planet 1. `resize` makes new pixels
  (not kept); `destroy` frees the pixels, window and pane.
  - Kept as written: a size that can't be made (0 high) leaves the file's memory unfreed in the heap.
  - **FIX (A):** the path and the error message by `snprintf` (the original's `sprintf` and `strcpy` ran on past 252
    bytes); a file too short for its header or pixels reads the missing bytes as 0, where the original read past
    the file's memory.
- **`lObject`** (0x4bc bytes): an `aObject` drawn into an `lPort` of its own (+0x4ac), its frame on the screen from
  the logistics heap too. Given a port at `init` instead, it keeps it at +0x4b0 and makes none of its own (the scroll
  pane gives it its content this way). `draw` puts its background (`setBackground`, an `lPort` read from a picture,
  color 0 see-through) and its animation into its port, then its paint routine and its children; `display` copies
  the port onto its frame, then shows its children. `FillBox` wipes a rectangle of its port to a color.
  - Kept as written: `destroy` takes out its first child and then deletes the new first one each time round, so of
    two or more children the first is taken out but never deleted.
  - **FIX (A):** with a port given (none of its own), `draw`, `display` and `FillBox` do nothing; the original
    works through the null port, a crash, so no screen does it. A second `init` frees the old frame to the logistics
    heap (the original handed it to the C library, a crash). Iconized with no icon, nothing is drawn. The heap full,
    `init` returns 3 instead of going on with no port.

Its fields (`src/logistics/lport.h`):

| Field | Offset | Meaning |
|---|---|---|
| `lportValue` | +0x4ac | its pixels (its own, made by init; or a scroll pane's content) |
| `displayPort` | +0x4b0 | the port init was given in place of its own (only kept) |
| `lbackground` | +0x4b4 | drawn into its port first (setBackground) |
| `field4b8` | +0x4b8 | init: 0; read by the logistics screens |

## The scroll pane (`scrlpane.cpp`, `src/gui/scrlpane.*`)

**`ScrollPane`** (0x508 bytes): an `lObject` that shows a window onto a taller content port, with a 13-pixel scroll
bar at its right. `init(w, h, x, y, background)` (the slot of aObject's `init`, its arguments taken as width and
height first) makes the content port the pane's height and 13 less wide, wiped to 0x10, a copy of the background
given, and the bar from `logart\scroll.tga` tiled down it with `supbup.tga` and `sdnbup.tga` at its top and bottom
(each arrow 16 rows). A clean copy of the bar is kept (`barPixels`). The pane starts hidden, at depth 100: the
screen that made it shows it.

- **`setDisplayPort(port, deleteOld, keepPlace)`** gives it its content: the scale (the content's height / 100, so
  the scroll is a percent), the largest scroll, and the thumb made again at the top. The thumb's height is the pane's
  share of the content times the bar between the arrows (3 at least), drawn in 13-pixel rows. Unless told to keep
  the place, the share the children were scrolled by carries over.
- **`setScrollPos(percent)`** and **`setSliderPos(top)`** move the scroll and the thumb together (the thumb from 16
  to its lowest top), erase the old thumb from the clean copy, and move every child up by how far the scroll went
  (`setChildren`). `display` copies the background, the content at the scroll and the bar onto its frame; its
  children are not shown (the content's owner draws them into the content).
- **The bar:** the left button on an arrow presses it (`lscsb03.tga`/`lscsb04.tga` into the clean copy), steps a row
  (the first child's height; with no children, a line of the black font) and starts a 200 ms repeat (timer 6). On
  the thumb it starts a drag; elsewhere between the arrows it pages by the thumb's height. Letting go on the bar puts
  the arrow's picture back. Off the bar, mouse events go to the child under the cursor; keys go to the parent.
- Kept as written:
  - An arrow let go off the bar stays held: still pressed, and the thumb can't be dragged until an arrow is let go
    of on the bar.
  - The repeat's step up goes one row further than a click's; a step down from partway through a row skips to the
    row after next.
  - The pressed and let-go arrow pictures go into the clean copy only, so they show at the next erase (a scroll).
- **FIX (A):**
  - What falls outside the bar's pixels is left out (`copyInto`). The original writes on into the heap's other
    blocks: the thumb in a pane under about 35 high (its top below the bar), and the clean copy over a pane resized
    taller than its bar.
  - A first child 0 high gives no step (the original divides by it, a crash).
  - A pane with no parent doesn't draw or pass keys through it (the original calls through null).
  - A picture that didn't load (no pane) isn't copied, a bar tile 0 high isn't divided by, and a pane never made (no
    bar) displays none. Each of these is a crash in the original.
  - The heap full: no content port, no clean copy and no thumb pixels are worked through null; the pane shows nothing
    and takes no events.

## The ticker (`ticker.cpp`, `src/logistics/ticker.*`)

**`Ticker`** (0x5e0 bytes): the line of news along the logistics screens, an `lObject` that draws into a port it is
given rather than its own. `Logistics::init` makes the one ticker (`new Ticker`, its `init()`, then
`init(3, 3, 0xcd, 1, port)` with another object's port given, kept as `lObject`'s), puts it in that object, sets its
font to `medWhiteFont`, and gives it a background: a port 0xcd wide and a line of `medWhiteFont` high, wiped to
0xed (`setBackPane` keeps a copy). The screens set the port it draws into (`setPort`) and the strip's place
(`setPos`) as they come up, and its text (`setString`). `globalLogPtr`'s first field points at it, and its destructor
clears it (`logisticsTicker` here, a stand-in until `Logistics` is ported).

- **The text** (`setString`): new text (the same again does nothing) is kept, 254 characters at most, measured in the
  ticker's font, and drawn in `medWhiteFont` into a new text port as wide as it is, wiped to 0xff (see-through). Text
  wider than the strip (`maxWidth`) is drawn half the strip in, its port that much wider: a gap before it comes round
  again. No text (null or empty) puts the background back at the strip's place and shows nothing.
- **Every event** (`handleEvent`), with text: the background is put back under the strip, in the port and in the
  strip's own port. Text that fits is then drawn at the strip's place, whatever the event. Text wider than the strip
  moves only at a timer event whose id is 7: the text port from the scroll on is copied into the strip, and where its
  end comes before the strip's, its start again after the end; the strip is drawn into the port; the scroll moves on
  2 pixels, or, once past the end, round by the text port's width.
- **Its timer:** `init()` adds a timer of id 4 every 75 ms, whose events only put the background back (or redraw text
  that fits), never the scroll. Id 7 is a timer `Logistics::setUpPurchaseScreen` adds (every 250 ms) to one of the
  logistics screens' objects; how its events reach the ticker is for the logistics screens' port to confirm.
- `draw` and `display` do nothing: the ticker draws only from its events. `destroy` deletes its background, text and
  strip ports and lets go of the port it draws into (not its own).
- Kept as written:
  - The text is measured in the ticker's font but drawn in `medWhiteFont`, and its port is as high as
    `medWhiteFont`; the game sets the font to `medWhiteFont`, so they agree.
  - What is measured is the 254 characters kept; what is drawn is the whole string given (cut at the port's edge).
    A string longer than 254 is never the same as the one kept, so setting it again draws it again from the start.
  - `init(x, y, w, h, port)` with no port given makes the `lObject`'s own port, which `setPort` then replaces and
    `destroy` lets go of without freeing (it stays in the heap). The game always gives one.
- **FIX (A):** a port the logistics heap had no room for (no port, or `lPort::init` failing so it has no pane) is
  neither drawn from nor into; nor is a port never given (`setPort`), and with no font the text measures 0 wide. In
  each case the original works through the null port, pane or font: a crash.

Its fields (`src/logistics/ticker.h`):

| Field | Offset | Meaning |
|---|---|---|
| `text` | +0x4bc | the string shown (254 characters at most, setString) |
| `scroll` | +0x5bc | how far the text has scrolled, in pixels |
| `font` | +0x5c0 | the text is measured in it (and drawn in medWhiteFont) |
| `backPane` | +0x5c4 | a copy of the background under the strip |
| `textPort` | +0x5c8 | the text drawn, as wide as it is (and half the strip before it, scrolling) |
| `stripPort` | +0x5cc | the strip, maxWidth wide: the scrolled text put together here |
| `stripX` | +0x5d0 | where in the port the strip goes |
| `textWidth` | +0x5d8 | the text port's width; 0 with no text |
| `maxWidth` | +0x5dc | the strip's width |

## Events and the widgets

`aEvent::clear` leaves `wParam` and `lParam` as they were, so a message a widget posts (`aPostMessage`), and the
scroll tab's 0x6a to its bar, carry whatever the stack held there; the port's are 0 (FIX (A)). Nothing that
receives one reads `wParam`.

## Text in the draw list (`FontElement`, `src/Engine/cfont.*`)

A line of text drawn in its depth's turn in each frame's draw list: `drawlist.md`.

## Struct fields and functions (src/gui)

Struct fields (the offset and what the header says the field holds):

### aAnimation (`aanim.h`)

| Field | Offset | Meaning |
|---|---|---|
| `frame` | +0x00 | the shape shown |
| `frames` | +0x04 | the table's shapes |
| `shapes` | +0x08 | the shape table, from guiHeap |
| `frameRateValue` | +0x0c | frames a second |
| `widthValue` | +0x10 | the first shape's bounds |
| `lastTime` | +0x18 | clock() at the last frame change (loadShape: at loading) |
| `now` | +0x1c | clock() at the last draw |

### aButton (`abutton.h`)

| Field | Offset | Meaning |
|---|---|---|
| `downPort` | +0x4b0 | shown while it has the mouse |
| `grayPort` | +0x4b4 | shown while disabled |
| `leftCallback` | +0x4b8 | the left button's (guiHeap) |
| `rightCallbackValue` | +0x4bc | the right's |
| `disabled` | +0x4c0 | non-zero: grayed, no events |
| `framed` | +0x4c4 | a raised (sunken while down) frame drawn (init: -1) |

### aToolButton (`abutton.h`)

| Field | Offset | Meaning |
|---|---|---|
| `unused4cc` | +0x4cc | to the 0x4d8 made (nothing reads them) |

### aFont (`afont.h`)

| Field | Offset | Meaning |
|---|---|---|
| `data` | +0x00 | the file, from guiHeap |
| `colors` | +0x04 | the translation table VFX draws through: each color to itself |

### aFloatHelp (`ahelp.h`)

| Field | Offset | Meaning |
|---|---|---|
| `text` | +0x4ac | lines split by '\n' |
| `object` | +0x4ec | the object it floats below (set by the interface) |
| `color` | +0x4f0 | the text's (init: 0x1f) |

### aListBox (`alistbox.h`)

| Field | Offset | Meaning |
|---|---|---|
| `highlighted` | +0x4b4 | the last selected that was drawn |
| `top` | +0x4b8 | the first line shown |
| `items` | +0x4bc | 100 lines of 40 bytes, from guiHeap |
| `font` | +0x4c0 | greyFont |
| `scrollBar` | +0x4c4 | made by init, set up by ActivateScrollbar |
| `itemHeight` | +0x4c8 | the font's height and 8 |

### aObject (`aobject.h`)

| Field | Offset | Meaning |
|---|---|---|
| `gridSnap` | +0x04 | kept on a 40-pixel grid (resize; bringToFront moves those it covers) |
| `frameValue` | +0x08 | its place on the screen: a pane on screenPort's window (::operator new) |
| `xValue` | +0x14 | in its parent |
| `depthValue` | +0x1c | its children are kept in order of it |
| `maxW` | +0x20 | state 1's size and place |
| `normalW` | +0x30 | state 0's |
| `iconW` | +0x40 | state 2's (setIcon: the icon's size) |
| `stateValue` | +0x50 | 0 normal, 1 maximized, 2 iconized |
| `showing` | +0x54 | non-zero: drawn and found (init: -1) |
| `field58` | +0x58 | init: -1; aSystem::start sets screenWindow's to 1; read by the game |
| `hidden` | +0x5c | slid off (HideMe) |
| `slide` | +0x60 | the pixels still to slide by, each display |
| `hideDirection` | +0x64 | 0 left, 1 up, 2 right, 3 down (init: 3) |
| `savedX` | +0x68 | where it slides back to (HideMe: on the screen; moveTo: in its parent) |
| `transparent` | +0x70 | its port drawn with color 0 left out |
| `childList` | +0x74 | in drawing order, the last on top |
| `backgroundPort` | +0x478 | drawn into its port first (draw) |
| `iconValue` | +0x47c | shown when iconized |
| `backColorValue` | +0x494 | 0xff: none (init) |
| `portValue` | +0x498 | its pixels |

### aPort (`aport.h`)

| Field | Offset | Meaning |
|---|---|---|
| `bitmapValue` | +0x0c | from guiHeap; its pixels from guiHeap too (the screen's: the screen's) |
| `frameValue` | +0x10 | from guiHeap, on all of the window |

### aScrollButton (`ascroll.h`)

| Field | Offset | Meaning |
|---|---|---|
| `message` | +0x4ac | 0x65 up, 0x66 down |

### aScrollArea (`ascroll.h`)

| Field | Offset | Meaning |
|---|---|---|
| `message` | +0x4ac | 0x67 page up, 0x68 page down |

### aScrollBar (`ascroll.h`)

| Field | Offset | Meaning |
|---|---|---|
| `scrollMax` | +0x4ac | 0: no tab |

### aSystem (`asystem.h`)

| Field | Offset | Meaning |
|---|---|---|
| `directDraw` | +0x4ac | /+0x4b0 DirectDraw made |
| `primarySurface` | +0x4b4 | the full-screen surface |
| `flipToGDIFlag` | +0x4cc | setFlipToGDI's -1 |
| `palette` | +0x4d0 | the colors as last set, before gamma |
| `gamma` | +0x7d0 | 0 to 3: GammaColorTranslation applied that many times |
| `screenOffsetXValue` | +0x904 | the window's place (WM_MOVE) |
| `windowMade` | +0x90c | the window |
| `callbacks` | +0x914 | run each frame |
| `grabbedObjectValue` | +0xaa0 | the object that has the mouse (grab) |
| `textObjectValue` | +0xaa4 | the text box that has the keys (setText) |
| `currentObjectValue` | +0xaa8 | the object under the cursor |
| `cursorType` | +0xadc | the cursor asked for (SetCurrentCursor) |
| `fieldae0` | +0xae0 | -1: the cursor hidden (showCursor), SetCurrentCursor does nothing |
| `smackerWindow` | +0xaec | the movie the screen shows alone (startSmackerMovie's last) |
| `smackerMovie` | +0xaf0 | never set in this exe; ended and cleared as +0xaec is |
| `openingMovie` | +0xaf4 | aOpeningSmackerWindow::init's (never called) |
| `scrollLeft` | +0xaf8 | the screen's edges where the map scrolls (setScrollRect) |
| `cursor` | +0xb08 | the cursor shape shown (cursorShapes), -1 none |

### InterfaceScroll (`asystem.h`)

| Field | Offset | Meaning |
|---|---|---|
| `viewDirection` | +0x10 | the view scrolled by the keys: 0 up, on clockwise to 7 up-left; else the mouse |
| `mapDirection` | +0x14 | the tactical map's, the same; -1 none |
| `viewSpeed` | +0xaa | the view's step at 15 frames a second |
| `mapStep` | +0xac | the tactical map's step |
| `edgeWait` | +0xae | milliseconds the cursor stays at an edge before the view moves on |

### aHolderObject (`asystem.h`)

| Field | Offset | Meaning |
|---|---|---|
| `tiled` | +0x4b4 | both panes shown |
| `activePane` | +0x4b8 | -1: none (init) |
| `vertical` | +0x4bc | tiled side by side, else one above the other |

### aTextObject (`atextbox.h`)

| Field | Offset | Meaning |
|---|---|---|
| `font` | +0x4ac | greyFont |
| `text` | +0x4b0 | up to 0xfe characters; +0x5ae, the last, stays 0 |
| `disabled` | +0x5b4 | non-zero: its events go only to its event routine |

### aScrollTextObject (`atextbox.h`)

| Field | Offset | Meaning |
|---|---|---|
| `firstPixel` | +0x4ac | the port's row at the box's top |
| `highlightColor` | +0x4b0 | init: 0xff |
| `highlightLine` | +0x4b4 | a line filled with its color behind the text; -1 none |
| `textBuffer` | +0x4c4 | 0x1001 bytes from guiHeap |
| `unused4d4` | +0x4d4 | nothing here reads them |
| `failed` | +0x4dc | set when init or a port's growth fails |
| `tabColumn` | +0x4e0 | a tab's second column; below 0, tabs are spaces. Never set: the |
| `fontSize` | +0x4e4 | 0 small, 1 medium, 2 large |

### aTransparentTextObject (`atextbox.h`)

| Field | Offset | Meaning |
|---|---|---|
| `color` | +0x5ae | init: 0xfd |

### aChatInput (`atextbox.h`)

| Field | Offset | Meaning |
|---|---|---|
| `cursorOff` | +0x5bc | non-zero: the cursor drawn in the back color (blinks with timer 0) |
| `font` | +0x5c0 | whiteFont |

### aTimer (`atimer.h`)

| Field | Offset | Meaning |
|---|---|---|
| `interval` | +0x00 | milliseconds |
| `last` | +0x04 | GetTickCount when it last fired (made: then, or ftol(scenarioTime)) |
| `eventType` | +0x10 | 0: a timer event (0x13) each interval; else that event once, then removed |
| `param` | +0x14 | the one-off event's wParam (a timer event's: the id) |
| `scenarioTimed` | +0x18 | due by the mission's clock (scenarioTime) rather than GetTickCount |

### aTimerManager (`atimer.h`)

| Field | Offset | Meaning |
|---|---|---|
| `whackCount` | +0x004 | removals waiting for the unlock |

### Whack (`atimer.h`)

| Field | Offset | Meaning |
|---|---|---|
| `callback` | +0x4ac | TimerCallback's, in the application's while there are timers |
| `locked` | +0x4b0 | while an event is out (removals then wait, but for `except`'s) |
| `except` | +0x4b4 | the timer whose event is out |

### aTitleBar (`awindow.h`)

| Field | Offset | Meaning |
|---|---|---|
| `font` | +0x4ac | blackFont |
| `closeButton` | +0x530 | posts 0xd (close) to the window |
| `zoomButton1` | +0x534 | posts 0x1a |
| `zoomButton2` | +0x538 | posts 0x1b |

### aTitleWindow (`awindow.h`)

| Field | Offset | Meaning |
|---|---|---|
| `resizeButton` | +0x4b8 | the right edge's child |

### aMenu (`awindow.h`)

| Field | Offset | Meaning |
|---|---|---|
| `rightAlign` | +0x4ac | items written against the right edge |
| `selected` | +0x4b4 | the item under the cursor |
| `items` | +0x4b8 | 25 by 40 (guiHeap) |
| `hasLetters` | +0x4d8 | a letter column drawn at the right |
| `font` | +0x540 | whiteFont |
| `itemHeight` | +0x544 | the font's height and 8 |
| `callbacks` | +0x548 | (guiHeap) |
| `shownOnce` | +0x5ac | set by ShowGUIWindow, never cleared or read |

### aToolBar (`awindow.h`)

| Field | Offset | Meaning |
|---|---|---|
| `maxLength` | +0x4c4 | buttons to a row (init: 8) |
| `horizontal` | +0x52c | rows, not columns |

### aWindowBar (`awindow.h`)

| Field | Offset | Meaning |
|---|---|---|
| `maxLength` | +0x4b0 | (init: 8) |

### aSmackerWindow (`awindow.h`)

| Field | Offset | Meaning |
|---|---|---|
| `smack` | +0x4ac | the movie (SmackOpen's) |
| `firstFrame` | +0x4b0 | the next display wipes first |
| `moviePane` | +0x4b4 | in a window: where it is drawn, a pane over a window of its own |
| `fullScreen` | +0x4b8 | the movie the screen shows alone (aSystem::startSmackerMovie's last) |
| `surfaceType` | +0x4bc | full screen: SmackDDSurfaceType's |

### aStartupWindow (`awindow.h`)

| Field | Offset | Meaning |
|---|---|---|
| `bunkerShapes` | +0x4ac | art.pak's packet 0x2d (malloc's), drawn in the middle |
| `uplinkShapes` | +0x4b0 | packet 0x2e |
| `staticShapes` | +0x4b4 | packet 0x2f: shapes 0 and 1 over the static |
| `step` | +0x4b8 | the display about to be shown, from 0 |
| `field4bc` | +0x4bc | set to 0 (setState, setup), never read |
| `pen` | +0x4c0 | the text's width so far, where the next letters go |
| `satellite` | +0x4c4 | setup's 0 to 11: the point in satPos the link goes to |

### aEvent (`events.h`)

| Field | Offset | Meaning |
|---|---|---|
| `type` | +0x00 | aEventType |
| `object` | +0x04 | who gets it (handleEvent sets it) |
| `left` | +0x08 | the left button (non-zero down) |
| `key` | +0x0e | the virtual-key code, or the character |
| `scanCode` | +0x10 | the scan code and the extended bit |
| `x` | +0x14 | the cursor |
| `wParam` | +0x1c | the message's; a text box's 7 gained, 8 lost |

### ScenarioStandIn (`events.h`)

| Field | Offset | Meaning |
|---|---|---|
| `alwaysRevealed` | +0x288 | the mission FIT's AlwaysRevealed: what each side sees isn't cleared a frame |
| `godMode` | +0x289 | its GodMode: the whole map seen |
| `timeLimit` | +0x290 | the mission's time limit, seconds (0: none; the main window's clock) |
| `noise` | +0x29c | the screen's static on |
| `noiseOdds` | +0x2a0 | its odds, a percentage |
| `turnsA` | +0x2a4 | with turnsB, the turns before Escape pauses |

### MissionStandIn (`events.h`)

| Field | Offset | Meaning |
|---|---|---|
| `resultsScreen` | +0x08 | the mission results screen, when up |
| `over` | +0x44 | -1: the mission ends |

### ScrollPane (`scrlpane.h`)

| Field | Offset | Meaning |
|---|---|---|
| `sliderHeight` | +0x4bc | the thumb's height; 0: no thumb (the content fits) |
| `sliderTop` | +0x4c0 | the thumb's top in the bar |
| `sliderMaxTop` | +0x4c4 | its lowest top (setDisplayPort) |
| `sliderPixels` | +0x4c8 | the thumb's pixels, 13 a row (the logistics heap) |
| `field4d0` | +0x4d0 | the logistics screens' (FileScrollPane) |
| `childOffset` | +0x4e4 | the scroll offset the children were last placed for |
| `field4e8` | +0x4e8 | init and setChildren: -1 |
| `barPixels` | +0x4ec | the bar without its thumb, 13 a row (the logistics heap) |
| `backPort` | +0x4f0 | a copy of the background given to init, drawn under the content |
| `fullPort` | +0x4f4 | the content, all of it (its window is the pane's height) |
| `barPort` | +0x4f8 | the bar, 13 wide |
| `scale` | +0x4fc | the content's height / 100: pixels a percent |
| `maxScroll` | +0x500 | the largest scroll, in percent |
| `scrollPos` | +0x504 | the scroll, in percent of the content's height |

Functions not named above:

- `CloseListOnMousedown` (0x0060beb0): A combo box's list: left down posts 0x15 (close) to its parent.
- `FatalMsg` (0x006440d0): The crash report's header (McMsg1: the message, missionAppName, the scenario's time and turn) comes with the mission (step 5); then Fatal.
- `aSystem::setScrollRect` (0x0060e400): The map scrolls when the cursor leaves 1..width-4, 1..height-4 (ScrollScreen, step 5).
- `aSystem::SetCurrentCursor` (0x00615690): The cursor shown. 0xf, 0x10 and 0x11 are the interface's own (their shapes from its cursor base: +0xf, +0x2f, +0x4f), 0x12 shows shape 1. Nothing while the cursor is hidden (showCursor).
- `aSystem::showCursor` (0x00615730): Hidden (no shape, SetCurrentCursor held off) or shown again as the arrow (0).
- `aSystem::grab` (0x00614910): The object gets every mouse event until release; the window keeps the mouse (SetCapture).
- `aSystem::setText` (0x00614970): The text box that gets the keys: the last one told it lost them, the new one that it has them (EVENT_TEXT_FOCUS).
- `aSystem::RemoveTimer` (0x006155f0): Nothing without the manager (before start's, after stop's), as RemoveTimers.
- `aSystem::addCallback` (0x006147f0): 3 when 98 are held (the last of the 99 slots is never used), 2 for none, else 0.
- `aSystem::removeCallback` (0x00614840): The first slot holding it taken out, the rest moved down: 0; 1 when it isn't there, 2 for none.
- `aSystem::startSmackerMovie` (0x00614390): A movie opened and started in `window`, or without one in a window of its own ("Movie Time", the movie's size, in the screen's middle). `fullScreen`: the screen shows it alone (it is held at +0xaec until over). The window is put on the screen at depth 100 and drawn. -0x22222ffe when the movie can't be opened, 3 when there was no memory for its window, else the window's init or start's result (0: playing).
- `aSystem::tweakDDPalette` (0x00614a70): `count` colors from `first` (6-bit values when `sixBit`, taken to 8 by a shift) into the colors as set (+0x4d0), then on screen through the gamma level. Outside a movie in a window, colors 0..9 and 246..255 stay Windows'.
- `aSystem::gammaCorrectCurrentPalette` (0x00614d60): The next gamma level, 0 after 3.
- `aSystem::gammaCorrectCurrentPalette` (0x00614da0): Colors 10..245 again through GammaColorTranslation `level` times (here level 3 does go three times).
- `aSystem::activatePaletteFromGIF` (0x00615400): Reads a GIF (palettePath + name, else the name as given) and takes its colors out, into a local that is then dropped: nothing changes on screen (docs/discoveries.md). Never called; preserved.
- `ScrollScreen` (0x00611cd0): Each frame of a mission (scrollCallback, set by InterfaceObject::StartScenario), from its fifth turn: the view scrolled by the keys' direction, or by the cursor outside the screen's scroll box (at once, then after the interface's wait), at the interface's speed (halved at full size) for the frame's length; the view window's point kept on the same place of the map. Then the tactical map scrolled by its direction. docs/gui.md, "ScrollScreen".
- `InitWindowMode` (0x006125d0): From full screen to a window: DirectDraw set up again, the window put back where it was (or centered).
- `aSystem::resetDirectDraw` (0x0060df40): After a switch between a window and the whole display: the old surface wiped and released, the new one made.
- `smackWindowPointer` (0x007ab144): last (written, never read).
- `Cheat` (0x006117c0): Whether the last characters typed spell the code (any case): -1 and a beep if so, else 0. An empty code matches.
- `translateMessage` (0x00611860): A window message as the game's event, handed to handleEvent. The mouse's buttons and moves aren't here (CheckMouse polls them each frame); a key held, its repeats are (each with a count of 1). WM_CHAR also feeds the cheats. Always 0: WndProc goes on with the message.
- `CheckMouse` (0x006127e0): The mouse tracker's callback, each frame: the buttons polled (GetAsyncKeyState) and the cursor's place, as the game's events: left down and up, right down and up, then a move when the cursor moved.
- `EraseMouseInBuffer` (0x0061f080): (preserved); the debug start takes its cursor away with it.
- `RollDice` (0x00644b80): True `percent` times in a hundred: rand() scaled to 0..99 (rand's 15 bits times 100, shifted).
- `blankScreen` (0x0061e080): The screen wiped to color 0 and shown at once (with the cursor), as a movie ends.
- `SaveMouseBackBuffer` (0x0061df00): What the cursor is about to cover in the frame, saved (and its box cut to the screen).
- `EraseMouse` (0x0061eff0): The primary surface under the cursor put back.
- `DrawMouse` (0x0061f100): The cursor on the primary surface: what it covers saved, then its shape (shape 0x12 animates, a frame a tick).
- `MouseTimer` (0x0061ee80): One tick (on the timer's thread): full screen, the cursor redrawn on the primary surface when it moved or changed (or erased when hidden); unless a movie plays on the whole screen. Every 11th tick the sound's streams refilled.
- `MouseTimerKill` (0x0061edd0): The timer stopped once its tick is over (timeKillEvent: the thread joined).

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
- **`diff_widgets`** (`tests/differential/test_widgets.py`, about 20 seconds; seed 64, 30 rounds by default): random
  screens of every widget (buttons of each kind, spinners, scroll bars, title windows and bars, menus, both button
  bars, plain objects) on both sides, driven by every event they handle and every call the game makes on them
  (pictures from `art.pak` and from generated TGA files, items, buttons, sizes, moves, drawing with each paint
  routine). After each step, every object and its children, the events they sent, the callbacks run, and `guiHeap`
  and `systemHeap` byte for byte. aObject's constructor is hooked on the original's side to clear its block, as the
  port's objects start cleared (fields no `init` sets: `dragX`/`dragY`, the menu's `shownOnce`, an area's back
  color). When the original frees a structure's block (a port, window, pane, object, callback or timer), the port's
  bytes are copied into it, so a fresh pixel buffer later on that memory starts the same on both sides. Reaches
  every function in the three files.
  - **Left out:** what crashes the original and is guarded here (a separator's callback or message, a button let go
    with no parent, negative indexes, 0 buttons to a row, a bar 18 high dragged, a title bar with no window, titles
    past 127: `gui_widget_guards` below); event 0xd except to whole widgets (it destroys the part while its owner
    still holds it); the swoopy button's camera.
- **`gui_widget_guards`** (`tests/test_gui.cpp`, in `mcgtests`, run under the address sanitizer too): each of those
  guards' cases made to happen, with what the original would have written checked untouched.
- **`diff_widget_boxes`** (`tests/differential/test_widget_boxes.py`, about 45 seconds; seed 65, 30 rounds by
  default): random screens of three to six of the boxes (text boxes, scroll text boxes, labels, the chat input and
  window, lists, combo boxes, help tips over a stand-in object, camera windows with plain panes, the version box,
  the debugger's window and its output pane) on both sides, with the fonts, `art.pak` and the chat's pictures, and
  `MPlayer`, the session's players and SMUTI's writer stood in for. 120 calls a round: the mouse and keys
  (characters, the list's keys, Alt), messages, timer frames (the caret's blink), drawing, moves and sizes, the
  globals they read (paused, the results screen, the turn, `only45Pixel`), and every call the game makes on each
  class. After each, every object and its children, the log of what they sent, the pixels and both heaps, as
  `diff_widgets`. Seeds 1 to 45 by hand too, all passing. The original is made to match the port where it reads
  memory it doesn't own (hooks at the instructions): the scroll port's pixels zeroed after `malloc`, and a list row
  above the first line skipped.
  - **Left out:** the crashes the port guards (`gui_box_guards` below); a combo box closed with nothing selected;
    the debugger's print on a pane 10 high or less; a chat line from a player with no `MPlayer` (the original reads
    the session unchecked: chat only comes in a network game) or taller than its window; a camera window closed
    while it holds panes.
- **`gui_box_guards`** (`tests/test_gui.cpp`, in `mcgtests`, run under the address sanitizer too): each of the boxes'
  guards made to happen, on a small font made in memory: the list's rows above its first line (with text planted
  there), its negative indexes, a help tip of 70 characters, a holder retiled with no active pane, a scroll tab with
  no box, `Print(null)` with two bytes left, a chat Enter with no window, a chat line taller than its window and one
  of 3000 characters, and a scroll port's pixels before it is drawn.
- **`diff_logistics_panes`** (`tests/differential/test_logistics_panes.py`, about 10 seconds; seed 74, 30 rounds by
  default): one to three scroll panes and up to two `lObject`s on both sides, with the logistics heap and
  `globalLogPtr` stood in for, ART.FST's bar pictures and made-up content pictures. Children (plain objects and
  `lObject`s) go into the panes and objects. 120 calls a round: the mouse on the bar (arrows pressed and let go on
  and off it, the thumb dragged, pages), the repeat's timer, every other event, and every call the game makes
  (`setScrollPos`, `setSliderPos`, `setDisplayPort` with each argument, `setChildren`, `eraseSlider`,
  `setUpSlider`, `FillBox`, `setBackground`, `addChild`, moves, sizes, drawing, showing, deletes). After each, every
  object, its ports' pixels and the logistics heap byte for byte. The original's blocks are kept as they were made
  and put back when it frees them, so a block reused later starts the same on both sides. Seeds 1 to 3 by hand too.
  - **Left out:** what crashes or overruns in the original and is guarded here (`gui_logistics_guards` below): an
    `lObject` given a port being drawn, displayed or on the screen; panes under 40 high or resized taller than their
    bar; pane events with no parent; a first child 0 high; `setUpSlider` with no content; a missing picture.
- **`gui_logistics_guards`** (`tests/test_gui.cpp`, in `mcgtests`, run under the address sanitizer too): each of
  those guards made to happen, with 16 bytes each side of the bar's pixels and its clean copy checked untouched: a
  pane 10 high (its thumb below the bar), one resized from 60 to 120, a first child 0 high, the heap full, short and
  header-only pictures, a 300-character name, a zero-high bar tile, an `lObject` given a port. The heap is walked
  after, with only the kept quirk's leaked file left in use.
- **`diff_ticker`** (`tests/differential/test_ticker.py`, about 75 seconds; seed 82, 30 rounds by default):
  `diff_logistics_panes`'s heaps, `globalLogPtr` and pictures, with `medWhiteFont` (white10.fnt). Each round makes one
  or two tickers as `Logistics::init` does (a port given, or none), gives each a font, a background (the game's, a
  picture or another size; or none) and a port to draw into, then 120 random calls: text (none, empty, the same, short,
  wider than the strip, 254 characters and more, any bytes), runs of up to 500 scroll timer events (round past the
  end), other timers and events, the timer manager's callback, the strip's place and width, new ports, backgrounds and
  fonts, drawing, moves and showing. After each: every object, the ticker's text (all 256 bytes), fields and ports,
  `globalLogPtr`'s ticker, the timers, the pixels of each of its ports and of the port it draws into, and every 8 calls
  the heaps. Seeds 1 to 3 by hand too.
  - **Left out:** what the port guards (`gui_ticker_guards` below), and a strip 0 wide or less.
- **`gui_ticker_guards`** (`tests/test_gui.cpp`, in `mcgtests`, run under the address sanitizer too): text and events
  with no port to draw into, with no font, and with the logistics heap full from the ticker's `init` on and with room
  for a text port's window but not its pixels; the ticker deleted clears `logisticsTicker`, and the heap is all given
  back.
- **`diff_shell_palettes`** (`tests/differential/test_shell_palettes.py`, about 100 seconds; seed 75, 300 calls by
  default): the shell's palette helpers on both sides with the heaps, the paths and the files the same: TGA files
  (the first one huge) through `activatePaletteFromTGA` and `GetPaletteFromArt`, GIFs, 6- and 8-bit colors, DIB
  sections of random sizes with and without a header, and command lines with random numbers. After each: the
  result, `GeneralMsg`'s text, the palette held for the next frame, the see-through tables, what GDI's stand-ins were
  given, and `guiHeap` and `systemHeap` byte for byte (a free block's contents past its header left out: the original
  reads `AlphaPal.ini` through a block it frees). **Left out:** what the port guards (`gui_shell_leftover_guards`),
  and a negative word number (counted round 2^32 on both sides, too long for the emulator).
- **`diff_scroll_screen`** (`tests/differential/test_scroll_screen.py`, about 10 seconds; seed 75, 3000 steps):
  ScrollScreen on `drawing.py`'s camera over two real maps (Achilles and m0506), with the interface's directions,
  speeds and wait, the scroll box, the turn, the cursor (inside, on and past each edge), the clock and `scrollWait`
  random each step, and no holder or no camera at times. After each: `scrollWait`, the tactical map's scrolls, the
  camera and the view window's point, bit for bit. **Left out:** a camera with no view window.
- **`gui_shell_leftover_guards`** (`tests/test_gui.cpp`, in `mcgtests`, run under the address sanitizer too): a TGA
  of 0x20 bytes, the heap full at each block, 300-character names, a GIF of 2 colors and ScrollScreen with no view
  window, with what the original would have written checked.
- **`diff_startup_window`** (`tests/differential/test_startup_window.py`, about 20 seconds; seed 69, 6 runs by
  default): the start-up animation on both sides on a 640 by 480 screen, with `diff_widget_boxes`'s fonts (the line
  font) and `art.pak`, and the real `SoundSystem` on both (`sound.py`'s DirectSound stand-in, 0x22 made-up bites).
  Each run seeds `rand` alike, makes the window (the whole screen, or smaller somewhere on it), reads its tables
  (compared byte for byte) and shows it 208 displays, through the script and on into the static: the sounds ended
  most displays, sometimes the sound system taken away, the step set back or on, `doStatic` and `endStatic` by
  themselves, hidden and shown. After each call the object, `satPos`, `noiseSample`, the line font's size, the
  screen's pixels, the SoundSystem's fields and channels and every DirectSound call; both heaps every 16 displays
  and after its destroy.
  - **Left out:** what the port guards (`gui_startup_guards` below).
- **`gui_startup_guards`** (`tests/test_gui.cpp`, in `mcgtests`, run under the address sanitizer too): the window
  displayed and destroyed with no `setup` and no screen window, and the static on a window bigger than the screen.
- **`mcg_shows_a_scroll_pane`** (`tests/test_window.cpp`): a scroll pane on the debug start's screen with content 400
  high in color bands. With SDL's mouse the thumb is dragged down 34 rows (the scroll at 50%), then the bar under it
  clicked (a page, the scroll at its largest, 75%). The screenshot's pane matches the content's last 100 rows and the
  bar's pixels exactly, the thumb at the bottom.
- **`mcg_shows_the_interface_boxes`** (`tests/test_window.cpp`): a text box, a list and a scroll text box on the
  debug start's screen. With SDL's mouse and keys, the text box clicked takes the keys and "Hi" typed goes in; the
  list's second line clicked is selected. The screenshot shows the text, the selected row filled and the printed
  lines.
- **`mcg_shows_the_interface_widgets`** (`tests/test_window.cpp`): a scroll bar, a title window and a picture button
  on the debug start's screen. The tab dragged with SDL's mouse: the cursor goes to its middle, the tab takes the
  mouse, the bar's place follows (63), the mouse is let go; the screenshot shows each widget where it is.
- **`gui_object_guards`, `gui_timer_guards`** (`tests/test_gui.cpp`, in `mcgtests`, run under the address sanitizer
  too): each guard's case made to happen. The writes the original made inside `guiHeap`'s arena (which the sanitizer
  doesn't see into) are checked byte by byte.
- **`mcg_loads_the_interface_fonts_and_shows_a_window`** (`tests/test_window.cpp`): the 26 fonts in their places
  and freed, and the debug start's window with text in each font (`shell.md`).
- `diff_input` (`input.md`) sends its events to real `aObject`s.
