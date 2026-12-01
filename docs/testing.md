# Tests

Two test programs, neither needing game files:

- `build/mcgtests`: the game library (plain C++, no SDL).
- `build/mcgsdltests`: the SDL3 front end, on SDL's dummy video and audio drivers (no window on screen, no sound).

`ctest --test-dir build` runs both, plus the program itself as a player would start it (`mcg --frames 3`, which
opens its window, draws three frames and quits, and `mcg --version`). `MCG_TEST=a,b` runs only the tests whose names
contain one of those; `MCG_SKIP=c` leaves some out. Tests write only under `build/test-tmp/<process id>/`
(`MCG_TEST_TMP`), removed at exit, never in the player's folders.

Each test prints `ok   <name>` or `FAIL <name>`, then a count. A test is a `TEST(name) { ... EXPECT(...); }` in a
`tests/test_*.cpp` file (`tests/check.h`), added to its program's list in `CMakeLists.txt`.

## Every new test gets a break

A new test is shown to catch its bug before it is trusted: break the code it checks on purpose, see the test fail,
then restore the code from a copy saved before the break (never `git checkout` on uncommitted work), touch what was
restored, rebuild, and see it pass. The ledger's fingerprint coming back to its value from before the break shows the
restore was exact.

## The test ledger

A test that passed is not run again on the same code. Every run goes through the ledger:

```
python3 -I tools/test_ledger.py run build/mcgtests --tests a,b
SDL_VIDEO_DRIVER=dummy python3 -I tools/test_ledger.py run build/mcgsdltests --tests c --programs mcg
python3 -I tools/test_ledger.py status build/mcgtests
python3 -I tools/test_ledger.py selftest
```

It builds nothing. It fingerprints the code the test program (and each program it starts, `--programs`) is made
from: every source, header and library Ninja lists for it, the files CMake writes while configuring, the build
commands without the version define, and the compiler's version. The data the tests read is in it too (every file
under `assets/` once there is one, and each `--data` path), and so is every script under `tools/` and the setup kit's
`tools/` (the ledger itself left out). The player's copy (`game/`) is not.

`run` skips each requested test whose last result on this fingerprint is a pass, runs the rest in one process
(through `MCG_TEST`, under `tests/differential/run_capped.py`'s memory and time caps), and adds a line for each
`ok` or `FAIL`. Without `--tests` it covers the whole program, which needs `--reason "why all of it"`; so does a run
it estimates at 30 minutes or more. `--force` runs passed tests again and needs a `--reason`; its lines are marked
forced.

The ledger is the file `$MCG_TEST_LEDGER` names, else `test-ledger.jsonl` in the build folder. Point
`MCG_TEST_LEDGER` at one file shared by every checkout and worktree on the machine, so a test passed in one is not
run again in another. It reads Ninja builds only (`cmake -S . -B build -G Ninja`).

The ledger is the MechWarrior 3 rebuild's, with this project's names.

## Differential tests

Ported functions are checked against the original x86 code running in an emulator (Unicorn), through a probe library,
on the same inputs; floats within a tolerance. The harness comes with the first ported functions
(`tests/differential/`).
