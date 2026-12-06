# Ground vehicles

`GroundVehicle` (`src/Object/gvehicl.h`) is the vehicles' own class, class 3. Only what the pilots' orders reach is
ported so far (MC1-108); the rest is the vehicles' story.

- Tail fields past a mover's 0x8a0 bytes: +0x8c4 (set for a captured vehicle), +0x8c8 whether it is a refit vehicle
  (its refit points are kept in its armor), +0x8cc 1 while it refits a unit, +0x8e8 whether it can carry elementals,
  +0x8ec the ten elementals it carries, +0x914 four seated pilots and +0x924 how many seats it has.
- **`isCaptureable`** (`0x0066a340`, slot 0x120): marked (+0x8c4) or with salvage, not yet captured and not destroyed.
- **`getRefitPoints`** (`0x0066a390`, slot 0x1b0): a refit vehicle's points, its fifth armor location's number; 0
  for another. FIX (A): no armor block, none.
- **`burnRefitPoints(points)`** (`0x0066a3b0`, slot 0x1b4): spends the points when it has that many (a NaN counts as
  enough: the x87's flags): 1, else 0 and nothing spent. FIX (A): no armor block, none spent.

The orders that use them are in `docs/pilots.md` ("Capture, refit and carrying"). Checked against the original in
`tests/differential/test_refit.py` and `test_refit_direct.py`.
