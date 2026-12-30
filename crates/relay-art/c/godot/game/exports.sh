#!/usr/bin/env bash
# exports.sh <program> <folder> [names ..]: recipes/<name>.star here exported for Godot into <folder>/<name>/god. JOBS=<n> at once (2).
# What a check refuses is accepted: the crowd and the wreck have small faults of their own, which are not what is tried here.
prog=$(realpath "$1"); mkdir -p "$2"; to=$(realpath "$2"); shift 2; here=$(dirname "$(realpath "$0")")
[ $# = 0 ] && set -- $(ls "$here/recipes" | sed -n 's/\.star$//p') fx
export prog to here
one() {
  d=$to/$1; rm -rf "$d"; mkdir -p "$d/tmp"; [ $1 = fx ] || cp "$here/recipes/$1.star" "$d/"; cd "$d" || exit
  export RELAY_ART_GPU=0 RELAY_ART_THREADS=${RELAY_ART_THREADS:-2} XDG_CACHE_HOME=$to/.cache XDG_RUNTIME_DIR=$d/tmp TMPDIR=$d/tmp
  # fx: a flipbook of fire, which is a call and no recipe.
  s=$SECONDS; if [ $1 = fx ]; then "$prog" --local --root . effect fire '{"out": "god/T_Fire.png", "frames": 64, "size": 1024}' > said 2>&1; else python3 "$here/accept.py" "$prog" "$1.star" > said 2>&1; fi; echo "$1: end $?, $((SECONDS - s)) s, $(ls god 2>/dev/null | wc -l) files $([ -d god ] || tail -n1 said | head -c 400)"
}
export -f one
printf '%s\n' "$@" | xargs -P "${JOBS:-2}" -I{} bash -c 'one {}'
