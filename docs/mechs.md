# Mechs

`BattleMech` (`src/Object/mech.h`) is the mechs' own class, class 2. Only what the pilots' orders reach is ported so
far (MC1-108); the rest is the mechs' story.

- Tail fields past a mover's 0x8a0 bytes: +0x8a8 the legs' status (0 sound, 2 one leg gone, 3 both gone), +0x8a9 the
  torso's (1 when its location is hurt but not destroyed), +0x940 set when a mech was left whole for salvage.
- **`calcLegStatus`** (`0x006785b0`) works the legs' status out from body locations 6 and 7: both destroyed is 3 (the
  pilot's alarm 6 goes off, 0x42), one is 2 (the pilot radios 0x1e; with the right leg gone it is said once, not again while the status stays 2, but
  with only the left leg gone it is said on every call), neither 0. FIX (A): no pilot, no radio message (the
  alarm's pilot test is the original's).
- **`calcTorsoStatus`** (`0x00678630`): 1 when location 1's state is 1.
- **`isCaptureable`** (`0x00682a80`, slot 0x120): left whole for salvage (+0x940), on the home team's side and not
  destroyed. FIX (A): no home team, no capture.

Checked against the original in `tests/differential/test_refit_direct.py` (the two statuses, the slot) and
`test_refit.py` (the slot in the capture order).
