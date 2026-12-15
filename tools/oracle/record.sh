#!/bin/bash
# Opens Dolphin (with its window) on the game, using the same private settings folder and
# settings as tools/oracle/dolphin.py, so a movie recorded here plays back identically there.
#
# To record: Movie > Start Recording, play, then Movie > Stop Recording and save the .dtm
# into local/movies/. Leave "Read-Only Mode" alone. Your normal Dolphin settings are not
# touched: this uses local/dolphin-user.
#
# Usage: tools/oracle/record.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
# One path per line: the image path contains spaces.
{ IFS= read -r APP; IFS= read -r IMAGE; } < <(python3 - "$ROOT" <<'PY'
import sys, tomllib
p = tomllib.load(open(f"{sys.argv[1]}/local/paths.toml", "rb"))
print(p.get("dolphin", {}).get("app", "/Applications/Dolphin.app"))
print(p["gamecube"]["image"])
PY
)
mkdir -p "$ROOT/local/movies" "$ROOT/local/dolphin-user"
exec "$APP/Contents/MacOS/Dolphin" --user "$ROOT/local/dolphin-user" --exec "$IMAGE" \
  --config Dolphin.Core.CPUCore=4 \
  --config Dolphin.Core.CPUThread=False \
  --config Dolphin.Core.SkipIPL=True \
  --config Dolphin.Core.EnableCustomRTC=True \
  --config Dolphin.Core.CustomRTCValue=946684800 \
  --config Dolphin.Interface.DebugModeEnabled=True
