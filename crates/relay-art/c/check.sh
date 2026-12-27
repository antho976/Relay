#!/usr/bin/env bash
# check.sh [folder ..]: strict warnings from two compilers, gcc's analyzer, then each folder's test.c by itself (no Rust round it) under the
# tools that find a read or write outside a list, memory used after it is freed or never freed, memory read before it was written, undefined arithmetic, and
# threads that clash. A test.c says its own runs in lines `// run: <words>` (memory and both compilers), `// threads: <words>`.
# (Where unwritten memory came from: build it once by hand with -fsanitize-memory-track-origins, three times as slow.)
# Every file of c/ is built for each of the five every time, but what has not changed is taken as it was (kept.sh).
cd "$(dirname "$0")" || exit 1
[ $# = 0 ] && set -- $(for t in */test.c; do dirname "$t"; done)
o=$(mktemp -d); trap 'rm -rf "$o"' EXIT; bad=0
base="-std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror -ffp-contract=off -fno-math-errno -pthread -I. -isystem other/webp"
declare -A how=(
  [gcc]="gcc $base -O2 -fanalyzer"
  [clang]="clang $base -O2"
  [mem]="clang $base -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all"
  [new]="clang $base -O1 -g -fsanitize=memory -fno-sanitize-recover=all"
  [thr]="clang $base -O1 -g -fsanitize=thread")
# The C++ others wrote, if there is any (other/build.sh), under the checkers too, so that what we hand it is seen.
cpp() { [ -x other/build.sh ] || return 0; case $1 in gcc) other/build.sh g++ -O2;; clang) other/build.sh clang++ -O2;;
  mem) other/build.sh clang++ -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all;; new) other/build.sh clang++ -O1 -g -fsanitize=memory -fno-sanitize-recover=all;;
  thr) other/build.sh clang++ -O1 -g -fsanitize=thread;; esac; }
ls */*.c | grep -vE '/(test|fuzz)' > "$o/all"
./names.sh || bad=1
for k in gcc clang mem new thr; do
  ./kept.sh ${how[$k]} < "$o/all" > "$o/$k.list" 2> "$o/$k.err" && x=$(cpp $k 2>> "$o/$k.err") || { echo "BAD  $k does not build"; grep -m5 -A3 -E 'error|warning' "$o/$k.err"; echo "NOT CLEAN"; exit 1; }
  ar rcsT "$o/$k.a" $(cat "$o/$k.list") $x
  for d in "$@"; do ${how[$k]/-fanalyzer/} "$d/test.c" "$o/$k.a" -o "$o/$d.$k" -lm || { echo "BAD  $d/test.c, $k"; echo "NOT CLEAN"; exit 1; }; done
done
one() { # one <name> <program> <words>: its last line, or its head if it fails, and its seconds if they are many
  local t=$SECONDS end; timeout 300 "$2" $3 > "$o/$1" 2>&1; end=$?; t=$((SECONDS-t)); [ $t -lt 60 ] && t= || t=" ($t s: make it less)"
  if [ $end = 0 ]; then echo "ok   $1 $3: $(tail -1 "$o/$1" | cut -c1-140)$t"; return; fi
  touch "$o/bad"; if [ $end = 124 ]; then echo "BAD  $1 $3: not done in 300 s, so not known"; else echo "BAD  $1 $3"; head -30 "$o/$1"; fi; }
for d in "$@"; do (
  n=0; while read -r w; do n=$((n+1)); for c in gcc clang mem new; do one "$d.$n.$c" "$o/$d.$c" "$w" & done; wait
    cmp -s "$o/$d.$n.gcc" "$o/$d.$n.clang" || { echo "BAD  $d $w: gcc and clang do not say the same"; touch "$o/bad"; }
  done < <(sed -n 's|^// run: ||p' "$d/test.c")
  while read -r w; do n=$((n+1)); TSAN_OPTIONS=halt_on_error=1 one "$d.$n.thr" "$o/$d.thr" "$w"; done < <(sed -n 's|^// threads: ||p' "$d/test.c")
) & done; wait
[ -e "$o/bad" ] && bad=1; [ $bad = 0 ] && echo "all clean" || echo "NOT CLEAN"; exit $bad
