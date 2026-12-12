# Running the game

## The default: headless

Runs for tests and checks open no window and play no sound. Give SDL its dummy drivers and the game its own scratch write
folder (never your real one):

    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy build/mcg --game game/install --write-dir /path/to/scratch

`--frames N` ends the run by itself after N steps of 1/30 s; `--screenshot-frame N` and `--script FILE` take screenshots
(`mcg --help`). The screenshots are the screen's pixels, so a headless run is enough for most checks.

## When a real window is needed: bgrun

A plain start of `mcg` opens fullscreen with sound, as the original does, and takes the screen's focus. Never do that on a
dev machine. When pixels from a real window are needed, run it through [bgrun](https://github.com/telltaleatheist/bgrun)
(MIT, a test-only tool, never shipped): a real window that stays in the background, never frontmost, never fullscreen,
silent, with screenshots while covered. On macOS it runs the program from a background-app wrapper with an injected shim; on
Windows, on a private desktop.

Clone bgrun beside this checkout (`../bgrun`, then `make` on macOS) or set `BGRUN` to its launcher or folder. Nothing of it is
in this repo.

    tools/run_visible.sh [bgrun options] -- [mcg options]        # macOS, Linux
    tools\run_visible.cmd [bgrun options] -- [mcg options]       # Windows

The script adds `--game` and `--write-dir` itself: `MCG_GAME` names the game folder (default `game/install`), `MCG_WRITE_DIR` the
scratch folder (default: a new one in the temp folder), `MCG` the program (default `build/mcg`). Without `--frames`, a plain
start runs on until bgrun's `--timeout` stops it (exit code 124):

    tools/run_visible.sh --timeout 20 --shot-at 10 --out /path/to/shots --

bgrun logs the frontmost app before, on each change and after the run, and whether an audio output was started
(`bgrun.log` in `--out`). A run whose front changed or whose audio started is a failure of the harness, not a result: stop and
say so. Keys cannot reach a bgrun window; for scripted clicks use `--script` (headless or not).
