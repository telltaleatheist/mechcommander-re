# Release notes for 1.1.2

(Drafted from CHANGELOG.md for the GitHub release; the lead reviews before anything is published.)

**MechCommander Gold Rebuild 1.1.2**

This release fixes faults that players reported. Thank you for the reports, and special thanks to **cider7126**, who sent
three of the fixes: the missions' clock, the unit pictures and damage diagrams in purchasing and the Ready Area, and the
VEHICLE PAYLOAD heading.

**Some missions are harder now.** Attacks, reinforcements and alarms that a mission sets for a certain time never came
in 26 of the 44 campaign missions, because the mission always read its clock as zero. Now they come, as in the original.

Fixed:

- On Linux and the Steam Deck, missions start and end again; the game stopped with "buffer overflow detected".
- Timed attacks, reinforcements and alarms come when they should.
- Time limits count again in the eight missions that have them: operation 2 mission 4, operation 5 missions 2, 5, 6 and
  7, and the expansion's operation 2 missions 1 and 3 and operation 3 mission 3.
- Pauses set by a mission's script, such as the last moments before it ends, last as long as they should.
- Unit pictures and damage diagrams show in purchasing, the Ready Area and the DATA page during a mission.
- The markers for a unit's waiting orders show on the map.
- In widescreen, VEHICLE PAYLOAD shows once in the briefing, and the dark gap beside the names in purchasing is gone.

Also new:

- Setting the game up again no longer deletes files you added to its folder or changed there. An added file stays where
  it was; a game file you changed goes to a folder named `kept files` there, and the setup says so. On the Mac, an
  update does the same with files you put inside the game's app.
- On Windows, uninstalling keeps files you added to the game's folder, and an update that is stopped part way leaves the
  earlier version working.
- In the setup and its menu, A accepts and B goes back as printed on your controller, on Nintendo's as on the others.
- A letter the setup's own font lacks, in a folder's name for example, is drawn from one of your system's fonts.

Downloads: `MCG-Rebuild-v1.1.2-setup.exe` and `-win64.zip` (Windows), `-mac.dmg` (macOS, Intel and Apple silicon,
signed and notarized), `-x86_64.AppImage` and `-linux-x86_64.tar.gz` (Linux), each with a `.sha256`.

It needs your own copy of the game; I include none of its files. Report problems on the issues page.
