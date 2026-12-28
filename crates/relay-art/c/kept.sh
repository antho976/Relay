#!/usr/bin/env bash
# kept.sh <compiler> <flags ..> < names of files: builds each into an object and says where it is. An object is kept under the hash of all that
# went into it (compiler, flags, the text with every header in it), so it is built again exactly when it would come out otherwise. A file with a
# warning or a mistake keeps nothing: it is told again each time. KEPT= where (target/kept; several worktrees may share one), JOBS= how many at once.
kept=${KEPT:-$(realpath -m "$(dirname "$0")/../target/kept")}; mkdir -p "$kept"; kept=$(cd "$kept" && pwd)
export kept; export ver=$("$1" --version | head -1)
one() { f=$1; shift
  h=$( { echo "$ver $*"; "$@" -E "$f" 2>&1; } | sha256sum | cut -c1-40); at=$kept/${f//\//@}.$h.o
  if [ -e "$at" ]; then touch -c "$at"; else n=$(mktemp "$at.XXXX") || exit 1; "$@" -c "$f" -o "$n" >&2 && mv "$n" "$at" || { rm -f "$n"; exit 1; }; fi
  echo "$at"; }
export -f one
xargs -P"${JOBS:-6}" -I{} bash -c 'one "$@"' _ {} "$@"; end=$?
find "$kept" -type f -mtime +3 -delete 2>/dev/null
exit $end
