#!/bin/bash
# Reproduces the measurements in docs/decisions/0001-recompiler.md.
#
# Fetches the two runnable candidates at pinned commits into local/eval/ (gitignored),
# builds them, recompiles main.dol with each, compiles the output for macOS arm64 and
# runs the micro-benchmark. With --vita it also compiles everything with VitaSDK to
# measure ARMv7 code size (slow: about 8 minutes). gcrecomp's output needs
# `-include cmath` there: it uses sqrt/fabs without including the header.
#
# Needs: the disc extracted to local/work/disc (docs/BINARY.md), cmake, ninja, clang.
# Usage: tools/recomp-eval/run.sh [--vita]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
HERE="$ROOT/tools/recomp-eval"
E="$ROOT/local/eval"
DOL="$ROOT/local/work/disc/sys/main.dol"
DOLRECOMP_REV=02e27aca1c408cfcb2a4079a3a5b5ab3ae39d340
GCRECOMP_REV=67491ae
JOBS=8
[ -f "$DOL" ] || { echo "missing $DOL (extract the disc first)"; exit 1; }
mkdir -p "$E/src" "$E/build" "$E/out" "$E/obj" "$E/bench"

fetch() { # name url rev
  [ -d "$E/src/$1" ] || git clone -q "$2" "$E/src/$1"
  git -C "$E/src/$1" checkout -q "$3"
  git -C "$E/src/$1" submodule update -q --init --recursive
}
fetch DolRecomp https://github.com/ExpansionPak/DolRecomp.git "$DOLRECOMP_REV"
fetch gcrecomp  https://github.com/sp00nznet/gcrecomp.git   "$GCRECOMP_REV"

cmake -S "$E/src/DolRecomp" -B "$E/build/dolrecomp" -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$E/build/dolrecomp" >/dev/null
cmake -S "$E/src/gcrecomp" -B "$E/build/gcrecomp" -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DGCRECOMP_BUILD_RUNTIME=OFF -DGCRECOMP_BUILD_EXAMPLE=OFF >/dev/null
cmake --build "$E/build/gcrecomp" >/dev/null

cd "$E"
rm -rf out/dolrecomp out/gcrecomp && mkdir -p out/dolrecomp out/gcrecomp
build/dolrecomp/dolrecomp -j$JOBS --gamecube "$DOL" out/dolrecomp > out/dolrecomp.log 2>&1
build/gcrecomp/gcrecomp_recompiler "$DOL" --output out/gcrecomp > out/gcrecomp.log 2>&1
grep -E "decoded|Built|Instructions:" out/dolrecomp.log out/gcrecomp.log

G=out/dolrecomp/generated
DI="-I src/DolRecomp/src"
GI="-I src/gcrecomp/include -I out/gcrecomp"
compile() { # label outdir compiler flags... -- files...
  local label=$1 out=$2; shift 2; local cmd=(); while [ "$1" != "--" ]; do cmd+=("$1"); shift; done; shift
  rm -rf "$out" && mkdir -p "$out"; local start=$(date +%s)
  printf '%s\n' "$@" | xargs -P $JOBS -n 1 "$HERE/cc.sh" "$out" "${cmd[@]}"
  echo "$label: compiled in $(( $(date +%s) - start ))s"
}
compile "DolRecomp, mac" obj/dol_mac clang   -O2 -w $DI -- $G/chunks/*.c
compile "gcrecomp, mac"  obj/gc_mac  clang++ -std=c++20 -O2 -w $GI -- out/gcrecomp/recomp_*.cpp
size obj/dol_mac/*.o | awk 'NR>1{t+=$1} END{printf "DolRecomp mac text: %.1f MB\n", t/1e6}'
size obj/gc_mac/*.o  | awk 'NR>1{t+=$1} END{printf "gcrecomp  mac text: %.1f MB\n", t/1e6}'

# Benchmarks. "stock" = out-of-line memory access; "fast" = inlined base+offset access
# in the three files that hold the benchmarked functions.
HOT_DOL="chunk_0000_ chunk_0027_ chunk_0044_"; HOT_GC="recomp_0000 recomp_0010 recomp_0017"
rest() { local dir=$1; shift; local pat=(); for p in "$@"; do pat+=(-e "$p"); done; ls $dir/*.o | grep -v "${pat[@]}" | grep -v recomp_register; }
clang -O2 -w $DI -I $G -I "$HERE" "$HERE/bench_dol.c" src/DolRecomp/src/cpu/cpu.c obj/dol_mac/*.o -o bench/dol_stock -lm
clang++ -std=c++20 -O2 -w $GI -I "$HERE" "$HERE/bench_gc.cpp" $(rest obj/gc_mac NOMATCH) -o bench/gc_stock
rm -rf obj/dol_fast obj/gc_fast && mkdir -p obj/dol_fast obj/gc_fast
for c in $HOT_DOL; do f=$(ls $G/chunks/$c*.c); clang -O2 -w -c $DI -I "$HERE" '-DDOLRECOMP_CPU_HEADER="fastcpu.h"' $f -o obj/dol_fast/$(basename $f .c).o; done
for c in $HOT_GC;  do clang++ -std=c++20 -O2 -flto -w -c $GI out/gcrecomp/$c.cpp -o obj/gc_fast/$c.o; done
clang -O2 -w $DI -I $G -I "$HERE" "$HERE/bench_dol.c" src/DolRecomp/src/cpu/cpu.c $(rest obj/dol_mac $HOT_DOL) obj/dol_fast/*.o -o bench/dol_fast -lm
clang++ -std=c++20 -O2 -flto -w $GI -I "$HERE" "$HERE/bench_gc.cpp" $(rest obj/gc_mac $HOT_GC) obj/gc_fast/*.o -o bench/gc_fast
for b in dol_stock dol_fast gc_stock gc_fast; do echo "== $b"; bench/$b "$DOL"; done

if [ "${1:-}" = "--vita" ]; then
  . "$ROOT/tools/env.sh"
  compile "DolRecomp, vita" obj/dol_vita arm-vita-eabi-gcc -O2 -w $DI -- $G/chunks/*.c
  compile "gcrecomp, vita"  obj/gc_vita  arm-vita-eabi-g++ -std=c++20 -O2 -w -include cmath $GI -- out/gcrecomp/recomp_*.cpp
  arm-vita-eabi-size obj/dol_vita/*.o | awk 'NR>1{t+=$1} END{printf "DolRecomp vita text: %.1f MB\n", t/1e6}'
  arm-vita-eabi-size obj/gc_vita/*.o  | awk 'NR>1{t+=$1} END{printf "gcrecomp  vita text: %.1f MB\n", t/1e6}'
fi
