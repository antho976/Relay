#!/usr/bin/env bash
# names.sh [compiler flags]: C has one name for one thing in the whole program. A part's functions and tables that its other files or
# other parts see are called `word_rest`, and no two parts use the same first word (base/ and other/ have their own names, which nobody takes).
# One word alone is a clash to come: `room` was, twice. What a file has for itself is `static` and may be called anything.
cd "$(dirname "$0")" || exit 1
python3 -I words.py || exit 1
# And no reason is handed out that lies in memory already given back.
python3 -I whys.py > /dev/null || { python3 -I whys.py; exit 1; }
# What an agent reads names every option a call takes, and none that it does not.
python3 -I told/asked.py || exit 1
# And what that costs an agent for a usual job stays where it was brought down to.
python3 -I told/cost.py > /dev/null || { python3 -I told/cost.py | tail -1; exit 1; }
# On an array np.float64() gives a bare number for a list of one with the numpy of Ubuntu 24.04.
grep -nE 'np\.float64\(' door/relay_art.py && { echo "say _f64(..)"; exit 1; }
# check.sh plays what lies in tests/fuzz for every target again; git keeps no empty folder, so one with nothing in it is missing everywhere but here.
for f in fuzz/fuzz_*.c; do t=${f#fuzz/fuzz_}; t=${t%.c}; case $t in play|file) continue;; esac; [ -n "$(git ls-files "../tests/fuzz/$t")" ] || { echo "nothing kept for fuzz_$t: put one of fuzz/seeds.py's files in tests/fuzz/$t and git add it"; exit 1; }; done
# What the Rust brings along itself is taken from it when both are linked into one program, so against.sh cannot show where glibc's differs:
# cube roots (base/vec.h has them), and the least and most of NaN and of the two zeros (least, most, leastf, mostf there).
grep -nE '\b(f(min|max|dim)f?|fminimum[a-z_]*|fmaximum[a-z_]*|__builtin_cbrtf?)\(' */*.[ch] | grep -vE '^other/' && { echo "not as the Rust has it: least, most, leastf, mostf, cbrt of base/vec.h"; exit 1; }
objs=$(ls */*.c | grep -vE '/(test|fuzz)' | ./kept.sh clang -std=gnu11 -pthread -I. -isystem other/webp -w) || exit 1
for f in $objs; do nm -u "$f" | grep -qE ' (cbrtf?|f(min|max|dim)f?)$' && { echo "$(basename "$f"): glibc's cbrt, fmin or fmax, not base/vec.h's"; exit 1; }; done
for f in $objs; do d=$(basename "$f"); nm -g --defined-only "$f" | awk -v d="${d%%@*}" 'NF==3 {print d, $3}'; done | sort -u -k2 -k1 | awk '
  { if ($2 == last) { print "twice: " $2 " (" was ", " $1 ")"; bad = 1 } last = $2; was = $1 }
  $1 == "base" || $1 == "other" { next }
  { w = $2; sub(/_.*/, "", w); if (w == $2 || w == "") { print "no first word: " $2 " (" $1 ")"; bad = 1; next } w = tolower(w)
    if ((w in of) && of[w] != $1) { print "first word of two parts: " $2 " (" $1 ", " of[w] ")"; bad = 1 } of[w] = $1 }
  END { exit bad }' && echo "names: each its own"
