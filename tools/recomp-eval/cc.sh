#!/bin/bash
# Helper for run.sh: cc.sh <outdir> <compiler and flags...> <source>  →  <outdir>/<source stem>.o
out=$1; shift; src="${@: -1}"
exec "${@:1:$#-1}" -c "$src" -o "$out/$(basename "${src%.*}").o"
