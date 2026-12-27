#!/usr/bin/env bash
# check.sh [folder ..]: strict warnings from two compilers, then each folder's test.c by itself (no Rust round it) under the
# tools that find a read or write outside a list, memory used after it is freed or never freed, memory read before it was written, undefined arithmetic, and
# threads that clash. A test.c says its own runs in lines `// run: <words>` (memory and both compilers), `// threads: <words>`.
cd "$(dirname "$0")" || exit 1
[ $# = 0 ] && set -- $(for t in */test.c; do dirname "$t"; done)
o=$(mktemp -d); trap 'rm -rf "$o"' EXIT
base="-std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror -ffp-contract=off -fno-math-errno -pthread -I."
all=$(ls */*.c | grep -v '/test'); bad=0
one() { # one <name> <program> <words>: its last line, or its head if it fails
  if timeout 300 "$2" $3 > "$o/$1" 2>&1; then echo "ok   $1 $3: $(tail -1 "$o/$1" | cut -c1-140)"; else echo "BAD  $1 $3"; head -30 "$o/$1"; touch "$o/bad"; fi; }
gcc $base -O2 -fanalyzer -c $all -o /dev/null 2> "$o/warn" || for f in $all; do gcc $base -O2 -fanalyzer -c "$f" -o /dev/null 2>> "$o/w2" || { cat "$o/w2"; bad=1; break; }; done
./names.sh || bad=1
# The C++ others wrote, built once for each compiler and kept (other/build.sh); under the checkers too, so that what we hand it is seen.
gx=$(other/build.sh g++ -O2) && cx=$(other/build.sh clang++ -O2) && mx=$(other/build.sh clang++ -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all) && nx=$(other/build.sh clang++ -O1 -g -fsanitize=memory -fsanitize-memory-track-origins -fno-sanitize-recover=all) && tx=$(other/build.sh clang++ -O1 -g -fsanitize=thread) || { echo "BAD  other/*.cpp"; exit 1; }
for d in "$@"; do (
  gcc $base -O2 $all "$d/test.c" $gx -o "$o/$d.gcc" -lm && clang $base -O2 $all "$d/test.c" $cx -o "$o/$d.clang" -lm &&
  clang $base -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all $all "$d/test.c" $mx -o "$o/$d.mem" -lm &&
  clang $base -O1 -g -fsanitize=memory -fsanitize-memory-track-origins -fno-sanitize-recover=all $all "$d/test.c" $nx -o "$o/$d.new" -lm &&
  clang $base -O1 -g -fsanitize=thread $all "$d/test.c" $tx -o "$o/$d.thr" -lm || { touch "$o/bad"; exit; }
  n=0; while read -r w; do n=$((n+1)); for c in gcc clang mem new; do one "$d.$n.$c" "$o/$d.$c" "$w" & done; wait
    cmp -s "$o/$d.$n.gcc" "$o/$d.$n.clang" || { echo "BAD  $d $w: gcc and clang do not say the same"; touch "$o/bad"; }
  done < <(sed -n 's|^// run: ||p' "$d/test.c")
  while read -r w; do n=$((n+1)); TSAN_OPTIONS=halt_on_error=1 one "$d.$n.thr" "$o/$d.thr" "$w"; done < <(sed -n 's|^// threads: ||p' "$d/test.c")
) & done; wait
[ -e "$o/bad" ] && bad=1; [ $bad = 0 ] && echo "all clean" || echo "NOT CLEAN"; exit $bad
