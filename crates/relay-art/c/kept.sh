#!/usr/bin/env bash
# kept.sh <compiler> <flags ..> < names of files: builds each into an object and says where it is. An object is kept under the hash of all that
# went into it (compiler, flags, the text with every header in it), so it is built again exactly when it would come out otherwise; all
# worktrees share them. A file with a warning or a mistake keeps nothing: it is told again each time. KEPT= where, JOBS= how many at once.
kept=${KEPT:-/home/anthony/dev/Relay/.claude/worktrees/agent-ad9447a23642557c6/crates/relay-art/target/kept}; mkdir -p "$kept"
export kept; export ver=$("$1" --version | head -1)
one() { f=$1; shift
  h=$( { echo "$ver $*"; "$@" -E "$f" 2>&1; } | sha256sum | cut -c1-40); at=$kept/${f//\//@}.$h.o
  if [ -e "$at" ]; then touch -c "$at"; else n=$(mktemp "$at.XXXX") || exit 1; "$@" -c "$f" -o "$n" >&2 && mv "$n" "$at" || { rm -f "$n"; exit 1; }; fi
  echo "$at"; }
export -f one
xargs -P"${JOBS:-6}" -I{} bash -c 'one "$@"' _ {} "$@"; end=$?
find "$kept" -type f -mtime +3 -delete 2>/dev/null
exit $end
