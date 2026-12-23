# Release notes for 1.1.1

(Drafted from CHANGELOG.md for the GitHub release; the lead reviews before anything is published.)

**MechCommander Gold Rebuild 1.1.1**

The mouse wheel now scrolls the list under the pointer: the store, the mech bay, the briefing's text and deployment
list, the saved games, the chat and the multiplayer lists. The original never read the wheel. It does nothing in a
mission. To turn it off, open the setup menu (Shift+Alt+F1, or Cmd+Shift+F1 on the Mac) and set MOUSE WHEEL to OFF on
the DISPLAY page, or set `mouse_wheel = 0` in `mcg.cfg`.

You can change the settings without starting the game: `mcg --setup --configure` opens them in a window of their own
(screen shape, mouse wheel, and full screen or window once the game is set up).

On the Mac, a copy of the game in your Downloads folder is found and set up when the game starts with none set up yet,
as on Windows and Linux. It knows the disc's image (`.nrg`), or the zip holding it, by its name or size. macOS may ask
you to let it look there.

Fixed:

- A pilot dropped on the mech lab with the right button always went to the first mech in the list. The pilot now goes to
  the selected mech, as in the original.
- The weapons' tonnage bar in the mech lab stopped just short when full. It now fills to its end.
- Pointing at a pilot whose rank has no name could draw stray characters.

Downloads: `MCG-Rebuild-v1.1.1-setup.exe` and `-win64.zip` (Windows), `-mac.dmg` (macOS, Intel and Apple silicon,
signed and notarized), `-x86_64.AppImage` and `-linux-x86_64.tar.gz` (Linux), each with a `.sha256`.

It needs your own copy of the game; I include none of its files. Report problems on the issues page.
