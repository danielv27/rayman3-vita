#!/bin/bash
# Deploy the Vita builds (vita/CMakeLists.txt) to the Vita over Wi-Fi, through the
# vitacompanion plugin: FTP on port 1337, commands on port 1338. The Vita's IP comes from
# local/paths.toml ([vita] ip).
#
# Usage: tools/vita/deploy.sh ping                         check that vitacompanion answers
#        tools/vita/deploy.sh install smoke|bench|player   upload and install (first time)
#        tools/vita/deploy.sh update  smoke|bench|player   replace eboot.bin and launch
#        tools/vita/deploy.sh fetch-bench                  download the benchmark results
#        tools/vita/deploy.sh fetch-player [TRIES]         wait for the frame player (3 s a try,
#                                                          default 60), then download its results
#
# "install bench" also uploads your main.dol to ux0:data/rayman3/ (the benchmark reads it).
# "install player" and "update player" also upload the frame files in local/frames/ to
# ux0:data/rayman3/frames/ (recorded with build/rayman3 --record-frame; 25 MB each).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
IP=$(python3 -c "import tomllib;print(tomllib.load(open('$ROOT/local/paths.toml','rb')).get('vita',{}).get('ip',''))")
[ -n "$IP" ] || { echo "Set the Vita's IP in local/paths.toml ([vita] ip)."; exit 1; }
FTP="ftp://$IP:1337/"

command() { echo "$1" | nc -w 5 "$IP" 1338; }
# Default (multicwd) method: --ftp-create-dirs only creates folders when curl walks the path.
put() { curl -sS --ftp-create-dirs -T "$1" "$FTP$2"; }  # put LOCAL REMOTE

app() {
  case "$1" in
    smoke) TITLE=RMVT00001 ;;
    bench) TITLE=RMVT00002 ;;
    player) TITLE=RMVT00003 ;;
    *) echo "unknown app '$1' (smoke, bench or player)"; exit 1 ;;
  esac
  VPK="$ROOT/build-vita/r3_$1.vpk"
  [ -f "$VPK" ] || { echo "missing $VPK; build with vita/CMakeLists.txt first"; exit 1; }
}

frames() {  # upload frame files the Vita does not have yet (by name and size)
  local listing; listing=$(curl -sS "${FTP}ux0:/data/rayman3/frames/" 2>/dev/null || true)
  for f in "$ROOT"/local/frames/*.r3frame; do
    [ -f "$f" ] || continue
    local name size; name=$(basename "$f"); size=$(stat -f %z "$f")
    if echo "$listing" | grep -q " $size .* $name\$"; then echo "have $name"; else echo "uploading $name"; put "$f" "ux0:/data/rayman3/frames/$name"; fi
  done
}

case "${1:-}" in
  ping)
    command version ;;
  install)
    app "${2:-}"
    STAGE="$ROOT/build-vita/stage-$2"
    rm -rf "$STAGE" && mkdir -p "$STAGE" && unzip -q "$VPK" -d "$STAGE"
    (cd "$STAGE" && find . -type f | sed 's|^\./||') | while read -r f; do
      put "$STAGE/$f" "ux0:/data/$TITLE/$f"
    done
    command "promote ux0:data/$TITLE"
    if [ "$2" = bench ]; then put "$ROOT/local/work/disc/sys/main.dol" "ux0:/data/rayman3/main.dol"; fi
    if [ "$2" = player ]; then frames; curl -sS -Q "DELE ux0:/data/rayman3/player-done" "$FTP" >/dev/null 2>&1 || true; fi
    command "quit all" || true   # the Vita runs one app at a time; closing others avoids a prompt
    sleep 3                      # a launch sent while the old app is still closing is dropped
    command "launch $TITLE" ;;
  update)
    app "${2:-}"
    STAGE="$ROOT/build-vita/stage-$2"
    rm -rf "$STAGE" && mkdir -p "$STAGE" && unzip -q -o "$VPK" eboot.bin -d "$STAGE"
    command "quit all" || true
    put "$STAGE/eboot.bin" "ux0:/app/$TITLE/eboot.bin"
    if [ "$2" = player ]; then frames; curl -sS -Q "DELE ux0:/data/rayman3/player-done" "$FTP" >/dev/null 2>&1 || true; fi
    sleep 3
    command "launch $TITLE" ;;
  fetch-player)
    # Wait for the player's "done" marker by listing the folder, never by reading a file the
    # app may still hold open: that hangs vitacompanion's FTP server until the Vita restarts.
    mkdir -p "$ROOT/local/vita"
    for _ in $(seq 1 "${2:-60}"); do
      curl -sS --max-time 20 "${FTP}ux0:/data/rayman3/" 2>/dev/null | grep -q " player-done$" && break
      sleep 3
    done
    for f in player.txt player-log.txt; do
      curl -sS --max-time 30 "${FTP}ux0:/data/rayman3/$f" -o "$ROOT/local/vita/$f" && { echo "== $f"; cat "$ROOT/local/vita/$f"; }
    done ;;
  *)
    sed -n '2,12p' "$0"; exit 1 ;;
esac
