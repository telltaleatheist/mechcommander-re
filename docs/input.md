# Input: the keyboard, the mouse and the cursor

How the original reads the player's keyboard and mouse, turns them into the game's events and draws its own cursor,
and how the rebuild feeds it from SDL (MC1-39). The code: `src/gui/events.cpp` (the events, the cheats),
`src/gui/updisp.cpp` (the cursor, the mouse timer), `src/gui/asystem.cpp` (the aSystem's part),
`src/gui/winput.cpp` (Windows' side, FIX (A)) and `src/frontend/sdl/display_sdl.cpp` (SDL into it).

## Two roads in

The original takes input two ways:

- **Window messages** (keys, characters, timers, paint, its own messages from `0x1400` on): the message loop
  (`aSystem::run`) calls `TranslateMessage`, then `WndProc`. `WndProc` hands each message its own cases don't end
  to `translateMessage` (`0x00611860`), which makes an event and passes it to `handleEvent` (`0x00610fb0`).
- **The mouse is polled, not messaged.** `translateMessage` ignores `WM_MOUSEMOVE` and the button messages. Once a
  frame, the mouse tracker callback (an `aCallback` whose routine is `CheckMouse`, `0x006127e0`, added at the end of
  `aSystem::start`) reads the buttons with `GetAsyncKeyState` and the cursor's place (`AG_mouseX/Y`, set by the last
  `UpdateDisplay`), and sends the events itself. Double clicks are the exception: `WM_LBUTTONDBLCLK` and
  `WM_RBUTTONDBLCLK` come through `translateMessage`.

## The event

`aEvent` is 0x28 bytes:

| Offset | Field | What |
|---|---|---|
| +0x00 | type | below |
| +0x04 | object | who gets it (`handleEvent` sets it) |
| +0x08 | left, middle, right | the buttons, non-zero down |
| +0x0b | alt, ctrl, shift | the keys held, non-zero down |
| +0x0e | key | the virtual-key code, or the character |
| +0x10 | scanCode | the scan code and the extended bit (lParam's bits 16..24) |
| +0x14, +0x18 | x, y | the cursor |
| +0x1c, +0x20 | wParam, lParam | the message's; a text box's focus: 7 gained, 8 lost |
| +0x24 | | cleared, never read here |

`aEvent::clear` (`0x006158c0`) zeroes everything but wParam and lParam, which callers that don't set them pass on
from the stack (`CheckMouse`, `setText`, `releaseText`). The port starts each event from zero (FIX (A)).

| Type | Event | From |
|---|---|---|
| 1, 4 | left button down, up | `CheckMouse` |
| 3, 6 | right button down, up | `CheckMouse` |
| 7 | the mouse moved | `CheckMouse` |
| 8, 9 | key up, down | `WM_KEYUP`/`WM_SYSKEYUP`, `WM_KEYDOWN`/`WM_SYSKEYDOWN` |
| 10 | a character | `WM_CHAR` |
| 0xc | paint | `WM_PAINT` |
| 0x10, 0x11 | left, right double click | `WM_LBUTTONDBLCLK`, `WM_RBUTTONDBLCLK` |
| 0x13 | timer | `WM_TIMER` |
| 0x1e | a text box gained (wParam 7) or lost (8) the keys | `aSystem::setText`, `releaseText` |
| `0x1400` and up | the game's own messages, as their number | any message from `0x1400` |

## `translateMessage`

Only while the program is active (`applicationActive`). It always returns 0, so `WndProc` goes on with the message.

- **Key down:** only when the repeat count (lParam's low 16 bits) is 1. A held key's auto-repeats each carry 1, so
  they come through as more key downs. Ctrl and Shift from `GetKeyState`.
- **Key up:** always; Ctrl and Shift from `GetKeyState`.
- **A character:** with cheats on, it goes into the cheat ring first (below). **Quirk:** its Ctrl and Shift are the
  character's own bits 8 and 4 (as a mouse message's MK_CONTROL and MK_SHIFT), so Backspace (8) and Tab (9) "have
  Ctrl", `d` (0x64) "has Shift" and `l` (0x6c) both.
- **Every message:** left, middle and right from wParam's bits 1, 0x10 and 2, keys too (a key's code has them by
  chance: `A` (0x41) arrives "with the left button down"). Alt from `GetKeyState(VK_MENU)`. The cursor from
  `GetMessageCursorLoc` (`0x00616140`: `GetMessagePos`, 16 bits each, signed, into the window's coordinates).

## `handleEvent`

Nothing happens before `screenWindow` exists. Then:

1. A timer or one of the game's messages (`0x1400` to `0x2400`) goes to the interface (`InterfaceObject::
   handleEvent`), and only with a scenario past turn 0. Nothing else gets it.
2. Otherwise the target is, in this order:
   - the text box (`setText`), for keys and characters;
   - the object that grabbed the mouse (`grab`);
   - the mission results screen while it takes the events: Escape's character goes to it, everything else to its
     child under the cursor (`findObject`);
   - else, after the shell's keys (below), the object under the cursor in `screenWindow`.
3. Key downs and ups also go to the interface when no text box has the keys, there is a scenario past turn 0 and
   the results screen isn't up.
4. A modal object (`setModalObject`) takes only events whose target is it or inside it (by the parents' chain),
   unless an object has grabbed the mouse.
5. A button down outside the text box takes the keys from it (`releaseText`). A move onto another object tells the
   old one the cursor left and the new one it came (and makes it the current object), unless the mouse is grabbed.
6. The target gets the event, with the event's object set to it.

**The original's null pointers (FIX (A)):** with the results screen's flag set and no mission, it reads the results
screen through a null mission; Enter, Ctrl+Alt+Q and Ctrl+Alt+W write the mission's end through it with a scenario
but no mission. Both crashed; the port skips them.

## The keys

On a key down outside a text box, a grab and the results screen, before the object under the cursor gets it.
"Cheats" means the cheats are on (below); Ctrl and Alt marked "now" are read with `GetAsyncKeyState` at that moment,
the others are the event's.

| Key | Needs | Does |
|---|---|---|
| any | the feature screen up | marks it done (`featureScreenDone`) |
| Enter | a scenario, paused or a network question pending, no Ctrl or Alt | ends the mission (the pause's quit); in a network game the result is 3; unpauses |
| Pause | a scenario past turn 0, not a network game | pause on and off |
| Alt+Pause | | "User Break": the error report and a break into the debugger |
| Escape | a scenario with no static, the results screen not up, past its opening turns | pause on and off; a network game asks the others instead |
| Ctrl+Alt+D (now) | cheats, a scenario, not a network game | `disableHomeTeamTargets` |
| Ctrl+Alt+G (now) | cheats, a scenario, not a network game | the gates forced shut, then as K |
| Ctrl+Alt+K (now) | cheats, a scenario, not a network game | `killHomeTeamTargets` |
| Ctrl+L (now) | cheats, a scenario | the terrain grid on and off |
| Ctrl+Alt+P (now) | | the profile display: off, 1, 2, off |
| Ctrl+Alt+Q | cheats, a scenario, not a network game | the mission ends |
| Ctrl+Alt+S (now) | | the frame rate locked (on and off) |
| Ctrl+Alt+V (now) | cheats | a box with "Release Version: " and the version string (string 0x282), grabbing the mouse |
| Ctrl+Alt+W | cheats, a scenario, not a network game | the mission won (result 5), the static off |
| Ctrl+Z (now) | no movie | the next gamma level |
| F12 | | queued orders on and off (`QueuePlayerOrders`) |
| any other | | kept as the last key (`keySetting`) |

## The cheats

**Switched on** (`cheatsOn`, `Mission::init` `0x00729b90`) when the game was started on a mission from the command
line (`-mission N`, `+ N`), or when a file named `ixtlriimceourl` is in the game's folder.

While on, every character typed goes into a ring of the last 128 (`CheatKey`, `CheatPointer`), and after each one
`Cheat` (`0x006117c0`) checks each code against the ring's end, in any case. A match beeps (`MessageBeep`).
The codes are stored with each letter plus 0x32, so they don't show in the exe's strings.

| Code | Needs | Does |
|---|---|---|
| `framegraph` | | the frame-rate graph on and off |
| `lorrie` | a mission past turn 0, not a network game | heals every unit (`HealAll`) |
| `deadeye` | as above | every live unit on the bar gets gunnery 120 (`DeadEye`) |
| `osmiu` | as above | your units can't be hit, on and off (`CantTouchThis`) |
| `glennrocksthehouse` | as above | salvage can't be destroyed, on and off (`CantBlowSalvage`) |
| `mineeyeshaveseentheglory` | as above | the whole map revealed (`RevealAll`) |
| `lordbunny` | as above | `BunnyStrikesOn`, on and off |
| `duh` | as above | `Duh`, on and off |

Betty (the computer's voice) answers each one: sample 0x16 for `lordbunny`, 0x1c for the others. `HealAll` and `DeadEye` are
ported (MC1-215, `docs/iface.md`). What `BunnyStrikesOn` and `Duh` change in play is found with the game's code
(step 5). Until then those are hooks.

## The cursor

- **The shapes:** `aSystem::start` reads `cursors.pak` (the sprites folder's, else the CD's) into `cursorShapes`,
  up to 127 shapes, one a packet ("Cannot find cursors.pak file", "Too Many cursor Shapes", "no RAM for cursors").
  It hides Windows' cursor (`ShowCursor(0)`): the game draws its own.
- **Which one:** `SetCurrentCursor(type)` (`0x00615690`) sets the shape (+0xb08) and resets the animation. Types
  0xf, 0x10 and 0x11 are the interface's own, from its cursor base (+0xf, +0x2f, +0x4f); 0x12 shows shape 1.
  `showCursor(0)` (`0x00615730`) hides it (shape -1, and `SetCurrentCursor` does nothing until `showCursor(1)`
  shows the arrow again). `start` ends with the arrow chosen, then hidden: the game's first screen shows it.
- **In each frame:** `UpdateDisplay` and `blankScreen` read the cursor's place (`GetCursorPos`, into the window),
  keep it inside the right and bottom edges, save what the shape will cover (`SaveMouseBackBuffer`, `0x0061df00`,
  into the 64 KB `MouseBuffer`) and draw the shape's frame 0 into the frame before it goes up. The frame keeps it:
  the game draws its whole screen again next frame. The screenshot is taken before, so it never has the cursor.
- **Full screen, between frames:** `MouseTimer` (`0x0061ee80`) runs 20 times a second on its own thread
  (`timeSetEvent`), under `MouseCritSec`. When the cursor moved or changed it puts back what the old one covered
  (`EraseMouse`) and draws the new one straight on the primary surface (`DrawMouse`), so the cursor moves smoothly
  however slow the frames are. Cursor 0x12 animates a frame a tick. Hidden, it is erased. Nothing in a window, at
  other than 8 bits, or under a movie on the whole screen. Every 11th tick it also refills the streaming sound
  channels (under `SoundCritSec`; the sound's story).
- `EraseMouseInBuffer` (`0x0061f080`) is never called by the game; the debug start uses it to take its cursor's
  trail off a picture that isn't redrawn.

**The port (FIX (A)):**

- The primary surface is a buffer of our own (`shell.primaryPointer`, full screen only): each frame is copied onto
  it and shown, and `MouseTimer` draws on it. Its changes are shown from the main thread (`display.showPrimaryLater`,
  SDL's `SDL_RunOnMainThread`), since SDL draws only there.
- DirectDraw gave two back buffers or fell back to fewer; the port takes the first answer, two.
- `timeSetEvent` is a thread of our own ticking every 50 ms; `MouseTimerKill` stops and joins it.
- A cursor box of no width or height, or larger than `MouseBuffer`, copies nothing (the original's loops would run
  on). A cursor's box never comes near 64 KB.
- `aSystem::SetCurrentCursor` (0x00615690): The cursor shown. 0xf, 0x10 and 0x11 are the interface's own (their shapes from its cursor base: +0xf, +0x2f, +0x4f), 0x12 shows shape 1. Nothing while the cursor is hidden (showCursor).
- `aSystem::showCursor` (0x00615730): Hidden (no shape, SetCurrentCursor held off) or shown again as the arrow (0).
- `aSystem::grab` (0x00614910): The object gets every mouse event until release; the window keeps the mouse (SetCapture).

## Windows' side, and SDL into it (FIX (A))

`winput` (`src/gui/winput.h`) keeps what Windows kept for the game, fed by the front end:

- **The queue:** `PostMessage`/`PeekMessage`, each message with the cursor's place when posted (`GetMessagePos`).
  One `WM_MOUSEMOVE` waits at a time, at the latest place, as Windows does.
- **Keys:** `WM_KEYDOWN`/`WM_KEYUP`, with lParam's repeat count 1, scan code, extended bit, Alt's context bit, the
  previous state and the up bit. `WM_SYSKEYDOWN`/`WM_SYSKEYUP` for Alt itself, F10, and keys with Alt held (not
  with Ctrl too).
- **Characters:** the keyboard layout's text (SDL's text input), one `WM_CHAR` for each character code page 1252
  has, none while Ctrl or Alt is held. `TranslateMessage`'s own: Backspace 8 (Ctrl: 0x7f), Tab 9, Enter 13 (Ctrl:
  10), Escape 27, Ctrl with a letter 1 to 26, and `WM_SYSCHAR` for Alt with a letter or digit.
- **State:** `GetKeyState` (down, and the toggle of each press), `GetAsyncKeyState` (down, and pressed since the
  last call: a click shorter than a frame still counts), `GetCursorPos`, `SetCapture`, `ShowCursor`'s count.
- One coordinate space: the game's screen pixels. SDL's window coordinates are mapped onto the screen as it is
  scaled into the window (`SDL_RenderCoordinatesFromWindow`), so `MapWindowPoints` and the window's offset drop out.

### The key and mouse mapping

SDL's scan codes (the key's place, as on a US board) give Windows' virtual-key code and set-1 scan code
(`sdlfe::windowsKey`):

| Keys | Virtual key | Scan code | Extended |
|---|---|---|---|
| A to Z | `'A'`..`'Z'` | their places (A 0x1e, Q 0x10, Z 0x2c, …) | |
| 1 to 9, 0 | `'1'`..`'9'`, `'0'` | 0x02..0x0a, 0x0b | |
| F1 to F10, F11, F12 | 0x70..0x79, 0x7a, 0x7b | 0x3b..0x44, 0x57, 0x58 | |
| Enter, Escape, Backspace, Tab, Space | 0x0d, 0x1b, 0x08, 0x09, 0x20 | 0x1c, 0x01, 0x0e, 0x0f, 0x39 | |
| `- = [ ] \ ; ' `` , . /` | 0xbd 0xbb 0xdb 0xdd 0xdc 0xba 0xde 0xc0 0xbc 0xbe 0xbf | 0x0c 0x0d 0x1a 0x1b 0x2b 0x27 0x28 0x29 0x33 0x34 0x35 | |
| Caps Lock, Scroll Lock, Pause | 0x14, 0x91, 0x13 | 0x3a, 0x46, 0x45 | |
| Insert, Home, Page Up, Delete, End, Page Down | 0x2d, 0x24, 0x21, 0x2e, 0x23, 0x22 | 0x52, 0x47, 0x49, 0x53, 0x4f, 0x51 | yes |
| the arrows (left, up, right, down) | 0x25..0x28 | 0x4b, 0x48, 0x4d, 0x50 | yes |
| Print Screen | 0x2c | 0x37 | yes |
| Num Lock, keypad / | 0x90, 0x6f | 0x45, 0x35 | yes |
| keypad * - + | 0x6a, 0x6d, 0x6b | 0x37, 0x4a, 0x4e | |
| keypad 0 to 9, keypad . | 0x60..0x69, 0x6e | 0x52, 0x4f 0x50 0x51 0x4b 0x4c 0x4d 0x47 0x48 0x49, 0x53 | |
| keypad Enter | 0x0d | 0x1c | yes |
| Ctrl, Shift, Alt (left) | 0x11, 0x10, 0x12 | 0x1d, 0x2a, 0x38 | |
| right Ctrl, right Shift, right Alt | 0x11, 0x10, 0x12 | 0x1d, 0x36, 0x38 | Ctrl and Alt |

Others (the Windows and menu keys, media keys) reach nothing, as they reached nothing the game read.

The mouse: SDL's left, right and middle buttons are Windows' (a second click within the double-click time is the
`DBLCLK` message, as the window class's `CS_DBLCLKS` gave); other buttons and the wheel reach nothing (the game
read no wheel). Alt+Enter stays the window and full-screen switch (`docs/shell.md`).

## Until step 5

- **The objects** are the real `aObject`s (`gui.md`): the shell calls their `findObject`, `handleEvent`, `enter`,
  `leave` and `bringToFront` (vtable +0x80; `setModalObject` brings the modal object to the front, with no check
  for none) directly, and walks their parents. The differential test's objects are `aObject`s that record each
  call.
- **The game's side:** the interface's events, the cheats' and keys' actions, Betty's voice, the cursor base and
  grab's tactical-map check are hooks (`eventHooks`); the scenario and mission are stand-ins with only the fields
  read here.
- **`makeMessageBox`** (the box `handleEvent` opens for some keys) stays a hook: it makes an `aButton`, which comes
  with the game's screens.
- **The debug start** puts one screen-sized object under `screenWindow`, so it is under every point, and with
  `--log-events` writes each event it gets to `events.log` in the write folder.

## Tests

- `tests/differential/test_input.py` (`diff_input`): `Cheat`, `translateMessage` (through `handleEvent` to the
  objects), `handleEvent`, `CheckMouse`, the aSystem's input calls, `SaveMouseBackBuffer` and `EraseMouseInBuffer`
  with the game's cursors, against the original.
- `tests/test_input.cpp`: `winput`'s messages and state, `MouseTimer` on the primary surface, its thread, the
  guards.
- `tests/test_window.cpp`: SDL's key mapping, and SDL's events in, the game's events and the cursor out.
