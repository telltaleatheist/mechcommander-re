#!/bin/sh
# Runs mcg in a real window that stays in the background, through bgrun (docs/running.md).
#   tools/run_visible.sh [bgrun options] -- [mcg options]
# BGRUN names the bgrun launcher (a file or its folder); without it, ../bgrun beside this checkout is used.
# MCG names the program (default build/mcg), MCG_GAME the game folder (default game/install),
# MCG_WRITE_DIR the folder the game writes to (default: a new one under the temp folder).
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
bgrun=${BGRUN:-$here/../bgrun}
[ -d "$bgrun" ] && bgrun=$bgrun/bgrun
if [ ! -f "$bgrun" ]; then
  echo "run_visible: bgrun not found: set BGRUN to its launcher or folder, or clone it beside this checkout" >&2
  exit 2
fi
mcg=${MCG:-$here/build/mcg}
game=${MCG_GAME:-$here/game/install}
write=${MCG_WRITE_DIR:-$(mktemp -d "${TMPDIR:-/tmp}/mcg-visible.XXXXXX")}
opts=
while [ $# -gt 0 ]; do
  if [ "$1" = "--" ]; then shift; break; fi
  opts="$opts $1"
  shift
done
# shellcheck disable=SC2086
exec python3 "$bgrun" $opts -- "$mcg" --game "$game" --write-dir "$write" "$@"
