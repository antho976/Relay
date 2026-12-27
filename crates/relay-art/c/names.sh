#!/usr/bin/env bash
# names.sh [compiler flags]: C has one name for one thing in the whole program. A part's functions and tables that its other files or
# other parts see are called `word_rest`, and no two parts use the same first word (base/ and other/ have their own names, which nobody takes).
# One word alone is a clash to come: `room` was, twice. What a file has for itself is `static` and may be called anything.
cd "$(dirname "$0")" || exit 1
o=$(mktemp -d); trap 'rm -rf "$o"' EXIT
ls */*.c | grep -vE '/(test|fuzz)' | xargs -P4 -I{} sh -c "clang -std=gnu11 -pthread -I. -isystem other/webp -w -c {} -o $o/\$(echo {} | tr / @).o" || exit 1
for f in "$o"/*.o; do d=$(basename "$f"); nm -g --defined-only "$f" | awk -v d="${d%%@*}" 'NF==3 {print d, $3}'; done | sort -u -k2 -k1 | awk '
  { if ($2 == last) { print "twice: " $2 " (" was ", " $1 ")"; bad = 1 } last = $2; was = $1 }
  $1 == "base" || $1 == "other" { next }
  { w = $2; sub(/_.*/, "", w); if (w == $2 || w == "") { print "no first word: " $2 " (" $1 ")"; bad = 1; next } w = tolower(w)
    if ((w in of) && of[w] != $1) { print "first word of two parts: " $2 " (" $1 ", " of[w] ")"; bad = 1 } of[w] = $1 }
  END { exit bad }' && echo "names: each its own"
