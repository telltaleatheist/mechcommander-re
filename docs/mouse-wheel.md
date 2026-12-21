# The mouse wheel (an upgrade, MC1-448)

The original never reads the mouse wheel: its lists scroll only by their arrows, the bar beside them and the thumb.
With this upgrade, turning the wheel over a list scrolls it as its arrows do, one arrow press a notch. It is on by
default. `mouse_wheel = 0` in `mcg.cfg` (in the player's folder) turns it off, and `1` turns it back on. The setup
menu's DISPLAY page has the same switch (MOUSE WHEEL: SCROLLS LISTS or OFF, docs/setup-menu.md), which takes effect at
once. RESET SETTINGS turns it back on.

## Where the wheel goes

- **SDL's wheel event** (`SDL_EVENT_MOUSE_WHEEL`, `translate` in `src/frontend/sdl/display_sdl.cpp`) adds its vertical
  amount to a running total, `upgrades::wheel::add`. A wheel event beside the 640 columns (the widescreen margins) is
  dropped, as a click there is.
- **The total becomes whole notches.** A mouse wheel gives 1 a notch; a trackpad gives fractions, which add up until
  they make one. A positive amount is a turn away from the player, which scrolls up.
- **The amount is taken as the system reports it.** SDL's `direction` says when the system has flipped the values
  (macOS's natural scrolling, a flipped-wheel setting). Undoing the flip would turn the player's own setting around, so
  the flag is read past. The lists then scroll the way every other program on that system does.
- **`CheckMouse` delivers it** (0x006127e0, `src/gui/events.cpp`). After the original's clicks and moves, it calls
  `upgrades::wheel::deliver`, which takes the whole notches and finds the object at the game's pointer
  (`mouse.AG_mouseX/Y`, where clicks go, through `findObject`). It goes up through the object's parents to the first
  list, then scrolls that list.
- **The wheel does nothing in three cases:** while an object holds the mouse (a drag, a held arrow), when the pointer
  is outside the modal object (the same test `handleEvent` makes for a click), and when the setting is off.

## The lists it reaches

- **`ScrollPane`** (`src/gui/scrlpane.cpp`) is the store's lists (`logpur.cpp`), the mech bay's (`logrep.cpp` and the
  repair blocks' lists, `mrblock.cpp`), the briefing's mission text and deployment list (`logbri.cpp`), the saved
  games' list (`FileScrollPane`) and the chat (`loggen.cpp`).
  - Each notch is a press and release of the pane's own up or down arrow, through its own `handleEvent`
    (0x00728140). The step is the arrow's: to the next row's edge, or a font's height when the pane has no rows.
  - The pressed and released arrow pictures are drawn, and the ends are clamped by `setScrollPos`, as a click does.
  - The arrows play no sound, so the wheel plays none either.
- **`lScrollTextObject`** (`src/logistics/loggen.cpp`) is the multiplayer lists: the games, the players and the
  session's description. Each notch is `ReceiveClick(-1 or 1)` (0x006e6f70), one line of the box's font, clamped at
  the ends.
  - In the original nothing calls `ReceiveClick` on these lists; their tab is their only scroll. The wheel uses the
    step the original wrote for them.

## What it leaves alone

- **The mission.** The briefing text and salvage boxes in a mission are `aScrollTextObject` (`src/Terrain/terrmap.cpp`),
  which the wheel doesn't look for. Over the map and the mission interface nothing is a list, so the wheel does
  nothing.
- **`aListBox` and `aScrollBar`** (`src/gui/alistbox.cpp`, `ascroll.cpp`). Only `aComboBox` makes them, and nothing in
  the game makes an `aComboBox` (`git grep` for the three names finds no user outside their own files), so the wheel
  has no case for them.
- **No original function changes** besides the one call at the end of `CheckMouse`. The setting off, or no wheel
  turned, leaves the game as it was.

## Checks

- `gui_mouse_wheel_steps_the_list_under_the_pointer` (mcgtests, `tests/test_gui.cpp`):
  - `mcg.cfg`'s line is saved and read;
  - fractions add up to notches;
  - a scroll text steps a line a notch, from itself or its tab, and holds at both ends;
  - nothing happens over an object with no list, over a pane with no port, or with no notch;
  - delivered at the pointer, it does nothing while an object holds the mouse, with the pointer outside the modal
    object, or with the pointer off the list.
- `sdl_mouse_wheel_scrolls_a_scroll_pane` (mcgsdltests, `tests/test_window.cpp`) runs the real loop. SDL wheel events over
  a pane of 20 rows of 20 pixels show:
  - a row a notch down and up;
  - two half notches make one;
  - the top and bottom hold;
  - nothing with the pointer off the pane, or with the setting off;
  - the arrow is released after each notch.
